// SPDX-License-Identifier: GPL-3.0-or-later
#include "RecentShelfModel.h"

#include <QDir>
#include <QUrl>

#include <utility>

using namespace Qt::StringLiterals;

namespace {

// Same poster (identity) in the same place: the row may only need a dataChanged.
bool sameItem(const ShelfItem &a, const ShelfItem &b)
{
    if (a.kind != b.kind || a.pending != b.pending) {
        return false;
    }
    if (!a.pending) {
        return a.itemId == b.itemId;
    }
    return a.kind == ShelfItem::Kind::Series ? a.groupKey == b.groupKey : (a.title == b.title && a.year == b.year);
}

} // namespace

RecentShelfModel::RecentShelfModel(QString imagesDir, QObject *parent)
    : QAbstractListModel(parent)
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
        return kindName(item.kind);
    case Qt::DisplayRole:
    case TitleRole:
        return item.title;
    case YearRole:
        return item.year.value_or(0);
    case PosterUrlRole:
        return imageUrl(item.posterFile);
    case PendingRole:
        return item.pending;
    default:
        return {};
    }
}

QHash<int, QByteArray> RecentShelfModel::roleNames() const
{
    return {
        {ItemIdRole, "itemId"}, {KindRole, "kind"},           {TitleRole, "title"},
        {YearRole, "year"},     {PosterUrlRole, "posterUrl"}, {PendingRole, "pending"},
    };
}

void RecentShelfModel::setItems(const QList<ShelfItem> &items)
{
    bool sameRows = items.size() == m_items.size();
    for (qsizetype i = 0; sameRows && i < items.size(); ++i) {
        sameRows = sameItem(items.at(i), m_items.at(i));
    }
    if (sameRows) {
        for (qsizetype i = 0; i < items.size(); ++i) {
            if (items.at(i) != m_items.at(i)) {
                m_items[i] = items.at(i);
                const QModelIndex changed = index(static_cast<int>(i));
                emit dataChanged(changed, changed);
            }
        }
        return;
    }
    const qsizetype oldCount = m_items.size();
    beginResetModel();
    m_items = items;
    endResetModel();
    if (oldCount != m_items.size()) {
        emit countChanged();
    }
}

QString RecentShelfModel::imageUrl(const QString &relativePath) const
{
    if (relativePath.isEmpty()) {
        return {};
    }
    return QUrl::fromLocalFile(QDir(m_imagesDir).filePath(relativePath)).toString();
}

QString RecentShelfModel::kindName(ShelfItem::Kind kind)
{
    return kind == ShelfItem::Kind::Series ? u"series"_s : u"movie"_s;
}
