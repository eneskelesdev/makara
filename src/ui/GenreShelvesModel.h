// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "library/LibraryQueries.h"
#include "ui/InPlaceListModel.h"
#include "ui/RecentShelfModel.h"

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QString>

// Home's genre shelves (US-028): one row per shelf of LibraryQueries::genreShelves(), filled by HomeViewModel
// (`Library.genreShelves` in QML). Every row has the posters as a RecentShelfModel of its own, kept over refreshes as
// long as the genre has a shelf, so a shelf keeps its scroll position and focus.
class GenreShelvesModel : public InPlaceListModel
{
    Q_OBJECT

    Q_PROPERTY(int count READ rowCount NOTIFY countChanged FINAL)

public:
    enum Role {
        GenreIdRole = Qt::UserRole + 1,
        NameRole,
        ShelfModelRole, // RecentShelfModel *
    };
    Q_ENUM(Role)

    explicit GenreShelvesModel(QString imagesDir, QObject *parent = nullptr);

    [[nodiscard]] int rowCount(const QModelIndex &parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    void setShelves(const QList<GenreShelf> &shelves);
    // The posters of a genre's shelf; nullptr if it has none.
    [[nodiscard]] const RecentShelfModel *shelf(int genreId) const { return m_models.value(genreId); }

signals:
    void countChanged();

private:
    struct Row
    {
        int genreId = 0;
        QString name;
        friend bool operator==(const Row &, const Row &) = default;
    };

    QString m_imagesDir;
    QList<Row> m_rows;
    QHash<int, RecentShelfModel *> m_models; // by genre id; children of this
};
