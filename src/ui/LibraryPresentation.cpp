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

QString kindName(ShelfItem::Kind kind)
{
    return kind == ShelfItem::Kind::Series ? u"series"_s : u"movie"_s;
}

QString itemKey(const ShelfItem &item)
{
    const bool series = item.kind == ShelfItem::Kind::Series;
    if (!item.pending) {
        return (series ? u"s:"_s : u"m:"_s) + QString::number(item.itemId);
    }
    if (series) {
        return u"ps:"_s + item.groupKey;
    }
    return u"pm:"_s + (item.year ? QString::number(*item.year) : QString()) + u'\x1f' + item.title;
}

FolderStatus folderStatus(const FolderService &folders, qint64 folderId)
{
    const QList<FolderInfo> all = folders.folders(); // implicitly shared, no copy of the rows
    const auto found = std::ranges::find(all, folderId, &FolderInfo::id);
    return found == all.end() ? FolderStatus::Offline : found->status;
}

QList<qint64> onlineFolders(const FolderService &folders)
{
    QList<qint64> online;
    for (const FolderInfo &folder : folders.folders()) {
        if (folder.status == FolderStatus::Online) {
            online.append(folder.id);
        }
    }
    return online;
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
