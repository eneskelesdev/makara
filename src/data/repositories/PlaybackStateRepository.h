// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "Error.h"

#include <QString>
#include <QVariant>

#include <expected>
#include <optional>

class Clock;
class Database;

// Per-file playback memory (playback_state). A file without a row has the defaults below.
struct PlaybackState
{
    qint64 fileId = 0;
    std::optional<double> positionS; // nullopt = no saved position
    std::optional<double> durationS;
    bool watched = false;
    std::optional<qint64> watchedAt;
    std::optional<qint64> lastPlayedAt;
    QString audioTrack;    // "aid:<n>" or null
    QString subtitleTrack; // "sid:<n>" | "ext:<external_subtitles.id>" | "off" or null
    int subDelayMs = 0;
    bool hiddenFromContinue = false;
};

// playback_state and series_continue_hidden. Every setter creates the row if needed and changes only its own columns.
// Writes go straight to SQLite (WAL, synchronous=NORMAL): a committed value survives a crash of the process (NFR-09).
// Main thread only.
class PlaybackStateRepository
{
public:
    PlaybackStateRepository(Database &database, const Clock &clock);

    // nullopt if the file has no row yet.
    [[nodiscard]] std::expected<std::optional<PlaybackState>, Error> get(qint64 fileId) const;

    // position_s, duration_s; last_played_at = now.
    [[nodiscard]] std::expected<void, Error> savePosition(qint64 fileId, double positionS,
                                                          std::optional<double> durationS);
    // Played to the end: watched, watched_at = last_played_at = now, no saved position.
    [[nodiscard]] std::expected<void, Error> finish(qint64 fileId, double durationS);
    // position_s = NULL (finished, or "start over").
    [[nodiscard]] std::expected<void, Error> clearPosition(qint64 fileId);
    // watched_at = now when marking watched, NULL when unmarking.
    [[nodiscard]] std::expected<void, Error> setWatched(qint64 fileId, bool watched);
    // Marks set by hand. Watched: no saved position, watched_at = now unless it was watched already. Unwatched: only
    // the mark goes.
    [[nodiscard]] std::expected<void, Error> markFile(qint64 fileId, bool watched);
    [[nodiscard]] std::expected<void, Error> markMovie(qint64 movieId, bool watched);        // its matched files
    [[nodiscard]] std::expected<void, Error> markSeasonWatched(qint64 seriesId, int season); // its files on disk
    [[nodiscard]] std::expected<void, Error> setTracks(qint64 fileId, const QString &audioTrack,
                                                       const QString &subtitleTrack);
    [[nodiscard]] std::expected<void, Error> setSubDelay(qint64 fileId, int subDelayMs);
    [[nodiscard]] std::expected<void, Error> setHiddenFromContinue(qint64 fileId, bool hidden);

    // position_s = NULL for every file of the movie ("Remove from row").
    [[nodiscard]] std::expected<void, Error> clearMoviePosition(qint64 movieId);

    // series_continue_hidden: hide (hidden_at = now) or show a whole series in "Continue watching".
    [[nodiscard]] std::expected<void, Error> setSeriesHiddenFromContinue(qint64 seriesId, bool hidden);
    [[nodiscard]] std::expected<bool, Error> isSeriesHiddenFromContinue(qint64 seriesId) const;

private:
    // `files`: a SELECT of media_files ids with `values` bound to it.
    [[nodiscard]] std::expected<void, Error> mark(const QString &files, const QVariantList &values, bool watched);
    [[nodiscard]] std::expected<void, Error> write(const QString &sql, qint64 fileId, const QVariantList &values);

    Database &m_database;
    const Clock &m_clock;
};
