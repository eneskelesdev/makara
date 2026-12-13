// SPDX-License-Identifier: GPL-3.0-or-later
#include "LibraryPresentation.h"

#include "library/FolderService.h"

#include <QDir>
#include <QUrl>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace LibraryPresentation {

QString imageUrl(const QString &imagesDir, const QString &relativePath)
{
    if (relativePath.isEmpty()) {
        return {};
    }
    return QUrl::fromLocalFile(QDir(imagesDir).filePath(relativePath)).toString();
}

FolderStatus folderStatus(const FolderService &folders, qint64 folderId)
{
    const QList<FolderInfo> all = folders.folders(); // implicitly shared, no copy of the rows
    const auto found = std::ranges::find(all, folderId, &FolderInfo::id);
    return found == all.end() ? FolderStatus::Offline : found->status;
}

bool anyOnline(const FolderService &folders, const QList<qint64> &folderIds)
{
    const QList<FolderInfo> all = folders.folders();
    return std::ranges::any_of(all, [&folderIds](const FolderInfo &info) {
        return info.status == FolderStatus::Online && folderIds.contains(info.id);
    });
}

QString statusName(FolderStatus status)
{
    switch (status) {
    case FolderStatus::Online:
        return u"online"_s;
    case FolderStatus::MissingOnDisk:
        return u"missingOnDisk"_s;
    case FolderStatus::DuplicateUuid:
        return u"duplicateUuid"_s;
    case FolderStatus::Offline:
        break;
    }
    return u"offline"_s;
}

} // namespace LibraryPresentation
