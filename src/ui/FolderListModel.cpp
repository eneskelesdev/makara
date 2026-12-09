// SPDX-License-Identifier: GPL-3.0-or-later
#include "FolderListModel.h"

#include <QVariant>

#include <algorithm>

FolderListModel::FolderListModel(QObject *parent)
    : QAbstractListModel(parent)
{}

int FolderListModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_folders.size());
}

QVariant FolderListModel::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid | CheckIndexOption::ParentIsInvalid)) {
        return {};
    }
    const FolderInfo &folder = m_folders.at(index.row());
    switch (role) {
    case FolderIdRole:
        return folder.id;
    case Qt::DisplayRole:
    case NameRole:
        return folder.name;
    case DiskNameRole:
        return folder.diskName;
    case AbsPathRole:
        return folder.absPath;
    case StatusRole:
        return statusName(folder.status);
    case IdentityModeRole:
        return folder.identityMode == FolderIdentityMode::Uuid ? QStringLiteral("uuid") : QStringLiteral("path");
    case UuidRole:
        return folder.uuid;
    case RelPathRole:
        return folder.relPath;
    case MountPointRole:
        return folder.mountPoint;
    case LabelRole:
        return folder.label;
    case PreviousPathRole:
        return folder.previousPath;
    case LastScanAtRole:
        return folder.lastScanAt.value_or(-1);
    case ItemCountRole:
        return folder.itemCount;
    default:
        return {};
    }
}

QHash<int, QByteArray> FolderListModel::roleNames() const
{
    return {
        {FolderIdRole, "folderId"},
        {NameRole, "name"},
        {DiskNameRole, "diskName"},
        {AbsPathRole, "absPath"},
        {StatusRole, "status"},
        {IdentityModeRole, "identityMode"},
        {UuidRole, "uuid"},
        {RelPathRole, "relPath"},
        {MountPointRole, "mountPoint"},
        {LabelRole, "label"},
        {PreviousPathRole, "previousPath"},
        {LastScanAtRole, "lastScanAt"},
        {ItemCountRole, "itemCount"},
    };
}

void FolderListModel::setFolders(const QList<FolderInfo> &folders)
{
    const bool sameRows = folders.size() == m_folders.size() &&
                          std::ranges::equal(folders, m_folders, {}, &FolderInfo::id, &FolderInfo::id);
    if (!sameRows) {
        const bool countChanges = folders.size() != m_folders.size();
        beginResetModel();
        m_folders = folders;
        endResetModel();
        if (countChanges) {
            emit countChanged();
        }
        return;
    }
    for (qsizetype row = 0; row < folders.size(); ++row) {
        if (folders.at(row) != m_folders.at(row)) {
            m_folders[row] = folders.at(row);
            const QModelIndex changed = index(static_cast<int>(row));
            emit dataChanged(changed, changed);
        }
    }
}

const QList<FolderInfo> &FolderListModel::folders() const
{
    return m_folders;
}

int FolderListModel::indexOf(qint64 folderId) const
{
    const auto found = std::ranges::find(m_folders, folderId, &FolderInfo::id);
    return found == m_folders.end() ? -1 : static_cast<int>(found - m_folders.begin());
}

QString FolderListModel::statusName(FolderStatus status)
{
    switch (status) {
    case FolderStatus::Online:
        return QStringLiteral("online");
    case FolderStatus::Offline:
        return QStringLiteral("offline");
    case FolderStatus::MissingOnDisk:
        return QStringLiteral("missing");
    case FolderStatus::DuplicateUuid:
        return QStringLiteral("duplicate");
    }
    return QStringLiteral("offline");
}
