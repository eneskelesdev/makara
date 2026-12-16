// SPDX-License-Identifier: GPL-3.0-or-later
#include "BannerModel.h"

#include "library/FolderService.h"

#include <algorithm>

using namespace Qt::StringLiterals;

BannerModel::BannerModel(FolderService &folders, QObject *parent)
    : InPlaceListModel(parent)
    , m_folders(folders)
{
    connect(&folders, &FolderService::foldersChanged, this, &BannerModel::refresh);
    refresh();
}

int BannerModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_rows.size());
}

QVariant BannerModel::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid | CheckIndexOption::ParentIsInvalid)) {
        return {};
    }
    const Row &row = m_rows.at(index.row());
    switch (role) {
    case DuplicateRole:
        return row.duplicate;
    case DiskNameRole:
        return row.diskName;
    default:
        return {};
    }
}

QHash<int, QByteArray> BannerModel::roleNames() const
{
    return {{DuplicateRole, "duplicate"}, {DiskNameRole, "diskName"}};
}

void BannerModel::dismiss(int row)
{
    if (row < 0 || row >= m_rows.size() || m_rows.at(row).duplicate) {
        return;
    }
    m_dismissed.insert(m_rows.at(row).key);
    refresh();
}

void BannerModel::refresh()
{
    QList<Row> duplicates;
    QList<Row> offline;
    QSet<QString> offlineKeys;
    const auto add = [](QList<Row> &rows, const Row &row) {
        if (std::ranges::find(rows, row.key, &Row::key) == rows.end()) {
            rows.append(row);
        }
    };
    const QList<FolderInfo> folders = m_folders.folders();
    for (const FolderInfo &folder : folders) {
        const QString disk = folder.identityMode == FolderIdentityMode::Uuid ? u"disk:"_s + folder.uuid.toLower()
                                                                             : u"path:"_s + folder.relPath;
        if (folder.status == FolderStatus::DuplicateUuid) {
            add(duplicates, Row{.key = u"duplicate:"_s + disk, .duplicate = true, .diskName = folder.diskName});
        } else if (folder.status == FolderStatus::Offline) {
            const QString key = u"offline:"_s + disk;
            offlineKeys.insert(key);
            if (!m_dismissed.contains(key)) {
                add(offline, Row{.key = key, .duplicate = false, .diskName = folder.diskName});
            }
        }
    }
    m_dismissed.intersect(offlineKeys);

    const qsizetype before = m_rows.size();
    const QList<Row> next = duplicates + offline;
    if (!updateRowsInPlace(m_rows, next, [](const Row &row) { return row.key; })) {
        beginResetModel();
        m_rows = next;
        endResetModel();
    }
    if (m_rows.size() != before) {
        emit countChanged();
    }
}
