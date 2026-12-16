// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "library/LibraryQueries.h"
#include "ui/EpisodeListModel.h" // complete type for the `episodes` property

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>

class Database;
class FolderService;

// Data of the series detail page (S-05, US-008; T-021 SeriesDetailPage): metadata, images, the seasons on disk and
// the selected season's episodes (`episodes`, EpisodeListModel).
//
//   seasons: [{season, episodeCount, watchedCount, specials}] ascending, season 0 last as "Specials" (`specials`
//            true; the selector shows qsTrId("specials")). Seasons without a file on disk are not listed.
//   next*:   the episode the page's "Play" button opens (LibraryQueries::nextEpisode; hasNext false without episodes).
//            nextPosition: where it resumes, in seconds (0 = from the beginning). The episode list marks it (`isNext`)
//            unless it is watched already (everything watched: "Play" starts over from the first episode).
//   selectedSeason: after load() the next episode's season, so the first one other than 0 when everything is watched
//            (0 when there are only specials; -1 without episodes).
//   episodeCount / watchedCount: episode files on disk / watched ones (US-017 "N/M episodes watched").
//   available: one of its folders is Online (follows FolderService::statusChanged).
// Main thread only.
class SeriesDetailModel : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool valid READ valid NOTIFY detailChanged FINAL)
    Q_PROPERTY(qint64 seriesId READ seriesId NOTIFY detailChanged FINAL)
    Q_PROPERTY(QString title READ title NOTIFY detailChanged FINAL)
    Q_PROPERTY(QString originalTitle READ originalTitle NOTIFY detailChanged FINAL)
    Q_PROPERTY(int firstAirYear READ firstAirYear NOTIFY detailChanged FINAL) // 0 = unknown
    Q_PROPERTY(int lastAirYear READ lastAirYear NOTIFY detailChanged FINAL)   // 0 = unknown
    Q_PROPERTY(QStringList genres READ genres NOTIFY detailChanged FINAL)
    Q_PROPERTY(QString overview READ overview NOTIFY detailChanged FINAL)
    Q_PROPERTY(QString posterUrl READ posterUrl NOTIFY detailChanged FINAL)
    Q_PROPERTY(QString backdropUrl READ backdropUrl NOTIFY detailChanged FINAL)
    Q_PROPERTY(QVariantList seasons READ seasons NOTIFY detailChanged FINAL)
    Q_PROPERTY(int episodeCount READ episodeCount NOTIFY detailChanged FINAL)
    Q_PROPERTY(int watchedCount READ watchedCount NOTIFY detailChanged FINAL)
    Q_PROPERTY(bool hasNext READ hasNext NOTIFY nextChanged FINAL)
    Q_PROPERTY(int nextSeason READ nextSeason NOTIFY nextChanged FINAL)
    Q_PROPERTY(int nextEpisode READ nextEpisode NOTIFY nextChanged FINAL)
    Q_PROPERTY(double nextPosition READ nextPosition NOTIFY nextChanged FINAL)
    Q_PROPERTY(double nextDuration READ nextDuration NOTIFY nextChanged FINAL) // 0 = unknown
    // Disk of the first folder holding its files ("ARSIV is not connected").
    Q_PROPERTY(QString diskName READ diskName NOTIFY availabilityChanged FINAL)
    // The same folder's state: "online" | "offline" | "missingOnDisk" | "duplicateUuid"; "" without files.
    Q_PROPERTY(QString folderStatus READ folderStatus NOTIFY availabilityChanged FINAL)
    Q_PROPERTY(bool available READ available NOTIFY availabilityChanged FINAL)
    Q_PROPERTY(int selectedSeason READ selectedSeason WRITE setSelectedSeason NOTIFY selectedSeasonChanged FINAL)
    Q_PROPERTY(EpisodeListModel *episodes READ episodes CONSTANT FINAL)

public:
    SeriesDetailModel(Database &database, FolderService &folders, const QString &imagesDir, QObject *parent = nullptr);

    // Shows the series (invalid if there is no such series) and selects the next episode's season. false after a
    // database error.
    Q_INVOKABLE bool load(qint64 seriesId);
    // The shown series again; the selected season is kept while it is still on disk.
    Q_INVOKABLE bool reload();

    [[nodiscard]] bool valid() const { return m_detail.has_value(); }
    [[nodiscard]] qint64 seriesId() const { return m_seriesId; }
    [[nodiscard]] QString title() const;
    [[nodiscard]] QString originalTitle() const;
    [[nodiscard]] int firstAirYear() const;
    [[nodiscard]] int lastAirYear() const;
    [[nodiscard]] QStringList genres() const;
    [[nodiscard]] QString overview() const;
    [[nodiscard]] QString posterUrl() const;
    [[nodiscard]] QString backdropUrl() const;
    [[nodiscard]] QVariantList seasons() const;
    [[nodiscard]] int episodeCount() const;
    [[nodiscard]] int watchedCount() const;
    [[nodiscard]] bool hasNext() const { return m_next.has_value(); }
    [[nodiscard]] int nextSeason() const { return m_next ? m_next->season : 0; }
    [[nodiscard]] int nextEpisode() const { return m_next ? m_next->episode : 0; }
    [[nodiscard]] double nextPosition() const { return m_next ? m_next->resumePosition() : 0.0; }
    [[nodiscard]] double nextDuration() const { return m_next ? m_next->durationS.value_or(0.0) : 0.0; }
    [[nodiscard]] QString diskName() const;
    [[nodiscard]] QString folderStatus() const;
    [[nodiscard]] bool available() const;
    [[nodiscard]] int selectedSeason() const { return m_selectedSeason; }
    void setSelectedSeason(int season);
    [[nodiscard]] EpisodeListModel *episodes() const { return m_episodes; }

    [[nodiscard]] const std::optional<SeriesDetail> &detail() const { return m_detail; }
    [[nodiscard]] const std::optional<EpisodeRow> &next() const { return m_next; }

signals:
    void detailChanged();
    void availabilityChanged();
    void selectedSeasonChanged();
    void nextChanged();

private:
    bool apply(qint64 seriesId, bool keepSeason);
    [[nodiscard]] bool hasSeason(int season) const;

    Database &m_database;
    FolderService &m_folders;
    QString m_imagesDir;
    qint64 m_seriesId = 0;
    std::optional<SeriesDetail> m_detail;
    std::optional<EpisodeRow> m_next;
    int m_selectedSeason = -1;
    EpisodeListModel *m_episodes;
};
