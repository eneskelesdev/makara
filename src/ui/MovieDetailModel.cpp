// SPDX-License-Identifier: GPL-3.0-or-later
#include "MovieDetailModel.h"

#include "library/FolderService.h"
#include "ui/LibraryPresentation.h"
#include "ui/UiLog.h"

#include <QDir>
#include <QFileInfo>

#include <utility>

MovieDetailModel::MovieDetailModel(Database &database, FolderService &folders, QString imagesDir, QObject *parent)
    : QObject(parent)
    , m_database(database)
    , m_folders(folders)
    , m_imagesDir(std::move(imagesDir))
{
    connect(&folders, &FolderService::statusChanged, this, [this](qint64 changed, FolderStatus /*status*/) {
        // Another copy of the movie may be the one to play now.
        const bool shown = changed == folderId();
        reload();
        if (shown) {
            emit availabilityChanged();
        }
    });
}

bool MovieDetailModel::load(qint64 movieId)
{
    QList<qint64> online;
    for (const FolderInfo &folder : m_folders.folders()) {
        if (folder.status == FolderStatus::Online) {
            online.append(folder.id);
        }
    }
    auto detail = LibraryQueries(m_database).movieDetail(movieId, online);
    if (!detail) {
        qCWarning(lcUi) << "movie detail: cannot read the library:" << detail.error().detail;
        return false;
    }
    if (movieId == m_movieId && *detail == m_detail) {
        return true;
    }
    m_movieId = movieId;
    m_detail = std::move(*detail);
    emit detailChanged();
    emit availabilityChanged();
    return true;
}

bool MovieDetailModel::reload()
{
    return m_movieId > 0 ? load(m_movieId) : true;
}

QString MovieDetailModel::title() const
{
    return m_detail ? m_detail->title : QString();
}

QString MovieDetailModel::originalTitle() const
{
    return m_detail ? m_detail->originalTitle : QString();
}

int MovieDetailModel::year() const
{
    return m_detail ? m_detail->year.value_or(0) : 0;
}

int MovieDetailModel::runtimeMin() const
{
    return m_detail ? m_detail->runtimeMin.value_or(0) : 0;
}

QStringList MovieDetailModel::genres() const
{
    return m_detail ? m_detail->genres : QStringList();
}

double MovieDetailModel::rating() const
{
    return m_detail ? m_detail->rating.value_or(0.0) : 0.0;
}

QString MovieDetailModel::overview() const
{
    return m_detail ? m_detail->overview : QString();
}

QString MovieDetailModel::posterUrl() const
{
    return m_detail ? LibraryPresentation::imageUrl(m_imagesDir, m_detail->posterFile) : QString();
}

QString MovieDetailModel::backdropUrl() const
{
    return m_detail ? LibraryPresentation::imageUrl(m_imagesDir, m_detail->backdropFile) : QString();
}

qint64 MovieDetailModel::fileId() const
{
    return m_detail && m_detail->file ? m_detail->file->fileId : 0;
}

QString MovieDetailModel::fileName() const
{
    return m_detail && m_detail->file ? QFileInfo(m_detail->file->relPath).fileName() : QString();
}

QString MovieDetailModel::folderPath() const
{
    const std::optional<FolderInfo> info = folderId() == 0 ? std::nullopt : m_folders.folder(folderId());
    return info ? QFileInfo(QDir(info->absPath).filePath(m_detail->file->relPath)).path() : QString();
}

double MovieDetailModel::savedPosition() const
{
    return m_detail ? m_detail->positionS.value_or(0.0) : 0.0;
}

double MovieDetailModel::duration() const
{
    return m_detail ? m_detail->durationS.value_or(0.0) : 0.0;
}

bool MovieDetailModel::watched() const
{
    return m_detail && m_detail->watched;
}

QString MovieDetailModel::diskName() const
{
    const qint64 folder = folderId();
    if (folder == 0) {
        return {};
    }
    const std::optional<FolderInfo> info = m_folders.folder(folder);
    return info ? info->diskName : QString();
}

QString MovieDetailModel::folderStatus() const
{
    const qint64 folder = folderId();
    return folder == 0 ? QString()
                       : LibraryPresentation::statusName(LibraryPresentation::folderStatus(m_folders, folder));
}

bool MovieDetailModel::available() const
{
    const qint64 folder = folderId();
    return folder != 0 && LibraryPresentation::folderStatus(m_folders, folder) == FolderStatus::Online;
}

qint64 MovieDetailModel::folderId() const
{
    return m_detail && m_detail->file ? m_detail->file->folderId : 0;
}
