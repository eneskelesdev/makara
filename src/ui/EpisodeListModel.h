// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "library/LibraryQueries.h"
#include "ui/InPlaceListModel.h"

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QString>

class Database;
class FolderService;

// Episode list of one season on the series detail page (S-05, US-008; SeriesDetailModel.episodes): the season's
// episode files on disk only (episodes without a file are not listed). `available` follows
// FolderService::statusChanged with dataChanged on the affected rows. `isNext` marks the file set with setNextFileId()
// (SeriesDetailModel; the rule is LibraryQueries::nextEpisode until T-028). Main thread only.
class EpisodeListModel : public InPlaceListModel
{
    Q_OBJECT

    Q_PROPERTY(qint64 seriesId READ seriesId NOTIFY loadedChanged FINAL)
    Q_PROPERTY(int season READ season NOTIFY loadedChanged FINAL)
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged FINAL)

public:
    enum Role {
        FileIdRole = Qt::UserRole + 1,
        SeasonRole,
        EpisodeRole,
        TitleRole,      // "" = none (QML shows "Episode N")
        RuntimeMinRole, // 0 = unknown
        StillUrlRole,   // file:// URL; "" = placeholder
        OverviewRole,
        WatchedRole,
        ProgressRole, // 0-1
        AvailableRole,
        IsNextRole,
        SavedPositionRole, // seconds to resume from; 0 = none
    };
    Q_ENUM(Role)

    EpisodeListModel(Database &database, FolderService &folders, QString imagesDir, QObject *parent = nullptr);

    [[nodiscard]] int rowCount(const QModelIndex &parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    [[nodiscard]] qint64 seriesId() const { return m_seriesId; }
    [[nodiscard]] int season() const { return m_season; }

    // Shows the season's episode files. Loading the shown season again updates the rows in place (InPlaceListModel);
    // another season, or mostly different files, reset the model. false after a database error (rows kept).
    bool load(qint64 seriesId, int season);
    // Queries the shown season again.
    Q_INVOKABLE bool reload();
    // The file marked `isNext`; 0 = none.
    void setNextFileId(qint64 fileId);
    [[nodiscard]] qint64 nextFileId() const { return m_nextFileId; }

    [[nodiscard]] const QList<EpisodeRow> &rows() const { return m_rows; }

signals:
    void countChanged();
    void loadedChanged();

private:
    void onFolderStatusChanged(qint64 folderId);
    void emitRowChanged(qint64 fileId, const QList<int> &roles);

    Database &m_database;
    FolderService &m_folders;
    QString m_imagesDir;
    qint64 m_seriesId = 0;
    int m_season = 0;
    qint64 m_nextFileId = 0;
    QList<EpisodeRow> m_rows;
};
