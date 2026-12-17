// SPDX-License-Identifier: GPL-3.0-or-later
#include "SubtitleSearchModel.h"

#include "Clock.h"
#include "library/OpenSubtitlesAccountService.h"
#include "platform/LanguageManager.h"
#include "player/ExternalSubtitleService.h"
#include "player/OnlineSubtitleService.h"
#include "player/PlayerController.h"
#include "player/SubtitleLanguages.h"
#include "player/TrackNames.h"

#include <QtTranslation>

#include <utility>

using namespace Qt::StringLiterals;

SubtitleSearchModel::SubtitleSearchModel(OnlineSubtitleService &service, OpenSubtitlesAccountService &account,
                                         ExternalSubtitleService &subtitles, PlayerController &player,
                                         const Clock &clock, const QString &settingsFile, QObject *parent)
    : QAbstractListModel(parent)
    , m_service(service)
    , m_account(account)
    , m_subtitles(subtitles)
    , m_player(player)
    , m_clock(clock)
    , m_settings(settingsFile, QSettings::IniFormat)
    , m_preferred(SubtitleLanguages::load(m_settings))
{
    // The panel was opened before the stored account was read.
    connect(&m_account, &OpenSubtitlesAccountService::loadedChanged, this, [this] {
        if (m_state == "searching"_L1) {
            search();
        }
    });
    if (const LanguageManager *languages = LanguageManager::current()) {
        connect(languages, &LanguageManager::revisionChanged, this, &SubtitleSearchModel::refreshRows);
    }
}

SubtitleSearchModel::~SubtitleSearchModel() = default;

void SubtitleSearchModel::begin()
{
    m_filter.clear();
    m_preferred = SubtitleLanguages::load(m_settings);
    emit filterChanged();
    m_failed = {};
    emit downloadChanged();
    if (m_quotaFull && m_quotaResetAt <= m_clock.nowSecs()) {
        m_quotaFull = false;
        m_quotaResetAt = 0;
        emit quotaChanged();
    }
    search();
}

void SubtitleSearchModel::end()
{
    ++m_searchNumber;
    setResults({});
    setState(u"idle"_s);
}

void SubtitleSearchModel::setFilter(const QString &filter)
{
    if (m_filter != filter) {
        m_filter = filter;
        emit filterChanged();
        search();
    }
}

void SubtitleSearchModel::search()
{
    const quint64 number = ++m_searchNumber;
    m_fileId = m_player.fileId();
    setResults({});
    if (m_fileId == 0) {
        setState(u"idle"_s);
        return;
    }
    if (!m_account.isLoaded()) {
        setState(u"searching"_s);
        return;
    }
    if (!m_account.hasAccount()) {
        setState(u"noAccount"_s);
        return;
    }
    setState(u"searching"_s);
    const QStringList languages = m_filter.isEmpty()     ? m_preferred
                                  : m_filter == "all"_L1 ? QStringList()
                                                         : QStringList{m_filter};
    m_service.search(m_fileId, m_player.filePath(), languages, m_preferred)
        .then(this, [this, number](const OpenSubtitlesClient::Result<QList<OpenSubtitlesResult>> &results) {
            if (number != m_searchNumber) {
                return;
            }
            emit quotaChanged(); // known since the sign-in
            if (!results) {
                showError(results.error());
                return;
            }
            setResults(*results);
            setState(results->isEmpty() ? u"empty"_s : u"results"_s);
        });
}

void SubtitleSearchModel::showError(const OpenSubtitlesError &error)
{
    using Kind = OpenSubtitlesError::Kind;
    const bool refused =
        error.kind == Kind::InvalidCredentials || error.kind == Kind::InvalidApiKey || error.kind == Kind::NotSignedIn;
    setResults({});
    setState(refused ? u"auth"_s : u"error"_s);
}

void SubtitleSearchModel::download(int row)
{
    if (row >= 0 && row < m_results.size()) {
        start(m_results.at(row));
    }
}

void SubtitleSearchModel::retryDownload()
{
    if (downloadFailed()) {
        start(OpenSubtitlesResult(m_failed));
    }
}

