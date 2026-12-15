// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "Error.h"
#include "repositories/PlaybackStateRepository.h"

#include <QObject>

#include <expected>

class Clock;
class Database;

// The watched marks the user sets by hand (US-017): "Mark as watched / unwatched" of a movie or an episode, "Mark
// season as watched". Marking removes a saved position; what was watched already keeps its date. The automatic mark at
// 90 % is PlaybackSession's. Also what the user removes from "Continue watching". Main thread only.
class WatchStateService : public QObject
{
    Q_OBJECT

public:
    WatchStateService(Database &database, const Clock &clock, QObject *parent = nullptr);
    ~WatchStateService() override;

    WatchStateService(const WatchStateService &) = delete;
    WatchStateService &operator=(const WatchStateService &) = delete;

    // false: the change could not be stored (logged).
    bool markFile(qint64 fileId, bool watched);
    // Every matched file of the movie: one watched file makes the movie watched.
    bool markMovie(qint64 movieId, bool watched);
    // The season's episode files on disk.
    bool markSeason(qint64 seriesId, int season);

    // "Remove from row" of "Continue watching" (US-018): a movie loses its saved position, a series stays away until
    // something of it is watched later.
    bool removeMovieFromContinue(qint64 movieId);
    bool removeSeriesFromContinue(qint64 seriesId);

signals:
    // Something was stored: pages, shelves and grids read them again.
    void changed();

private:
    bool finish(const std::expected<void, Error> &result);

    PlaybackStateRepository m_states;
};
