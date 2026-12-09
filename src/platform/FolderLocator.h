// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "FileSystemProbe.h"
#include "VolumeSource.h"
#include "repositories/FolderRepository.h"

#include <QList>
#include <QString>

#include <optional>

// State of a library folder (US-033, ADR-006). Only Online folders may be scanned for missing files; the records of
// a folder in any other state are never deleted nor marked "not found" (US-021, US-030).
enum class FolderStatus {
    Online,        // the file system is mounted and the folder is there
    Offline,       // the file system (or, in path mode, the path) is not available
    MissingOnDisk, // the file system is mounted but the folder is not on it
    DuplicateUuid, // two different devices carry the folder's file system UUID; treated like Offline
};

struct FolderResolution
{
    FolderStatus status = FolderStatus::Offline;
    // Online / MissingOnDisk: the folder's path on the current mount. Otherwise the last known path.
    QString absPath;
    QString diskName;       // "Arsiv", "Sistem diski", the folder path in path mode (see FolderLocator::diskName)
    QString mountPoint;     // of the matched file system; empty if none
    QString label;          // of the matched file system; empty if none
    bool remounted = false; // the file system is mounted somewhere else than last time
    QString previousPath;   // remounted: the last known path (FolderRecord::lastAbsPath)
};

// What identifies a folder that is being added (ADR-006): uuid + path inside the file system, or the absolute path.
struct PathIdentity
{
    FolderIdentityMode mode = FolderIdentityMode::Path;
    QString volumeUuid; // Uuid mode only
    QString relPath;    // Uuid: fsRoot + path below the mount point ("/@home/u/Filmler"); Path: the absolute path
    QString absPath;    // the cleaned absolute path
    QString mountPoint; // of the file system holding the path; empty if none is listed
    QString label;
    QString diskName;
};

// Pure folder state logic (ADR-006, ADR-010): no I/O except through FileSystemProbe.
class FolderLocator
{
public:
    // Rules (US-033):
    //  - Uuid mode: the volumes with the folder's UUID are looked up; mounts of the same device (devNum) are one file
    //    system (btrfs subvolumes, bind mounts). None -> Offline (even if another disk sits on the old mount point);
    //    two or more devices -> DuplicateUuid; one -> absPath = mountPoint + (relPath - fsRoot), Online if that is a
    //    readable directory, else MissingOnDisk. A different path than lastAbsPath sets remounted/previousPath.
    //    If no mount of the device exposes relPath (another btrfs subvolume), the folder is Offline. A later mount on
    //    the folder path, or on a directory between the disk's mount point and the folder, hides the folder: Offline.
    //    UUIDs are compared case-insensitively.
    //  - Path mode: Online only if relPath is a readable directory AND the mount holding it (longest mount point
    //    prefix) has no UUID, or no mount holds it at all. An unmounted network share leaves an empty, readable mount
    //    point directory on the system disk; that one is Offline, so a scan never takes it as an empty folder
    //    (US-021).
    // `lastSeen` (volumes table) only names the disk of an offline folder.
    [[nodiscard]] static FolderResolution resolve(const FolderRecord &folder, const QList<MountedVolume> &volumes,
                                                  const FileSystemProbe &probe,
                                                  const std::optional<VolumeRecord> &lastSeen = std::nullopt);

    // Identity of a folder chosen by the user: the mount with the longest mount point prefix holds it;
    // relPath = fsRoot + (absPath - mountPoint). A file system without UUID (or no listed mount) gives path mode.
    // Precondition: `absPath` is canonical (QFileInfo::canonicalFilePath(): symbolic links resolved). Otherwise a
    // folder reached through a link would get the UUID of the disk holding the link, not of the one holding the
    // folder; FolderService::addFolder() canonicalises before calling this and before its duplicate check.
    [[nodiscard]] static PathIdentity identifyPath(const QString &absPath, const QList<MountedVolume> &volumes);

    // Disk name shown to the user: the label if any; else the last component of the mount point; "System disk"
    // (qtTrId "system_disk") for "/"; in path mode (or with no mount point known) the folder path.
    [[nodiscard]] static QString diskName(FolderIdentityMode mode, const QString &label, const QString &mountPoint,
                                          const QString &folderPath);

    // True if `path` is `base` or below it, compared by whole path components ("/media/a" is not within "/med").
    [[nodiscard]] static bool isPathWithin(const QString &path, const QString &base);
};
