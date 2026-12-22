// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "library/LibraryQueries.h"
#include "ui/InPlaceListModel.h"

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QString>

// Home's "Continue watching" shelf (S-02, US-018): one card per movie / series, filled by HomeViewModel
// (`Library.continueModel` in QML). Rows are updated in place, like RecentShelfModel.
class ContinueShelfModel : public InPlaceListModel
{
    Q_OBJECT

    Q_PROPERTY(int count READ rowCount NOTIFY countChanged FINAL)

public:
    struct Row
    {
        ContinueItem item;
        bool available = true; // the file's folder is online

        friend bool operator==(const Row &, const Row &) = default;
    };

    enum Role {
        KeyRole = Qt::UserRole + 1, // identity of the card: Library.removeFromContinue(key), ...
        SeriesRole,                 // bool; a special has season 0 like a movie
        TitleRole,
        ImageUrlRole, // still / backdrop; empty = none
        SeasonRole,   // 0 = a movie (or a special)
        EpisodeRole,
        UpNextRole, // the episode after a watched one, not started
        MinutesLeftRole,
        ProgressRole, // 0-1
        AvailableRole,
    };
    Q_ENUM(Role)

    explicit ContinueShelfModel(QString imagesDir, QObject *parent = nullptr);

    [[nodiscard]] int rowCount(const QModelIndex &parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    void setRows(const QList<Row> &rows);
    [[nodiscard]] const QList<Row> &rows() const { return m_rows; }
    // nullptr if the card is gone.
    [[nodiscard]] const ContinueItem *find(const QString &key) const;

    [[nodiscard]] static QString keyOf(const ContinueItem &item);

signals:
    void countChanged();

private:
    QString m_imagesDir;
    QList<Row> m_rows;
};
