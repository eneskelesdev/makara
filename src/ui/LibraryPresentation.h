// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "library/LibraryQueries.h"
#include "platform/FolderLocator.h"

#include <QList>
#include <QString>

class FolderService;

// Small presentation rules shared by the browsing models (T-017).
namespace LibraryPresentation {

// file:// URL of an image column value ("posters/abc.jpg") below imagesDir; empty for an empty value (QML shows the
// placeholder).
[[nodiscard]] QString imageUrl(const QString &imagesDir, const QString &relativePath);

// QML name of an item kind: "movie" | "series".
[[nodiscard]] QString kindName(ShelfItem::Kind kind);

// Identity of a shelf / grid row across reloads (InPlaceListModel keys): a matched movie / series by id, a pending
// movie by parsed title + year, a pending series by its group key.
[[nodiscard]] QString itemKey(const ShelfItem &item);

// Current state of a library folder; Offline for an unknown id.
[[nodiscard]] FolderStatus folderStatus(const FolderService &folders, qint64 folderId);

// Ids of the folders that are Online now.
[[nodiscard]] QList<qint64> onlineFolders(const FolderService &folders);

// "available" of an item (US-021): one of its folders is Online.
[[nodiscard]] bool anyOnline(const FolderService &folders, const QList<qint64> &folderIds);

// QML name of a state: "online" | "offline" | "missingOnDisk" | "duplicateUuid".
[[nodiscard]] QString statusName(FolderStatus status);

} // namespace LibraryPresentation
