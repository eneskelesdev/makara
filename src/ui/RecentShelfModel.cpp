// SPDX-License-Identifier: GPL-3.0-or-later
#include "RecentShelfModel.h"

#include "ui/LibraryPresentation.h"

#include <utility>

RecentShelfModel::RecentShelfModel(QString imagesDir, QObject *parent)
    : InPlaceListModel(parent)
    , m_imagesDir(std::move(imagesDir))
{}

int RecentShelfModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_items.size());
}

QVariant RecentShelfModel::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid | CheckIndexOption::ParentIsInvalid)) {
        return {};
    }
    const ShelfItem &item = m_items.at(index.row());
    switch (role) {
    case ItemIdRole:
        return item.itemId;
    case KindRole:
        return LibraryPresentation::kindName(item.kind);
    case Qt::DisplayRole:
    case TitleRole:
        return item.title;
    case YearRole:
        return item.year.value_or(0);
    case PosterUrlRole:
        return imageUrl(item.posterFile);
    case WatchedRole:
        return item.watched;
    case ProgressRole:
        return item.progress;
    case MatchPendingRole:
        return item.pending;
    case AvailableRole:
        return item.available;
    default:
        return {};
    }
}

QHash<int, QByteArray> RecentShelfModel::roleNames() const
{
    return {
        {ItemIdRole, "itemId"},   {KindRole, "kind"},           {TitleRole, "title"},
        {YearRole, "year"},       {PosterUrlRole, "posterUrl"}, {MatchPendingRole, "matchPending"},
        {WatchedRole, "watched"}, {ProgressRole, "progress"},   {AvailableRole, "available"},
    };
}

void RecentShelfModel::setItems(const QList<ShelfItem> &items)
{
    const qsizetype oldCount = m_items.size();
    if (!updateRowsInPlace(m_items, items, &LibraryPresentation::itemKey)) {
        beginResetModel();
        m_items = items;
        endResetModel();
    }
    if (oldCount != m_items.size()) {
        emit countChanged();
    }
}

QString RecentShelfModel::imageUrl(const QString &relativePath) const
{
    return LibraryPresentation::imageUrl(m_imagesDir, relativePath);
}
