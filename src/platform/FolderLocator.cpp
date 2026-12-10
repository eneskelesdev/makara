// SPDX-License-Identifier: GPL-3.0-or-later
#include "FolderLocator.h"

#include <QDir>
#include <QSet>

namespace {

const QLatin1Char kSeparator('/');

// `fullPath` must be within `base`; returns the part below it ("" or "/x/y").
QString pathBelow(const QString &fullPath, const QString &base)
{
    if (base == QLatin1String("/")) {
        return fullPath == base ? QString() : fullPath;
    }
    return fullPath.mid(base.size());
}

QString joinPath(const QString &base, const QString &below)
{
    return QDir::cleanPath(base + kSeparator + below);
}

// A mount whose mount point is used again by a later entry is hidden (overmounted) and not reachable.
bool isHidden(const QList<MountedVolume> &volumes, qsizetype index)
{
    for (qsizetype i = index + 1; i < volumes.size(); ++i) {
        if (volumes[i].mountPoint == volumes[index].mountPoint) {
            return true;
        }
    }
    return false;
}

// Identity of the file system behind a mount: the device number, or the source if no number is known.
QString deviceKey(const MountedVolume &volume)
{
    return volume.devNum != 0 ? QString::number(volume.devNum) : volume.device;
}

QString fsRootOf(const MountedVolume &volume)
{
    return volume.fsRoot.isEmpty() ? QStringLiteral("/") : QDir::cleanPath(volume.fsRoot);
}

// The mount that holds `path`: the longest mount point containing it; on the same mount point the later mount (on
// top) wins.
std::optional<qsizetype> containingMount(const QString &path, const QList<MountedVolume> &volumes)
{
    std::optional<qsizetype> best;
    for (qsizetype i = 0; i < volumes.size(); ++i) {
        const QString mountPoint = QDir::cleanPath(volumes[i].mountPoint);
        if (!FolderLocator::isPathWithin(path, mountPoint)) {
            continue;
        }
        if (!best || mountPoint.size() >= QDir::cleanPath(volumes[*best].mountPoint).size()) {
            best = i;
        }
    }
    return best;
}

// True if a mount made after `index` sits on `path` or on a directory between the mount point of `index` and `path`:
// the folder then shows that other file system's contents (QA T-007, US-033).
bool isCoveredByLaterMount(const QList<MountedVolume> &volumes, qsizetype index, const QString &path)
{
    const QString base = QDir::cleanPath(volumes[index].mountPoint);
    for (qsizetype i = index + 1; i < volumes.size(); ++i) {
        const QString mountPoint = QDir::cleanPath(volumes[i].mountPoint);
        if (mountPoint.size() > base.size() && FolderLocator::isPathWithin(mountPoint, base) &&
            FolderLocator::isPathWithin(path, mountPoint)) {
            return true;
        }
    }
    return false;
}

bool sameUuid(const QString &a, const QString &b)
{
    return !a.isEmpty() && a.compare(b, Qt::CaseInsensitive) == 0;
}

} // namespace

bool FolderLocator::isPathWithin(const QString &path, const QString &base)
{
    if (base.isEmpty() || path.isEmpty()) {
        return false;
    }
    if (base == QLatin1String("/")) {
        return path.startsWith(kSeparator);
    }
    return path == base || (path.startsWith(base) && path.at(base.size()) == kSeparator);
}

QString FolderLocator::diskName(FolderIdentityMode mode, const QString &label, const QString &mountPoint,
                                const QString &folderPath)
{
    if (mode == FolderIdentityMode::Path) {
        return folderPath;
    }
    if (!label.isEmpty()) {
        return label;
    }
    if (mountPoint == QLatin1String("/")) {
        //% "System disk"
        return qtTrId("system_disk");
    }
    const QString cleaned = QDir::cleanPath(mountPoint);
    const QString name = cleaned.section(kSeparator, -1);
    return name.isEmpty() ? folderPath : name;
}

