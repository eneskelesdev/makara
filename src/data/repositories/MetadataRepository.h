// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "Error.h"

#include <QList>
#include <QString>

#include <expected>
#include <optional>

class Clock;
class Database;

struct MovieRecord
{
    qint64 id = 0; // ignored by upsertMovie (rows are keyed by tmdbId)
    qint64 tmdbId = 0;
    QString title;
    QString originalTitle;
    std::optional<int> year;
    QString overview;
    std::optional<int> runtimeMin;
    std::optional<double> rating;
    QString posterFile; // relative to images/
    QString backdropFile;
    QString metaLanguage; // e.g. "tr-TR"
    qint64 updatedAt = 0; // set by upsertMovie
    QList<int> genreIds;  // TMDB genre ids; they must exist in genres (upsertGenres first)
};

struct SeriesRecord
{
    qint64 id = 0;
    qint64 tmdbId = 0;
    QString title;
    QString originalTitle;
    std::optional<int> firstAirYear;
    std::optional<int> lastAirYear;
    QString overview;
    QString posterFile;
    QString backdropFile;
    QString metaLanguage;
    qint64 updatedAt = 0;
    QList<int> genreIds;
};

struct EpisodeRecord
{
    qint64 id = 0; // ignored by upsertEpisode (rows are keyed by seriesId + season + episode)
    qint64 seriesId = 0;
    int season = 0;
    int episode = 0;
    QString title;
    QString overview;
    std::optional<int> runtimeMin;
    QString stillFile;
};

struct GenreRecord
{
    int tmdbId = 0;
    QString name; // in the interface language
};

// movies, series, episodes, genres and their links. Main thread only.
class MetadataRepository
{
public:
    MetadataRepository(Database &database, const Clock &clock);

    // Insert or update by tmdb_id (updated_at = now) and replace the genre links; one transaction. Returns the row id.
    [[nodiscard]] std::expected<qint64, Error> upsertMovie(const MovieRecord &movie);
    [[nodiscard]] std::expected<qint64, Error> upsertSeries(const SeriesRecord &series);
    // Insert or update by (series_id, season, episode). Returns the row id.
    [[nodiscard]] std::expected<qint64, Error> upsertEpisode(const EpisodeRecord &episode);
    // Insert or rename genres (one transaction).
    [[nodiscard]] std::expected<void, Error> upsertGenres(const QList<GenreRecord> &genres);

    [[nodiscard]] std::expected<std::optional<MovieRecord>, Error> movie(qint64 id) const;
    [[nodiscard]] std::expected<std::optional<MovieRecord>, Error> movieByTmdbId(qint64 tmdbId) const;
    [[nodiscard]] std::expected<std::optional<SeriesRecord>, Error> series(qint64 id) const;
    [[nodiscard]] std::expected<std::optional<SeriesRecord>, Error> seriesByTmdbId(qint64 tmdbId) const;
    // TMDB ids of the records whose texts are not in `metaLanguage` ("tr-TR"), newest row first.
    [[nodiscard]] std::expected<QList<int>, Error> moviesNotIn(const QString &metaLanguage) const;
    [[nodiscard]] std::expected<QList<int>, Error> seriesNotIn(const QString &metaLanguage) const;
    [[nodiscard]] std::expected<QList<EpisodeRecord>, Error> episodes(qint64 seriesId) const; // by season, episode
    [[nodiscard]] std::expected<std::optional<EpisodeRecord>, Error> episode(qint64 id) const;
    [[nodiscard]] std::expected<QList<GenreRecord>, Error> genres() const; // by name

    // Deletes movies no media file points at, and series none of whose episodes a media file points at (their
    // episodes, genre links and "hidden from continue" rows cascade). Returns the number of movie + series rows
    // removed.
    [[nodiscard]] std::expected<int, Error> pruneOrphans();
    // TMDB id of the series the group's files were bound to by hand (T-030); nullopt if none was.
    [[nodiscard]] std::expected<std::optional<int>, Error> manualSeries(qint64 folderId,
                                                                        const QString &seriesGroupKey) const;

private:
    [[nodiscard]] std::expected<void, Error> replaceGenres(const QString &deleteSql, const QString &insertSql,
                                                           qint64 ownerId, const QList<int> &genreIds);
    [[nodiscard]] std::expected<QList<EpisodeRecord>, Error> episodesWhere(const QString &where, qint64 value) const;
    [[nodiscard]] std::expected<QList<int>, Error> notIn(const QString &sql, const QString &metaLanguage) const;
    [[nodiscard]] std::expected<QList<int>, Error> genreIdsOf(const QString &sql, qint64 ownerId) const;

    Database &m_database;
    const Clock &m_clock;
};
