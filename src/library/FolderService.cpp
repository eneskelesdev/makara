// SPDX-License-Identifier: GPL-3.0-or-later
#include "FolderService.h"

#include "Clock.h"
#include "Database.h"
#include "platform/FileSystemProbe.h"
#include "platform/VolumeLog.h"
#include "platform/VolumeSource.h"
#include "repositories/FolderRepository.h"
#include "repositories/MediaFileRepository.h"
#include "repositories/MetadataRepository.h"
#include "ui/FolderListModel.h"

#include <QDir>
#include <QFileInfo>

#include <algorithm>
#include <utility>

namespace {

bool isReachable(FolderStatus status)
{
    return status == FolderStatus::Online || status == FolderStatus::MissingOnDisk;
}

bool overlaps(const QString &a, const QString &b)
{
    return FolderLocator::isPathWithin(a, b) || FolderLocator::isPathWithin(b, a);
}

QString folderName(const QString &absPath)
{
    const QString name = QFileInfo(absPath).fileName();
    return name.isEmpty() ? absPath : name;
}

QString logError(const Error &error)
{
    return QString::fromLatin1(errorCodeName(error.code)) + QLatin1String(": ") + error.detail;
}

} // namespace

FolderService::FolderService(Database &database, VolumeSource &volumes, const Clock &clock,
                             const FileSystemProbe &probe, Options options, QObject *parent)
    : QObject(parent)
    , m_database(database)
    , m_volumes(volumes)
    , m_clock(clock)
    , m_probe(probe)
    , m_options(std::move(options))
    , m_model(new FolderListModel(this))
{
    connect(&m_volumes, &VolumeSource::changed, this, &FolderService::refresh);
    refresh();
}

FolderService::~FolderService() = default;

QList<FolderInfo> FolderService::folders() const
{
    return m_model->folders();
}

std::optional<FolderInfo> FolderService::folder(qint64 id) const
{
    const int row = m_model->indexOf(id);
    if (row < 0) {
        return std::nullopt;
    }
    return m_model->folders().at(row);
}

FolderListModel *FolderService::model() const
{
    return m_model;
}

QString FolderService::duplicateDiskName() const
{
    const QList<FolderInfo> &all = m_model->folders();
    const auto found = std::ranges::find(all, FolderStatus::DuplicateUuid, &FolderInfo::status);
    return found == all.end() ? QString() : found->diskName;
}

FolderInfo FolderService::resolveOne(FolderRecord record)
{
    FolderRepository repository(m_database, m_clock);
    const bool uuidMode = record.identityMode == FolderIdentityMode::Uuid;

    std::optional<VolumeRecord> lastSeen;
    if (uuidMode) {
        if (auto volume = repository.volume(record.volumeUuid)) {
            lastSeen = *volume;
        } else {
            qCWarning(lcVolume) << "reading disk" << record.volumeUuid << "failed:" << logError(volume.error());
        }
    }

    const FolderResolution resolution = FolderLocator::resolve(record, m_volumes.volumes(), m_probe, lastSeen);
    const bool reachable = isReachable(resolution.status);

    if (reachable && uuidMode &&
        (!lastSeen || lastSeen->label != resolution.label || lastSeen->lastMountPoint != resolution.mountPoint)) {
        if (auto done = repository.upsertVolume(record.volumeUuid, resolution.label, resolution.mountPoint); !done) {
            qCWarning(lcVolume) << "storing disk" << record.volumeUuid << "failed:" << logError(done.error());
        }
    }
    if (reachable && resolution.remounted) {
        if (auto moved = repository.updatePath(record.id, resolution.absPath); !moved) {
            qCWarning(lcVolume) << "storing the new path of folder" << record.id
                                << "failed:" << logError(moved.error());
        } else if (*moved) {
            qCInfo(lcVolume) << "folder" << record.id << "is now at" << resolution.absPath << "(was"
                             << record.lastAbsPath << ")";
            record.previousAbsPath = record.lastAbsPath;
            record.lastAbsPath = resolution.absPath;
        }
    }

    int itemCount = 0;
    if (auto count = MediaFileRepository(m_database, m_clock).countByFolder(record.id)) {
        itemCount = *count;
    }
    const int missingCount = MediaFileRepository(m_database, m_clock).countMissing(record.id).value_or(0);

    const QString absPath = reachable ? resolution.absPath : record.lastAbsPath;
    return FolderInfo{
        .id = record.id,
        .identityMode = record.identityMode,
        .status = resolution.status,
        .name = folderName(absPath),
        .diskName = resolution.diskName,
        .absPath = absPath,
        .uuid = record.volumeUuid,
        .relPath = record.relPath,
        .mountPoint = resolution.mountPoint.isEmpty() && lastSeen ? lastSeen->lastMountPoint : resolution.mountPoint,
        .label = resolution.label.isEmpty() && lastSeen ? lastSeen->label : resolution.label,
        .previousPath = reachable ? record.previousAbsPath : QString(),
        .lastScanAt = record.lastScanAt,
        .itemCount = itemCount,
        .missingCount = missingCount,
    };
}

