// SPDX-License-Identifier: GPL-3.0-or-later
#include "OnlineSubtitleService.h"

#include "ExternalSubtitleService.h"
#include "MediaNameParser.h"
#include "OsHash.h"
#include "PlayerLog.h"
#include "TrackNames.h"
#include "library/OpenSubtitlesAccountService.h"
#include "repositories/MediaFileRepository.h"
#include "repositories/MetadataRepository.h"

#include <QFileInfo>
#include <QtConcurrentRun>

#include <algorithm>
#include <tuple>
#include <utility>

using namespace Qt::StringLiterals;

template <typename T>
using Result = OnlineSubtitleService::Result<T>;

OnlineSubtitleService::OnlineSubtitleService(Database &database, const Clock &clock, OpenSubtitlesClient &client,
                                             OpenSubtitlesAccountService &account, ExternalSubtitleService &subtitles,
                                             QObject *parent)
    : QObject(parent)
    , m_database(database)
    , m_clock(clock)
    , m_client(client)
    , m_account(account)
    , m_subtitles(subtitles)
{}

OnlineSubtitleService::~OnlineSubtitleService() = default;

void OnlineSubtitleService::sort(QList<OpenSubtitlesResult> &results, const QStringList &preferred)
{
    const auto key = [&preferred](const OpenSubtitlesResult &result) {
        const qsizetype place = preferred.indexOf(TrackNames::languageCode(result.language));
        return std::tuple(!result.hashMatch, place < 0 ? preferred.size() : place, -result.downloadCount);
    };
    std::ranges::stable_sort(results, {}, key);
}

QStringList OnlineSubtitleService::serviceLanguages(const QStringList &languages)
{
    QStringList result;
    for (const QString &language : languages) {
        if (language == "pt"_L1) {
            result += {u"pt-pt"_s, u"pt-br"_s};
        } else if (language == "zh"_L1) {
            result += {u"zh-cn"_s, u"zh-tw"_s};
        } else {
            result += language;
        }
    }
    return result;
}

OpenSubtitlesQuery OnlineSubtitleService::queryFor(qint64 fileId, const QString &filePath) const
{
    OpenSubtitlesQuery query;
    const auto found = MediaFileRepository(m_database, m_clock).find(fileId);
    const MediaFileRecord file = found && *found ? **found : MediaFileRecord{};
    const MetadataRepository metadata(m_database, m_clock);
    if (file.movieId) {
        if (const auto movie = metadata.movie(*file.movieId); movie && *movie) {
            query.tmdbId = static_cast<int>((*movie)->tmdbId);
            return query;
        }
    }
    if (file.episodeId) {
        if (const auto episode = metadata.episode(*file.episodeId); episode && *episode) {
            if (const auto series = metadata.series((*episode)->seriesId); series && *series) {
                query.parentTmdbId = static_cast<int>((*series)->tmdbId);
                query.season = (*episode)->season;
                query.episode = (*episode)->episode;
                return query;
            }
        }
    }
    query.text =
        file.parsedTitle.isEmpty() ? cleanMediaTitle(QFileInfo(filePath).completeBaseName()) : file.parsedTitle;
    if (file.parsedKind == ParsedKind::Episode) {
        query.season = file.parsedSeason;
        query.episode = file.parsedEpisode;
    } else if (file.parsedYear) {
        query.text += u' ' + QString::number(*file.parsedYear);
    }
    return query;
}

QFuture<QString> OnlineSubtitleService::hashOf(const QString &filePath)
{
    if (filePath == m_hashedPath) {
        return QtFuture::makeReadyValueFuture(m_hash);
    }
    return QtConcurrent::run([filePath] { return OsHash::compute(filePath); })
        .then(this, [this, filePath](const std::expected<QString, Error> &hash) {
            if (!hash) {
                qCInfo(lcPlayer).noquote() << "subtitle search without a file hash:" << hash.error().detail;
                return QString();
            }
            m_hashedPath = filePath;
            m_hash = *hash;
            return m_hash;
        });
}

template <typename T>
QFuture<Result<T>> OnlineSubtitleService::afterSignIn(std::function<QFuture<Result<T>>()> call)
{
    return m_account.signIn()
        .then(this,
              [call = std::move(call)](const Result<OpenSubtitlesAccount> &account) {
                  return account ? call() : QtFuture::makeReadyValueFuture(Result<T>(std::unexpected(account.error())));
              })
        .unwrap();
}

template <typename T>
QFuture<Result<T>> OnlineSubtitleService::signedIn(std::function<QFuture<Result<T>>()> call)
{
    if (!m_client.isSignedIn()) {
        return afterSignIn<T>(std::move(call));
    }
    return call()
        .then(this,
              [this, call](const Result<T> &result) {
                  if (result || result.error().kind != OpenSubtitlesError::Kind::NotSignedIn) {
                      return QtFuture::makeReadyValueFuture(result);
                  }
                  return afterSignIn<T>(call); // the session has ended
              })
        .unwrap();
}

QFuture<Result<QList<OpenSubtitlesResult>>> OnlineSubtitleService::search(qint64 fileId, const QString &filePath,
                                                                          const QStringList &languages,
                                                                          const QStringList &preferred)
{
    using Results = QList<OpenSubtitlesResult>;
    OpenSubtitlesQuery query = queryFor(fileId, filePath);
    return hashOf(filePath)
        .then(this,
              [this, query, languages = serviceLanguages(languages)](const QString &hash) mutable {
                  query.movieHash = hash;
                  return signedIn<Results>([this, query, languages] { return m_client.search(query, languages); });
              })
        .unwrap()
        .then(this, [preferred](Result<Results> results) {
            if (results) {
                sort(*results, preferred);
            }
            return results;
        });
}

QFuture<Result<QString>> OnlineSubtitleService::download(qint64 fileId, const OpenSubtitlesResult &result)
{
    if (const QString copy = m_subtitles.downloadedCopy(fileId, result.fileId); !copy.isEmpty()) {
        return QtFuture::makeReadyValueFuture(Result<QString>(copy));
    }
    return signedIn<OpenSubtitlesDownload>([this, id = result.fileId] { return m_client.download(id); })
        .then(this, [this, fileId, result](const Result<OpenSubtitlesDownload> &download) -> Result<QString> {
            if (!download) {
                if (download.error().kind == OpenSubtitlesError::Kind::QuotaExceeded) {
                    m_account.setRemainingDownloads(0);
                }
                return std::unexpected(download.error());
            }
            m_account.setRemainingDownloads(download->remainingDownloads);
            auto copy = m_subtitles.importDownload(fileId, result, download->data);
            if (!copy) {
                qCWarning(lcPlayer).noquote() << "downloaded subtitle not added:" << copy.error().detail;
                return std::unexpected(OpenSubtitlesError{
                    .kind = OpenSubtitlesError::Kind::Service, .error = copy.error(), .resetAt = {}});
            }
            return *copy;
        });
}
