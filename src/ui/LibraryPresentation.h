// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "platform/FolderLocator.h"

#include <QList>
#include <QString>

class FolderService;

// Small presentation rules shared by the browsing models (T-017).
namespace LibraryPresentation {

// file:// URL of an image column value ("posters/abc.jpg") below imagesDir; empty for an empty value (QML shows the
// placeholder).
[[nodiscard]] QString imageUrl(const QString &imagesDir, const QString &relativePath);

// Current state of a library folder; Offline for an unknown id.
[[nodiscard]] FolderStatus folderStatus(const FolderService &folders, qint64 folderId);

// "available" of an item (US-021): one of its folders is Online.
[[nodiscard]] bool anyOnline(const FolderService &folders, const QList<qint64> &folderIds);

// QML name of a state: "online" | "offline" | "missingOnDisk" | "duplicateUuid".
[[nodiscard]] QString statusName(FolderStatus status);

} // namespace LibraryPresentation
