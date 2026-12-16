// SPDX-License-Identifier: GPL-3.0-or-later
#include "SeriesDetailModel.h"

#include "library/FolderService.h"
#include "ui/LibraryPresentation.h"
#include "ui/UiLog.h"

#include <QVariantMap>

#include <algorithm>

using namespace Qt::StringLiterals;

SeriesDetailModel::SeriesDetailModel(Database &database, FolderService &folders, const QString &imagesDir,
                                     QObject *parent)
    : QObject(parent)
    , m_database(database)
    , m_folders(folders)
    , m_imagesDir(imagesDir)
    , m_episodes(new EpisodeListModel(database, folders, imagesDir, this))
{
    connect(&folders, &FolderService::statusChanged, this, [this](qint64 changed, FolderStatus /*status*/) {
        if (m_detail && m_detail->folderIds.contains(changed)) {
            emit availabilityChanged();
        }
    });
}

bool SeriesDetailModel::load(qint64 seriesId)
{
    return apply(seriesId, false);
}

bool SeriesDetailModel::reload()
{
    return m_seriesId > 0 ? apply(m_seriesId, true) : true;
}

bool SeriesDetailModel::apply(qint64 seriesId, bool keepSeason)
{
    auto detail = LibraryQueries(m_database).seriesDetail(seriesId);
    if (!detail) {
        qCWarning(lcUi) << "series detail: cannot read the library:" << detail.error().detail;
        return false;
    }
    auto next = LibraryQueries(m_database).nextEpisode(seriesId, LibraryPresentation::onlineFolders(m_folders));
    if (!next) {
        qCWarning(lcUi) << "series detail: cannot find the next episode:" << next.error().detail;
        return false;
    }
    const bool changed = seriesId != m_seriesId || *detail != m_detail;
    m_seriesId = seriesId;
    m_detail = std::move(*detail);
    if (changed) {
        emit detailChanged();
        emit availabilityChanged();
    }

    if (*next != m_next) {
        m_next = std::move(*next);
        emit nextChanged();
    }

    int season = -1;
    if (keepSeason && hasSeason(m_selectedSeason)) {
        season = m_selectedSeason;
    } else if (m_next) {
        season = m_next->season;
    }
    if (season != m_selectedSeason) {
        m_selectedSeason = season;
        emit selectedSeasonChanged();
    }
    m_episodes->setNextFileId(m_next && !m_next->watched ? m_next->fileId : 0);
    return m_episodes->load(m_detail ? seriesId : 0, m_selectedSeason);
}

void SeriesDetailModel::setSelectedSeason(int season)
{
    if (season == m_selectedSeason || !hasSeason(season)) {
        return;
    }
    m_selectedSeason = season;
    emit selectedSeasonChanged();
    m_episodes->load(m_seriesId, season);
}

bool SeriesDetailModel::hasSeason(int season) const
{
    return m_detail &&
           std::ranges::any_of(m_detail->seasons, [season](const SeasonInfo &info) { return info.season == season; });
}

QString SeriesDetailModel::title() const
{
    return m_detail ? m_detail->title : QString();
}

QString SeriesDetailModel::originalTitle() const
{
    return m_detail ? m_detail->originalTitle : QString();
}

int SeriesDetailModel::firstAirYear() const
{
    return m_detail ? m_detail->firstAirYear.value_or(0) : 0;
}

int SeriesDetailModel::lastAirYear() const
{
    return m_detail ? m_detail->lastAirYear.value_or(0) : 0;
}

QStringList SeriesDetailModel::genres() const
{
    return m_detail ? m_detail->genres : QStringList();
}

QString SeriesDetailModel::overview() const
{
    return m_detail ? m_detail->overview : QString();
}

QString SeriesDetailModel::posterUrl() const
{
    return m_detail ? LibraryPresentation::imageUrl(m_imagesDir, m_detail->posterFile) : QString();
}

QString SeriesDetailModel::backdropUrl() const
{
    return m_detail ? LibraryPresentation::imageUrl(m_imagesDir, m_detail->backdropFile) : QString();
}

QVariantList SeriesDetailModel::seasons() const
{
    QVariantList list;
    if (!m_detail) {
        return list;
    }
    for (const SeasonInfo &info : m_detail->seasons) {
        list.append(QVariantMap{
            {u"season"_s, info.season},
            {u"episodeCount"_s, info.episodeCount},
            {u"watchedCount"_s, info.watchedCount},
            {u"specials"_s, info.season == 0},
        });
    }
    return list;
}

int SeriesDetailModel::episodeCount() const
{
    int count = 0;
    if (m_detail) {
        for (const SeasonInfo &info : m_detail->seasons) {
            count += info.episodeCount;
        }
    }
    return count;
}

int SeriesDetailModel::watchedCount() const
{
    int count = 0;
    if (m_detail) {
        for (const SeasonInfo &info : m_detail->seasons) {
            count += info.watchedCount;
        }
    }
    return count;
}

QString SeriesDetailModel::diskName() const
{
    if (!m_detail || m_detail->folderIds.isEmpty()) {
        return {};
    }
    const std::optional<FolderInfo> info = m_folders.folder(m_detail->folderIds.constFirst());
    return info ? info->diskName : QString();
}

QString SeriesDetailModel::folderStatus() const
{
    return !m_detail || m_detail->folderIds.isEmpty()
               ? QString()
               : LibraryPresentation::statusName(
                     LibraryPresentation::folderStatus(m_folders, m_detail->folderIds.constFirst()));
}

bool SeriesDetailModel::available() const
{
    return m_detail && LibraryPresentation::anyOnline(m_folders, m_detail->folderIds);
}