void FolderService::refresh()
{
    auto records = FolderRepository(m_database, m_clock).list();
    if (!records) {
        qCWarning(lcVolume) << "reading library folders failed:" << logError(records.error());
        return;
    }

    QList<FolderInfo> infos;
    infos.reserve(records->size());
    for (const FolderRecord &record : std::as_const(*records)) {
        infos.append(resolveOne(record));
    }

    QList<std::pair<qint64, FolderStatus>> changes;
    for (const FolderInfo &info : std::as_const(infos)) {
        if (const std::optional<FolderInfo> before = folder(info.id); before && before->status != info.status) {
            changes.append({info.id, info.status});
        }
    }

    const bool changed = infos != m_model->folders();
    m_model->setFolders(infos);
    for (const auto &[id, status] : std::as_const(changes)) {
        qCInfo(lcVolume) << "folder" << id << "state:" << FolderListModel::statusName(status);
        emit statusChanged(id, status);
    }
    if (changed) {
        emit foldersChanged();
    }
}

std::expected<PathIdentity, FolderService::AddError> FolderService::checkFolder(const QString &path) const
{
    const QString canonical = path.isEmpty() ? QString() : QFileInfo(path).canonicalFilePath();
    if (canonical.isEmpty() || !m_probe.isReadableDir(canonical)) {
        qCInfo(lcVolume) << "folder not added, not readable:" << path;
        return std::unexpected(AddError::Unreadable);
    }

    const PathIdentity identity = FolderLocator::identifyPath(canonical, m_volumes.volumes());

    auto records = FolderRepository(m_database, m_clock).list();
    if (!records) {
        qCWarning(lcVolume) << "reading library folders failed:" << logError(records.error());
        return std::unexpected(AddError::Storage);
    }
    for (const FolderRecord &record : std::as_const(*records)) {
        const bool sameDisk = record.identityMode == identity.mode &&
                              (identity.mode == FolderIdentityMode::Path ||
                               record.volumeUuid.compare(identity.volumeUuid, Qt::CaseInsensitive) == 0);
        // A path-mode record's rel_path is its absolute path: compared with the chosen path whatever the folder's
        // state, so an offline share's folder is not added again as a folder of the disk below it.
        const bool samePath = record.identityMode == FolderIdentityMode::Path &&
                              overlaps(QDir::cleanPath(record.relPath), identity.absPath);
        if (samePath || (sameDisk && overlaps(QDir::cleanPath(record.relPath), identity.relPath))) {
            qCInfo(lcVolume) << "folder not added, overlaps folder" << record.id << ":" << canonical;
            return std::unexpected(AddError::Duplicate);
        }
    }
    for (const FolderInfo &info : m_model->folders()) {
        if (isReachable(info.status) && overlaps(QDir::cleanPath(info.absPath), canonical)) {
            qCInfo(lcVolume) << "folder not added, overlaps folder" << info.id << ":" << canonical;
            return std::unexpected(AddError::Duplicate);
        }
    }

    return identity;
}

bool FolderService::needsTemporaryWarning(const QString &path) const
{
    const auto identity = checkFolder(path);
    return identity && m_volumes.isTemporaryLocation(identity->absPath);
}

std::expected<FolderInfo, FolderService::AddError> FolderService::addFolder(const QString &path)
{
    const auto checked = checkFolder(path);
    if (!checked) {
        return std::unexpected(checked.error());
    }
    const PathIdentity &identity = *checked;

    FolderRepository repository(m_database, m_clock);
    auto added = repository.add(NewFolder{
        .identityMode = identity.mode,
        .volumeUuid = identity.volumeUuid,
        .relPath = identity.relPath,
        .absPath = identity.absPath,
    });
    if (!added) {
        if (added.error().code == ErrorCode::ConstraintViolation) {
            return std::unexpected(AddError::Duplicate);
        }
        qCWarning(lcVolume) << "adding folder failed:" << logError(added.error());
        return std::unexpected(AddError::Storage);
    }
    if (identity.mode == FolderIdentityMode::Uuid) {
        if (auto done = repository.upsertVolume(identity.volumeUuid, identity.label, identity.mountPoint); !done) {
            qCWarning(lcVolume) << "storing disk" << identity.volumeUuid << "failed:" << logError(done.error());
        }
    }
    qCInfo(lcVolume) << "folder" << added->id << "added:" << identity.absPath
                     << (identity.mode == FolderIdentityMode::Uuid ? "by disk id" : "by path");

    refresh();
    const qint64 id = added->id;
    emit scanRequested(id);
    if (std::optional<FolderInfo> info = folder(id)) {
        return *info;
    }
    FolderInfo info; // listed by refresh() unless the database failed meanwhile
    info.id = id;
    return info;
}