FolderResolution FolderLocator::resolve(const FolderRecord &folder, const QList<MountedVolume> &volumes,
                                        const FileSystemProbe &probe, const std::optional<VolumeRecord> &lastSeen)
{
    FolderResolution result;
    result.absPath = folder.lastAbsPath;

    if (folder.identityMode == FolderIdentityMode::Path) {
        result.absPath = folder.relPath;
        result.diskName = diskName(FolderIdentityMode::Path, {}, {}, folder.relPath);
        // The share's mount point is an empty directory on the disk below while the share is not mounted: the path
        // counts only if the mount holding it has no UUID (the share itself), or if no mount is listed at all.
        const QString path = QDir::cleanPath(folder.relPath);
        const std::optional<qsizetype> holder = containingMount(path, volumes);
        const bool heldByShare = !holder || volumes[*holder].uuid.isEmpty();
        // Only the share's own mount point is the folder's; the disk below an unmounted share ("/") is not.
        if (holder && heldByShare) {
            result.mountPoint = volumes[*holder].mountPoint;
        }
        result.status =
            heldByShare && probe.isReadableDir(folder.relPath) ? FolderStatus::Online : FolderStatus::Offline;
        return result;
    }

    QList<qsizetype> matches;
    QSet<QString> devices;
    for (qsizetype i = 0; i < volumes.size(); ++i) {
        if (sameUuid(volumes[i].uuid, folder.volumeUuid)) {
            matches.append(i);
            devices.insert(deviceKey(volumes[i]));
        }
    }

    if (matches.isEmpty()) {
        result.status = FolderStatus::Offline;
        result.diskName =
            lastSeen ? diskName(FolderIdentityMode::Uuid, lastSeen->label, lastSeen->lastMountPoint, folder.lastAbsPath)
                     : diskName(FolderIdentityMode::Uuid, {}, {}, folder.lastAbsPath);
        return result;
    }

    const MountedVolume &first = volumes[matches.first()];
    result.label = first.label;
    result.diskName = diskName(FolderIdentityMode::Uuid, first.label, first.mountPoint, folder.lastAbsPath);
    if (devices.size() > 1) {
        result.status = FolderStatus::DuplicateUuid;
        return result;
    }

    // One file system, maybe mounted several times: take the visible mount that exposes relPath with the most
    // specific fsRoot; on a tie prefer the one that gives the last known path (stable), then mount order.
    std::optional<qsizetype> best;
    QString bestPath;
    for (const qsizetype index : std::as_const(matches)) {
        const MountedVolume &volume = volumes[index];
        const QString root = fsRootOf(volume);
        if (isHidden(volumes, index) || !isPathWithin(folder.relPath, root)) {
            continue;
        }
        const QString path = joinPath(volume.mountPoint, pathBelow(folder.relPath, root));
        if (!best) {
            best = index;
            bestPath = path;
            continue;
        }
        const qsizetype bestRootSize = fsRootOf(volumes[*best]).size();
        if (root.size() > bestRootSize ||
            (root.size() == bestRootSize && path == folder.lastAbsPath && bestPath != folder.lastAbsPath)) {
            best = index;
            bestPath = path;
        }
    }
    if (!best) {
        result.status = FolderStatus::Offline;
        return result;
    }

    const MountedVolume &volume = volumes[*best];
    result.mountPoint = volume.mountPoint;
    result.label = volume.label;
    result.diskName = diskName(FolderIdentityMode::Uuid, volume.label, volume.mountPoint, bestPath);
    result.absPath = bestPath;
    if (!folder.lastAbsPath.isEmpty() && QDir::cleanPath(folder.lastAbsPath) != bestPath) {
        result.remounted = true;
        result.previousPath = folder.lastAbsPath;
    }
    if (isCoveredByLaterMount(volumes, *best, bestPath)) {
        result.status = FolderStatus::Offline;
        return result;
    }
    result.status = probe.isReadableDir(bestPath) ? FolderStatus::Online : FolderStatus::MissingOnDisk;
    return result;
}

PathIdentity FolderLocator::identifyPath(const QString &absPath, const QList<MountedVolume> &volumes)
{
    PathIdentity identity;
    identity.absPath = QDir::cleanPath(absPath);
    identity.relPath = identity.absPath;

    const std::optional<qsizetype> best = containingMount(identity.absPath, volumes);
    if (best) {
        const MountedVolume &volume = volumes[*best];
        identity.mountPoint = volume.mountPoint;
        identity.label = volume.label;
        if (!volume.uuid.isEmpty()) {
            identity.mode = FolderIdentityMode::Uuid;
            identity.volumeUuid = volume.uuid;
            identity.relPath =
                joinPath(fsRootOf(volume), pathBelow(identity.absPath, QDir::cleanPath(volume.mountPoint)));
        }
    }
    identity.diskName = diskName(identity.mode, identity.label, identity.mountPoint, identity.absPath);
    return identity;
}
