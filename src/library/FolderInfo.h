// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "platform/FolderLocator.h"
#include "repositories/FolderRepository.h"

#include <QString>

#include <optional>

// One library folder as the Settings > Library list shows it (FolderService -> FolderListModel): the stored record
// joined with its current resolution (FolderLocator) and item count. Value type.
struct FolderInfo
{
    qint64 id = 0;
    FolderIdentityMode identityMode = FolderIdentityMode::Path;
    FolderStatus status = FolderStatus::Offline;
    QString name;       // last component of absPath ("Filmler"); the whole path for "/"
    QString diskName;   // FolderLocator::diskName rule (T-007)
    QString absPath;    // current path (Online / MissingOnDisk), otherwise the last known one
    QString uuid;       // Uuid mode only; shown in the folder details only (US-021)
    QString relPath;    // Uuid: path inside the file system; Path: the absolute path
    QString mountPoint; // of the file system currently holding the folder; empty if none
    QString label;      // file system label (current, or last seen for an offline disk)
    // "Disk mounted at a new path (was: …)": the path before the last move, only while the disk is mounted
    // (Online / MissingOnDisk); empty otherwise.
    QString previousPath;
    std::optional<qint64> lastScanAt;
    int itemCount = 0;    // every file record, missing ones included
    int missingCount = 0; // marked missing (US-030)

    friend bool operator==(const FolderInfo &, const FolderInfo &) = default;
};
