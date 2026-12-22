// SPDX-License-Identifier: GPL-3.0-or-later
#include "ContinueShelfModel.h"

#include "ui/LibraryPresentation.h"

#include <algorithm>
#include <cmath>
#include <utility>

ContinueShelfModel::ContinueShelfModel(QString imagesDir, QObject *parent)
    : InPlaceListModel(parent)
    , m_imagesDir(std::move(imagesDir))
{}

int ContinueShelfModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_rows.size());
}

QVariant ContinueShelfModel::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid | CheckIndexOption::ParentIsInvalid)) {
        return {};
    }
    const auto &[item, available] = m_rows.at(index.row());
    switch (role) {
    case KeyRole:
        return keyOf(item);
    case SeriesRole:
        return item.kind == ShelfItem::Kind::Series;
    case Qt::DisplayRole:
    case TitleRole:
        return item.title;
    case ImageUrlRole:
        return LibraryPresentation::imageUrl(m_imagesDir,
                                             item.stillFile.isEmpty() ? item.backdropFile : item.stillFile);
    case SeasonRole:
        return item.season;
    case EpisodeRole:
        return item.episode;
    case UpNextRole:
        return item.upNext;
    case MinutesLeftRole:
        return static_cast<int>(std::ceil(std::max(0.0, item.durationS - item.positionS) / 60.0));
    case ProgressRole:
        return item.durationS > 0.0 ? std::clamp(item.positionS / item.durationS, 0.0, 1.0) : 0.0;
    case AvailableRole:
        return available;
    default:
        return {};
    }
}

QHash<int, QByteArray> ContinueShelfModel::roleNames() const
{
    return {
        {KeyRole, "key"},           {SeriesRole, "series"},
        {TitleRole, "title"},       {ImageUrlRole, "imageUrl"},
        {SeasonRole, "season"},     {EpisodeRole, "episode"},
        {UpNextRole, "upNext"},     {MinutesLeftRole, "minutesLeft"},
        {ProgressRole, "progress"}, {AvailableRole, "available"},
    };
}

void ContinueShelfModel::setRows(const QList<Row> &rows)
{
    const qsizetype oldCount = m_rows.size();
    if (!updateRowsInPlace(m_rows, rows, [](const Row &row) { return keyOf(row.item); })) {
        beginResetModel();
        m_rows = rows;
        endResetModel();
    }
    if (oldCount != m_rows.size()) {
        emit countChanged();
    }
}

const ContinueItem *ContinueShelfModel::find(const QString &key) const
{
    const auto row =
        std::ranges::find_if(m_rows, [&key](const Row &candidate) { return keyOf(candidate.item) == key; });
    return row != m_rows.cend() ? &row->item : nullptr;
}

QString ContinueShelfModel::keyOf(const ContinueItem &item)
{
    return (item.kind == ShelfItem::Kind::Series ? QStringLiteral("s:") : QStringLiteral("m:")) +
           QString::number(item.itemId);
}