void SubtitleSearchModel::start(const OpenSubtitlesResult &result)
{
    if (downloading() || m_fileId == 0) {
        return;
    }
    m_failed = {};
    m_downloadingId = result.fileId;
    emit downloadChanged();
    refreshRows();
    const bool hadCopy = !m_subtitles.downloadedCopy(m_fileId, result.fileId).isEmpty();
    m_service.download(m_fileId, result)
        .then(this, [this, fileId = m_fileId, result, hadCopy](const OpenSubtitlesClient::Result<QString> &copy) {
            finishDownload(fileId, result, copy, hadCopy);
        });
}

void SubtitleSearchModel::finishDownload(qint64 fileId, const OpenSubtitlesResult &result,
                                         const OpenSubtitlesClient::Result<QString> &copy, bool hadCopy)
{
    using Kind = OpenSubtitlesError::Kind;
    const bool current = m_player.fileId() == fileId;
    m_downloadingId = 0;
    if (!copy) {
        const Kind kind = copy.error().kind;
        if (kind == Kind::QuotaExceeded) {
            m_quotaFull = true;
            m_quotaResetAt = copy.error().resetAt ? copy.error().resetAt->toSecsSinceEpoch() : 0;
        } else if (current && m_state == "results"_L1) {
            if (kind == Kind::Service) {
                m_failed = result;
            } else {
                showError(copy.error());
            }
        }
    }
    emit quotaChanged();
    emit downloadChanged();
    refreshRows();
    if (!copy || !current) {
        return; // of another file: it is in that file's list
    }
    QString message;
    if (!hadCopy) {
        const int remaining = remainingDownloads();
        //% "Subtitles loaded – left today: %1"
        message = remaining >= 0 ? qtTrId("osd_sub_downloaded").arg(remaining)
                                 //% "Subtitles loaded"
                                 : qtTrId("osd_sub_loaded");
    }
    m_player.showSubtitleCopy(*copy, message);
    emit downloaded();
}

QString SubtitleSearchModel::languageName(const QString &code) const
{
    return TrackNames::language(code);
}

int SubtitleSearchModel::allowedDownloads() const
{
    const auto quota = m_account.quota();
    return quota && quota->allowedDownloads > 0 ? quota->allowedDownloads : -1;
}

int SubtitleSearchModel::remainingDownloads() const
{
    const auto quota = m_account.quota();
    return quota ? quota->remainingDownloads.value_or(-1) : -1;
}

void SubtitleSearchModel::setState(const QString &state)
{
    if (m_state != state) {
        m_state = state;
        emit stateChanged();
    }
}

void SubtitleSearchModel::setResults(const QList<OpenSubtitlesResult> &results)
{
    if (!m_results.isEmpty() || !results.isEmpty()) {
        beginResetModel();
        m_results = results;
        endResetModel();
    }
}

void SubtitleSearchModel::refreshRows()
{
    if (!m_results.isEmpty()) {
        emit dataChanged(index(0), index(rowCount() - 1));
    }
}

int SubtitleSearchModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_results.size());
}

QVariant SubtitleSearchModel::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid)) {
        return {};
    }
    const OpenSubtitlesResult &result = m_results.at(index.row());
    switch (role) {
    case NameRole:
        return !result.fileName.isEmpty()  ? result.fileName
               : !result.release.isEmpty() ? result.release
                                           : u"%1.srt"_s.arg(result.fileId);
    case LanguageRole:
        return TrackNames::language(result.language);
    case DownloadsRole:
        return result.downloadCount;
    case HashMatchRole:
        return result.hashMatch;
    case DownloadedRole:
        return !m_subtitles.downloadedCopy(m_fileId, result.fileId).isEmpty();
    case BusyRole:
        return result.fileId == m_downloadingId;
    default:
        return {};
    }
}

QHash<int, QByteArray> SubtitleSearchModel::roleNames() const
{
    return {{NameRole, "name"},           {LanguageRole, "language"},     {DownloadsRole, "downloads"},
            {HashMatchRole, "hashMatch"}, {DownloadedRole, "downloaded"}, {BusyRole, "busy"}};
}
