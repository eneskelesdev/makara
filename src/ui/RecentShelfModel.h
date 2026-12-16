// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "library/LibraryQueries.h"
#include "ui/InPlaceListModel.h"

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QString>

// Home's "Recently added" shelf (S-02, US-005): ShelfItems from LibraryQueries::recentlyAdded(), filled by
// HomeViewModel (`Library.recentModel` in QML). Image columns are turned into file:// URLs below `imagesDir`; an empty
// URL means "no image" (the poster shows its placeholder).
// setItems() updates the rows in place (InPlaceListModel: dataChanged for a poster that arrived, inserted / removed /
// moved rows for a new item in front), so the shelf keeps its scroll position and focus; only a change of more than
// half the rows (or the first fill) resets the model.
class RecentShelfModel : public InPlaceListModel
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
        WatchedRole,
        ProgressRole,     // 0-1, 0 when watched
        MatchPendingRole, // not matched yet (placeholder poster, "Awaiting match")
        AvailableRole,    // false: its disk is not connected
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

signals:
    void countChanged();

private:
    QString m_imagesDir;
    QList<ShelfItem> m_items;
};