std::expected<void, Error> FolderService::removeFolder(qint64 id)
{
    FolderRepository repository(m_database, m_clock);
    auto files = MediaFileRepository(m_database, m_clock).listByFolder(id);
    if (!files) {
        return std::unexpected(files.error());
    }
    auto done = m_database.transaction([&]() -> std::expected<void, Error> {
        if (auto removed = repository.remove(id); !removed) {
            return removed;
        }
        if (auto pruned = MetadataRepository(m_database, m_clock).pruneOrphans(); !pruned) {
            return std::unexpected(pruned.error());
        }
        return {};
    });
    if (!done) {
        qCWarning(lcVolume) << "removing folder" << id << "failed:" << logError(done.error());
        return done;
    }

    deleteSubtitleCopies(*files);
    qCInfo(lcVolume) << "folder" << id << "removed with" << files->size() << "file records";
    refresh();
    return {};
}

void FolderService::deleteSubtitleCopies(const QList<MediaFileRecord> &files) const
{
    // Subtitle copies live in Makara's data directory (subtitles/<file_id>/), never in the library folder.
    if (m_options.subtitlesDir.isEmpty()) {
        return;
    }
    const QDir subtitles(m_options.subtitlesDir);
    for (const MediaFileRecord &file : files) {
        const QString name = QString::number(file.id);
        if (subtitles.exists(name)) {
            QDir(subtitles.filePath(name)).removeRecursively();
        }
    }
}

int FolderService::missingCount() const
{
    int count = 0;
    for (const FolderInfo &info : m_model->folders()) {
        count += info.status == FolderStatus::Online ? info.missingCount : 0;
    }
    return count;
}

std::expected<int, Error> FolderService::removeMissing()
{
    refresh(); // the state right now: records of a folder that is not Online stay (US-021)
    MediaFileRepository repository(m_database, m_clock);
    QList<MediaFileRecord> gone;
    QList<qint64> rescan;
    for (const FolderInfo &info : folders()) {
        if (info.status != FolderStatus::Online || info.missingCount == 0) {
            continue;
        }
        auto files = repository.listMissing(info.id);
        if (!files) {
            return std::unexpected(files.error());
        }
        for (const MediaFileRecord &file : std::as_const(*files)) {
            if (!m_probe.exists(QDir(info.absPath).filePath(file.relPath))) {
                gone.append(file);
            } else if (!rescan.contains(info.id)) {
                rescan.append(info.id); // it is back since the last scan: keep it
            }
        }
    }
    QList<qint64> ids;
    for (const MediaFileRecord &file : std::as_const(gone)) {
        ids.append(file.id);
    }
    auto done = m_database.transaction([&]() -> std::expected<void, Error> {
        if (auto removed = repository.remove(ids); !removed) {
            return removed;
        }
        if (auto pruned = MetadataRepository(m_database, m_clock).pruneOrphans(); !pruned) {
            return std::unexpected(pruned.error());
        }
        return {};
    });
    if (!done) {
        qCWarning(lcVolume) << "removing missing files failed:" << logError(done.error());
        return std::unexpected(done.error());
    }
    deleteSubtitleCopies(gone);
    qCInfo(lcVolume) << gone.size() << "missing file records removed";
    refresh();
    for (const qint64 id : std::as_const(rescan)) {
        emit scanRequested(id);
    }
    return static_cast<int>(gone.size());
}

QString FolderService::cleanMissing()
{
    //% "Couldn’t update the library"
    return removeMissing() ? QString() : qtTrId("err_library_db");
}

QString FolderService::addFromUrl(const QUrl &url)
{
    const QString path = url.isLocalFile() ? url.toLocalFile() : QString();
    const auto added = addFolder(path);
    return added ? QString() : errorMessage(added.error());
}

bool FolderService::isTemporaryUrl(const QUrl &url) const
{
    return url.isLocalFile() && needsTemporaryWarning(url.toLocalFile());
}

QString FolderService::remove(qint64 id)
{
    if (auto done = removeFolder(id); !done) {
        //% "Couldn’t update the library"
        return qtTrId("err_library_db");
    }
    return {};
}

QString FolderService::addFromUrlId(const QUrl &url)
{
    const QString path = url.isLocalFile() ? url.toLocalFile() : QString();
    const auto added = addFolder(path);
    return added ? QString() : QString::fromLatin1(errorMessageId(added.error()));
}

QString FolderService::errorMessage(AddError error)
{
    return qtTrId(errorMessageId(error));
}

const char *FolderService::errorMessageId(AddError error)
{
    switch (error) {
    case AddError::Unreadable:
        //% "Folder can’t be read"
        return QT_TRID_NOOP("err_folder_read");
    case AddError::Duplicate:
        //% "This folder is already in the library"
        return QT_TRID_NOOP("err_folder_dup");
    case AddError::Storage:
        break;
    }
    //% "Couldn’t update the library"
    return QT_TRID_NOOP("err_library_db");
}
