// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "ui/MovieDetailModel.h"  // complete types for the model properties
#include "ui/SeriesDetailModel.h" //

#include <QObject>
#include <QString>
#include <QTimer>

class Database;
class FolderService;
class MatchService;
class Router;
class ScanService;
class WatchStateService;

// View-model of the detail pages (S-04 US-007, S-05 US-008). QML singleton `Details`
// (qml/registration/UiRegistration.h). The page loads its item (movie.load(id) / series.load(id)); the stack never
// holds two detail pages of the same kind, so one model of each is enough. Both follow the library like Home and the
// grids (one reload per event loop turn).
//
// The play functions open the player (Router::play); resume = from the saved position, otherwise from 0. false if
// there is nothing to play. Main thread only.
class DetailsViewModel : public QObject
{
    Q_OBJECT

    Q_PROPERTY(MovieDetailModel *movie READ movie CONSTANT FINAL)
    Q_PROPERTY(SeriesDetailModel *series READ series CONSTANT FINAL)

public:
    DetailsViewModel(Database &database, FolderService &folders, ScanService &scans, MatchService &matches,
                     WatchStateService &watchState, Router &router, const QString &imagesDir,
                     QObject *parent = nullptr);
    ~DetailsViewModel() override;

    DetailsViewModel(const DetailsViewModel &) = delete;
    DetailsViewModel &operator=(const DetailsViewModel &) = delete;
    DetailsViewModel(DetailsViewModel &&) = delete;
    DetailsViewModel &operator=(DetailsViewModel &&) = delete;

    [[nodiscard]] MovieDetailModel *movie() const { return m_movie; }
    [[nodiscard]] SeriesDetailModel *series() const { return m_series; }

    Q_INVOKABLE bool playMovie(bool resume);
    // The series' next episode (SeriesDetailModel.nextSeason / nextEpisode), resumed if it has a saved position.
    Q_INVOKABLE bool playNextEpisode();
    // An episode file of the shown season.
    Q_INVOKABLE bool playEpisode(qint64 fileId, bool resume);

    // Watched marks of the shown movie, an episode file, a season of the shown series (US-017). false if it failed.
    Q_INVOKABLE bool markMovieWatched(bool watched);
    Q_INVOKABLE bool markEpisodeWatched(qint64 fileId, bool watched);
    Q_INVOKABLE bool markSeasonWatched(int season);

    // Reloads both shown items now.
    void refresh();

private:
    bool play(const PlayableFile &file, double savedPosition, bool resume);

    FolderService &m_folders;
    WatchStateService &m_watchState;
    Router &m_router;
    LibraryQueries m_queries;
    MovieDetailModel *m_movie;
    SeriesDetailModel *m_series;
    QTimer m_refreshTimer;
};
