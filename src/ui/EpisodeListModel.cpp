// SPDX-License-Identifier: GPL-3.0-or-later
#include "EpisodeListModel.h"

#include "library/FolderService.h"
#include "ui/LibraryPresentation.h"
#include "ui/UiLog.h"

#include <utility>

EpisodeListModel::EpisodeListModel(Database &database, FolderService &folders, QString imagesDir, QObject *parent)
    : QAbstractListModel(parent)
    , m_database(database)
    , m_folders(folders)
    , m_imagesDir(std::move(imagesDir))
{
    connect(&folders, &FolderService::statusChanged, this,
            [this](qint64 folderId, FolderStatus /*status*/) { onFolderStatusChanged(folderId); });
}

int EpisodeListModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_rows.size());
}

QVariant EpisodeListModel::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid | CheckIndexOption::ParentIsInvalid)) {
        return {};
    }
    const EpisodeRow &row = m_rows.at(index.row());
    switch (role) {
    case FileIdRole:
        return row.fileId;
    case SeasonRole:
        return row.season;
    case EpisodeRole:
        return row.episode;
    case Qt::DisplayRole:
    case TitleRole:
        return row.title;
    case RuntimeMinRole:
        return row.runtimeMin.value_or(0);
    case StillUrlRole:
        return LibraryPresentation::imageUrl(m_imagesDir, row.stillFile);
    case OverviewRole:
        return row.overview;
    case WatchedRole:
        return row.watched;
    case ProgressRole:
        return row.progress;
    case AvailableRole:
        return LibraryPresentation::folderStatus(m_folders, row.folderId) == FolderStatus::Online;
    case IsNextRole:
        return m_nextFileId != 0 && row.fileId == m_nextFileId;
    default:
        return {};
    }
}

QHash<int, QByteArray> EpisodeListModel::roleNames() const
{
    return {
        {FileIdRole, "fileId"},       {SeasonRole, "season"},         {EpisodeRole, "episode"},
        {TitleRole, "title"},         {RuntimeMinRole, "runtimeMin"}, {StillUrlRole, "stillUrl"},
        {OverviewRole, "overview"},   {WatchedRole, "watched"},       {ProgressRole, "progress"},
        {AvailableRole, "available"}, {IsNextRole, "isNext"},
    };
}

bool EpisodeListModel::load(qint64 seriesId, int season)
{
    auto rows = LibraryQueries(m_database).episodes(seriesId, season);
    if (!rows) {
        qCWarning(lcUi) << "episodes: cannot read the library:" << rows.error().detail;
        return false;
    }
    const bool sameSeason = seriesId == m_seriesId && season == m_season;
    bool sameRows = sameSeason && rows->size() == m_rows.size();
    for (qsizetype i = 0; sameRows && i < rows->size(); ++i) {
        sameRows = rows->at(i).fileId == m_rows.at(i).fileId;
    }
    if (sameRows) {
        for (qsizetype i = 0; i < rows->size(); ++i) {
            if (rows->at(i) != m_rows.at(i)) {
                m_rows[i] = rows->at(i);
                const QModelIndex changed = index(static_cast<int>(i));
                emit dataChanged(changed, changed);
            }
        }
        return true;
    }
    const qsizetype oldCount = m_rows.size();
    beginResetModel();
    m_seriesId = seriesId;
    m_season = season;
    m_rows = std::move(*rows);
    endResetModel();
    if (oldCount != m_rows.size()) {
        emit countChanged();
    }
    if (!sameSeason) {
        emit loadedChanged();
    }
    return true;
}

bool EpisodeListModel::reload()
{
    return m_seriesId > 0 ? load(m_seriesId, m_season) : true;
}

void EpisodeListModel::setNextFileId(qint64 fileId)
{
    if (fileId == m_nextFileId) {
        return;
    }
    const qint64 previous = std::exchange(m_nextFileId, fileId);
    emitRowChanged(previous, {IsNextRole});
    emitRowChanged(fileId, {IsNextRole});
}

void EpisodeListModel::onFolderStatusChanged(qint64 folderId)
{
    for (int row = 0; row < m_rows.size(); ++row) {
        if (m_rows.at(row).folderId == folderId) {
            emit dataChanged(index(row), index(row), {AvailableRole});
        }
    }
}

void EpisodeListModel::emitRowChanged(qint64 fileId, const QList<int> &roles)
{
    if (fileId == 0) {
        return;
    }
    for (int row = 0; row < m_rows.size(); ++row) {
        if (m_rows.at(row).fileId == fileId) {
            emit dataChanged(index(row), index(row), roles);
        }
    }
}
