// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "library/LibraryQueries.h"

#include <QAbstractListModel>
#include <QByteArray>
#include <QHash>
#include <QList>
#include <QString>

// Home's "Recently added" shelf (S-02, US-005): ShelfItems from LibraryQueries::recentlyAdded(), filled by
// HomeViewModel (`Library.recentModel` in QML). Image columns are turned into file:// URLs below `imagesDir`; an empty
// URL means "no image" (the poster shows its placeholder).
// setItems() with the same items in the same order only emits dataChanged for the rows that changed (a poster that
// arrived keeps the shelf's scroll position and focus); any other change resets the model.
class RecentShelfModel : public QAbstractListModel
{
    Q_OBJECT

    Q_PROPERTY(int count READ rowCount NOTIFY countChanged FINAL)

public:
    enum Role {
        ItemIdRole = Qt::UserRole + 1, // movies.id / series.id; 0 while pending
        KindRole,                      // "movie" | "series"
        TitleRole,
        YearRole, // 0 = unknown
        PosterUrlRole,
        PendingRole,
    };
    Q_ENUM(Role)

    explicit RecentShelfModel(QString imagesDir, QObject *parent = nullptr);

    [[nodiscard]] int rowCount(const QModelIndex &parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    void setItems(const QList<ShelfItem> &items);
    [[nodiscard]] const QList<ShelfItem> &items() const { return m_items; }

    // file:// URL of an image column value below imagesDir; empty for an empty value.
    [[nodiscard]] QString imageUrl(const QString &relativePath) const;
    [[nodiscard]] static QString kindName(ShelfItem::Kind kind);

signals:
    void countChanged();

private:
    QString m_imagesDir;
    QList<ShelfItem> m_items;
};
