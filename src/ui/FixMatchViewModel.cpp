// SPDX-License-Identifier: GPL-3.0-or-later
#include "FixMatchViewModel.h"

#include "MediaNameParser.h"
#include "library/MatchService.h"
#include "library/TmdbKeyProvider.h"
#include "net/TmdbClient.h"
#include "ui/Router.h"
#include "ui/UiLog.h"

#include <QFileInfo>
#include <QUrl>

#include <algorithm>

using namespace Qt::StringLiterals;

FixMatchViewModel::FixMatchViewModel(MatchService &matches, TmdbClient &tmdb, TmdbKeyProvider &keys, Router &router,
                                     QObject *parent)
    : QObject(parent)
    , m_matches(matches)
    , m_tmdb(tmdb)
    , m_keys(keys)
    , m_router(router)
{}

bool FixMatchViewModel::openFile(qint64 fileId)
{
    const QList<MediaFileRecord> group = m_matches.filesToFix(fileId, true);
    const auto file = std::ranges::find(group, fileId, &MediaFileRecord::id);
    if (file == group.cend()) {
        return false;
    }
    close();
    const QFileInfo info(file->relPath);
    m_fileId = fileId;
    m_fileName = info.fileName();
    m_title = file->parsedTitle.isEmpty() ? cleanMediaTitle(info.completeBaseName()) : file->parsedTitle;
    m_year = file->parsedYear ? QString::number(*file->parsedYear) : QString();
    m_episodeCount = static_cast<int>(group.size());
    setSeries(file->movieId ? false : file->episodeId || file->parsedKind == ParsedKind::Episode);
    emit opened();
    return true;
}

bool FixMatchViewModel::openItem(qint64 itemId, bool series)
{
    return openFile(m_matches.fileToFix(itemId, series));
}

void FixMatchViewModel::setSeries(bool series)
{
    if (series == m_series || m_state == u"applying") {
        return;
    }
    m_series = series;
    ++m_request;
    m_results.clear();
    setState(u"idle"_s);
    emit seriesChanged();
}

void FixMatchViewModel::search(const QString &title, const QString &year)
{
    const QString query = title.trimmed();
    if (query.isEmpty() || m_state == u"applying") {
        return;
    }
    const int request = ++m_request;
    m_results.clear();
    if (!m_keys.hasKey()) {
        setState(u"idle"_s, u"key"_s);
        return;
    }
    setState(u"searching"_s);
    bool number = false;
    const int parsed = year.trimmed().toInt(&number);
    const std::optional<int> wanted = number ? std::optional<int>(parsed) : std::nullopt;
    const QString language = m_matches.language();
    auto answer = m_series ? m_tmdb.searchTv(query, wanted, language) : m_tmdb.searchMovie(query, wanted, language);
    answer.then(this, [this, request](const TmdbClient::Result<TmdbSearchPage> &page) {
        if (request != m_request) {
            return;
        }
        if (!page) {
            fail(page.error(), u"idle"_s);
            return;
        }
        for (const TmdbSearchResult &result :
             page->results.first(std::min<qsizetype>(kMaxResults, page->results.size()))) {
            m_results.append(QVariantMap{
                {u"tmdbId"_s, result.id},
                {u"title"_s, result.title.isEmpty() ? result.originalTitle : result.title},
                {u"year"_s, result.year ? QString::number(*result.year) : QString()},
                {u"overview"_s, result.overview},
                {u"poster"_s, m_tmdb.imageUrl(result.posterPath, u"w185"_s)},
            });
        }
        setState(m_results.isEmpty() ? u"none"_s : u"results"_s);
    });
}

void FixMatchViewModel::apply(int tmdbId)
{
    if (m_state != u"results") {
        return;
    }
    const bool series = m_series;
    const bool started =
        m_matches.applyManualMatch(m_fileId, series, tmdbId, [this, series](const std::expected<qint64, Error> &item) {
            if (!item) {
                fail(item.error(), u"results"_s);
                return;
            }
            setState(u"idle"_s);
            emit applied();
            const Router::Page page = m_router.currentPage();
            if (page == Router::Page::Movie || page == Router::Page::Series) {
                m_router.replaceItem(*item, series);
            }
        });
    if (started) {
        setState(u"applying"_s);
    }
}

void FixMatchViewModel::close()
{
    ++m_request;
    if (m_state == u"applying") {
        m_matches.cancelManualMatch();
    }
    m_results.clear();
    setState(u"idle"_s);
}

void FixMatchViewModel::fail(const Error &error, const QString &state)
{
    qCWarning(lcUi).noquote() << "fix match:" << QString::fromLatin1(errorCodeName(error.code)) << error.detail;
    setState(state, error.code == ErrorCode::Unauthorized ? u"key"_s : u"net"_s);
}

void FixMatchViewModel::setState(const QString &state, const QString &error)
{
    m_state = state;
    m_error = error;
    emit stateChanged();
}
