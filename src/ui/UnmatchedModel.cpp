// SPDX-License-Identifier: GPL-3.0-or-later
#include "UnmatchedModel.h"

#include "library/FolderService.h"
#include "library/MatchService.h"
#include "library/ScanService.h"
#include "ui/LibraryPresentation.h"
#include "ui/PlayRequest.h"
#include "ui/Router.h"
#include "ui/UiLog.h"

#include <QDir>
#include <QFileInfo>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace {

QString reasonName(const UnmatchedFile &file)
{
    if (file.isExtra) {
        return {};
    }
    switch (file.reason) {
    case UnmatchedReason::ParseFailed:
        return u"unparsed"_s;
    case UnmatchedReason::Ambiguous:
        return u"ambiguous"_s;
    case UnmatchedReason::NoResult:
    case UnmatchedReason::None:
        break;
    }
    return u"noresult"_s;
}

QString keyOf(const UnmatchedModel::Row &row)
{
    return QString::number(row.file.file.fileId);
}

} // namespace

UnmatchedModel::UnmatchedModel(Database &database, FolderService &folders, ScanService &scans, MatchService &matches,
                               Router &router, QObject *parent)
    : InPlaceListModel(parent)
    , m_folders(folders)
    , m_router(router)
    , m_queries(database)
{
    m_refreshTimer.setSingleShot(true);
    m_refreshTimer.setInterval(0);
    connect(&m_refreshTimer, &QTimer::timeout, this, &UnmatchedModel::refresh);
    connect(&folders, &FolderService::foldersChanged, this, &UnmatchedModel::scheduleRefresh);
    connect(&scans, &ScanService::scanStateChanged, this, &UnmatchedModel::scheduleRefresh);
    connect(&matches, &MatchService::matchStateChanged, this, &UnmatchedModel::scheduleRefresh);
    connect(&matches, &MatchService::runFinished, this, &UnmatchedModel::scheduleRefresh);
    connect(&matches, &MatchService::manualMatchApplied, this, &UnmatchedModel::scheduleRefresh);
}

int UnmatchedModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_rows.size());
}

QVariant UnmatchedModel::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid | CheckIndexOption::ParentIsInvalid)) {
        return {};
    }
    const Row &row = m_rows.at(index.row());
    switch (role) {
    case FileIdRole:
        return row.file.file.fileId;
    case Qt::DisplayRole:
    case FileNameRole:
        return QFileInfo(row.file.file.relPath).fileName();
    case FolderPathRole:
        return row.folderPath;
    case ReasonRole:
        return reasonName(row.file);
    case EpisodeRole:
        return row.file.parsedKind == ParsedKind::Episode;
    case SavedPositionRole:
        return row.file.savedPosition;
    case AvailableRole:
        return row.available;
    case ExtrasHeaderRole:
        return row.file.file.fileId == 0;
    default:
        return {};
    }
}

QHash<int, QByteArray> UnmatchedModel::roleNames() const
{
    return {
        {FileIdRole, "fileId"},       {FileNameRole, "fileName"},         {FolderPathRole, "folderPath"},
        {ReasonRole, "reason"},       {EpisodeRole, "episode"},           {SavedPositionRole, "savedPosition"},
        {AvailableRole, "available"}, {ExtrasHeaderRole, "extrasHeader"},
    };
}

void UnmatchedModel::setExtrasShown(bool shown)
{
    if (shown == m_extrasShown) {
        return;
    }
    m_extrasShown = shown;
    if (!m_extras.isEmpty()) {
        // Never a model reset: the group row keeps the keyboard focus.
        const auto first = static_cast<int>(m_files.size()) + 1;
        const int last = first + static_cast<int>(m_extras.size()) - 1;
        if (shown) {
            beginInsertRows({}, first, last);
            m_rows = visibleRows();
            endInsertRows();
        } else {
            beginRemoveRows({}, first, last);
            m_rows = visibleRows();
            endRemoveRows();
        }
    }
    emit extrasShownChanged();
}

void UnmatchedModel::load()
{
    m_loaded = true;
    refresh();
}

bool UnmatchedModel::play(qint64 fileId)
{
    const auto row = std::ranges::find_if(m_rows, [fileId](const Row &r) { return r.file.file.fileId == fileId; });
    if (fileId <= 0 || row == m_rows.cend() || !row->available) {
        return false;
    }
    const PlayableFile &file = row->file.file;
    const std::optional<FolderInfo> folder = m_folders.folder(file.folderId);
    if (!folder) {
        return false;
    }
    const double position = row->file.savedPosition;
    m_router.play({.fileId = file.fileId,
                   .mode = position > 0.0 ? PlayRequest::Mode::Resume : PlayRequest::Mode::Start,
                   .filePath = QDir(folder->absPath).filePath(file.relPath),
                   .startSeconds = position,
                   .title = m_queries.playTitle(file.fileId).value_or(QString())});
    return true;
}

void UnmatchedModel::scheduleRefresh()
{
    if (m_loaded) {
        m_refreshTimer.start();
    }
}

void UnmatchedModel::refresh()
{
    m_refreshTimer.stop();
    if (!m_loaded) {
        return;
    }
    const auto files = m_queries.unmatchedFiles();
    if (!files) {
        qCWarning(lcUi) << "unmatched: cannot read the files:" << files.error().detail;
        return;
    }
    const int oldFiles = fileCount();
    const int oldExtras = extraCount();
    m_files.clear();
    m_extras.clear();
    for (const UnmatchedFile &file : *files) {
        const std::optional<FolderInfo> folder = m_folders.folder(file.file.folderId);
        const QString path = QDir(folder ? folder->absPath : QString()).filePath(file.file.relPath);
        (file.isExtra ? m_extras : m_files)
            .append({.file = file,
                     .folderPath = QFileInfo(path).path(),
                     .available = LibraryPresentation::anyOnline(m_folders, {file.file.folderId})});
    }
    const QList<Row> next = visibleRows();
    if (!updateRowsInPlace(m_rows, next, keyOf)) {
        beginResetModel();
        m_rows = next;
        endResetModel();
    }
    if (oldFiles != fileCount() || oldExtras != extraCount()) {
        emit countsChanged();
    }
}

QList<UnmatchedModel::Row> UnmatchedModel::visibleRows() const
{
    QList<Row> rows = m_files;
    if (!m_extras.isEmpty()) {
        rows.append(Row{});
        if (m_extrasShown) {
            rows.append(m_extras);
        }
    }
    return rows;
}
