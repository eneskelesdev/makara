// SPDX-License-Identifier: GPL-3.0-or-later
#include "GenreShelvesModel.h"

#include <utility>

GenreShelvesModel::GenreShelvesModel(QString imagesDir, QObject *parent)
    : InPlaceListModel(parent)
    , m_imagesDir(std::move(imagesDir))
{}

int GenreShelvesModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_rows.size());
}

QVariant GenreShelvesModel::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid | CheckIndexOption::ParentIsInvalid)) {
        return {};
    }
    const Row &row = m_rows.at(index.row());
    switch (role) {
    case GenreIdRole:
        return row.genreId;
    case Qt::DisplayRole:
    case NameRole:
        return row.name;
    case ShelfModelRole:
        return QVariant::fromValue(m_models.value(row.genreId));
    default:
        return {};
    }
}

QHash<int, QByteArray> GenreShelvesModel::roleNames() const
{
    return {{GenreIdRole, "genreId"}, {NameRole, "name"}, {ShelfModelRole, "shelfModel"}};
}

void GenreShelvesModel::setShelves(const QList<GenreShelf> &shelves)
{
    QList<Row> rows;
    QHash<int, RecentShelfModel *> gone = m_models;
    for (const GenreShelf &shelf : shelves) {
        rows.append({.genreId = shelf.genreId, .name = shelf.name});
        gone.remove(shelf.genreId);
        RecentShelfModel *&model = m_models[shelf.genreId];
        if (!model) {
            model = new RecentShelfModel(m_imagesDir, this);
        }
        model->setItems(shelf.items);
    }
    const qsizetype oldCount = m_rows.size();
    if (!updateRowsInPlace(m_rows, rows, [](const Row &row) { return QString::number(row.genreId); })) {
        beginResetModel();
        m_rows = rows;
        endResetModel();
    }
    // After the rows: no delegate shows these any more.
    for (auto it = gone.cbegin(); it != gone.cend(); ++it) {
        m_models.remove(it.key());
        it.value()->deleteLater();
    }
    if (oldCount != m_rows.size()) {
        emit countChanged();
    }
}
