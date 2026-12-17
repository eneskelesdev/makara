// SPDX-License-Identifier: GPL-3.0-or-later
#include "MetadataRepository.h"

#include "Clock.h"
#include "Database.h"
#include "SqlValues.h"

#include <QSqlQuery>
#include <QVariant>

using namespace Qt::StringLiterals;

namespace {

const QString kMovieColumns = u"SELECT id, tmdb_id, title, original_title, year, overview, runtime_min, rating, "
                              u"poster_file, backdrop_file, meta_language, updated_at FROM movies "_s;
const QString kSeriesColumns = u"SELECT id, tmdb_id, title, original_title, first_air_year, last_air_year, overview, "
                               u"poster_file, backdrop_file, meta_language, updated_at FROM series "_s;

MovieRecord readMovie(const QSqlQuery &query)
{
    return MovieRecord{
        .id = query.value(0).toLongLong(),
        .tmdbId = query.value(1).toLongLong(),
        .title = SqlValues::text(query.value(2)),
        .originalTitle = SqlValues::text(query.value(3)),
        .year = SqlValues::optionalInt(query.value(4)),
        .overview = SqlValues::text(query.value(5)),
        .runtimeMin = SqlValues::optionalInt(query.value(6)),
        .rating = SqlValues::optionalDouble(query.value(7)),
        .posterFile = SqlValues::text(query.value(8)),
        .backdropFile = SqlValues::text(query.value(9)),
        .metaLanguage = query.value(10).toString(),
        .updatedAt = query.value(11).toLongLong(),
        .genreIds = {},
    };
}

SeriesRecord readSeries(const QSqlQuery &query)
{
    return SeriesRecord{
        .id = query.value(0).toLongLong(),
        .tmdbId = query.value(1).toLongLong(),
        .title = SqlValues::text(query.value(2)),
        .originalTitle = SqlValues::text(query.value(3)),
        .firstAirYear = SqlValues::optionalInt(query.value(4)),
        .lastAirYear = SqlValues::optionalInt(query.value(5)),
        .overview = SqlValues::text(query.value(6)),
        .posterFile = SqlValues::text(query.value(7)),
        .backdropFile = SqlValues::text(query.value(8)),
        .metaLanguage = query.value(9).toString(),
        .updatedAt = query.value(10).toLongLong(),
        .genreIds = {},
    };
}

// Runs a prepared statement that ends in RETURNING id.
std::expected<qint64, Error> returnedId(QSqlQuery &query)
{
    if (auto done = Database::exec(query); !done) {
        return std::unexpected(done.error());
    }
    if (!query.next()) {
        return std::unexpected(Error{.code = ErrorCode::DatabaseQueryFailed, .detail = u"upsert returned no id"_s});
    }
    const qint64 id = query.value(0).toLongLong();
    query.finish();
    return id;
}

Error invalid(const QString &detail)
{
    return Error{.code = ErrorCode::InvalidArgument, .detail = detail};
}

} // namespace

MetadataRepository::MetadataRepository(Database &database, const Clock &clock)
    : m_database(database)
    , m_clock(clock)
{}

std::expected<qint64, Error> MetadataRepository::upsertMovie(const MovieRecord &movie)
{
    if (movie.tmdbId <= 0 || movie.metaLanguage.isEmpty()) {
        return std::unexpected(invalid(u"movie needs a tmdb id and a metadata language"_s));
    }
    qint64 id = 0;
    auto written = m_database.transaction([&]() -> std::expected<void, Error> {
        auto query = m_database.prepare(
            u"INSERT INTO movies (tmdb_id, title, original_title, year, overview, runtime_min, rating, poster_file, "
            u"backdrop_file, meta_language, updated_at) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?) "
            u"ON CONFLICT (tmdb_id) DO UPDATE SET title = excluded.title, original_title = excluded.original_title, "
            u"year = excluded.year, overview = excluded.overview, runtime_min = excluded.runtime_min, "
            u"rating = excluded.rating, poster_file = excluded.poster_file, backdrop_file = excluded.backdrop_file, "
            u"meta_language = excluded.meta_language, updated_at = excluded.updated_at RETURNING id"_s);
        if (!query) {
            return std::unexpected(query.error());
        }
        query->addBindValue(movie.tmdbId);
        query->addBindValue(SqlValues::bindText(movie.title));
        query->addBindValue(SqlValues::bindText(movie.originalTitle));
        query->addBindValue(SqlValues::bindOptional(movie.year));
        query->addBindValue(SqlValues::bindText(movie.overview));
        query->addBindValue(SqlValues::bindOptional(movie.runtimeMin));
        query->addBindValue(SqlValues::bindOptional(movie.rating));
        query->addBindValue(SqlValues::bindText(movie.posterFile));
        query->addBindValue(SqlValues::bindText(movie.backdropFile));
        query->addBindValue(movie.metaLanguage);
        query->addBindValue(m_clock.nowSecs());
        auto returned = returnedId(*query);
        if (!returned) {
            return std::unexpected(returned.error());
        }
        id = *returned;
        return replaceGenres(u"DELETE FROM movie_genres WHERE movie_id = ?"_s,
                             u"INSERT OR IGNORE INTO movie_genres (movie_id, genre_id) VALUES (?, ?)"_s, id,
                             movie.genreIds);
    });
    if (!written) {
        return std::unexpected(written.error());
    }
    return id;
}

std::expected<qint64, Error> MetadataRepository::upsertSeries(const SeriesRecord &series)
{
    if (series.tmdbId <= 0 || series.metaLanguage.isEmpty()) {
        return std::unexpected(invalid(u"series needs a tmdb id and a metadata language"_s));
    }
    qint64 id = 0;
    auto written = m_database.transaction([&]() -> std::expected<void, Error> {
        auto query = m_database.prepare(
            u"INSERT INTO series (tmdb_id, title, original_title, first_air_year, last_air_year, overview, "
            u"poster_file, backdrop_file, meta_language, updated_at) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?) "
            u"ON CONFLICT (tmdb_id) DO UPDATE SET title = excluded.title, original_title = excluded.original_title, "
            u"first_air_year = excluded.first_air_year, last_air_year = excluded.last_air_year, "
            u"overview = excluded.overview, poster_file = excluded.poster_file, "
            u"backdrop_file = excluded.backdrop_file, meta_language = excluded.meta_language, "
            u"updated_at = excluded.updated_at RETURNING id"_s);
        if (!query) {
            return std::unexpected(query.error());
        }
        query->addBindValue(series.tmdbId);
        query->addBindValue(SqlValues::bindText(series.title));
        query->addBindValue(SqlValues::bindText(series.originalTitle));
        query->addBindValue(SqlValues::bindOptional(series.firstAirYear));
        query->addBindValue(SqlValues::bindOptional(series.lastAirYear));
        query->addBindValue(SqlValues::bindText(series.overview));
        query->addBindValue(SqlValues::bindText(series.posterFile));
        query->addBindValue(SqlValues::bindText(series.backdropFile));
        query->addBindValue(series.metaLanguage);
        query->addBindValue(m_clock.nowSecs());
        auto returned = returnedId(*query);
        if (!returned) {
            return std::unexpected(returned.error());
        }
        id = *returned;
        return replaceGenres(u"DELETE FROM series_genres WHERE series_id = ?"_s,
                             u"INSERT OR IGNORE INTO series_genres (series_id, genre_id) VALUES (?, ?)"_s, id,
                             series.genreIds);
    });
    if (!written) {
        return std::unexpected(written.error());
    }
    return id;
}

std::expected<qint64, Error> MetadataRepository::upsertEpisode(const EpisodeRecord &episode)
{
    if (episode.seriesId <= 0) {
        return std::unexpected(invalid(u"episode needs a series id"_s));
    }
    auto query = m_database.prepare(
        u"INSERT INTO episodes (series_id, season, episode, title, overview, runtime_min, still_file) "
        u"VALUES (?, ?, ?, ?, ?, ?, ?) ON CONFLICT (series_id, season, episode) DO UPDATE SET "
        u"title = excluded.title, overview = excluded.overview, runtime_min = excluded.runtime_min, "
        u"still_file = excluded.still_file RETURNING id"_s);
    if (!query) {
        return std::unexpected(query.error());
    }
    query->addBindValue(episode.seriesId);
    query->addBindValue(episode.season);
    query->addBindValue(episode.episode);
    query->addBindValue(SqlValues::bindText(episode.title));
    query->addBindValue(SqlValues::bindText(episode.overview));
    query->addBindValue(SqlValues::bindOptional(episode.runtimeMin));
    query->addBindValue(SqlValues::bindText(episode.stillFile));
    return returnedId(*query);
}

std::expected<void, Error> MetadataRepository::upsertGenres(const QList<GenreRecord> &genres)
{
    return m_database.transaction([&]() -> std::expected<void, Error> {
        auto query = m_database.prepare(u"INSERT INTO genres (tmdb_id, name) VALUES (?, ?) "
                                        u"ON CONFLICT (tmdb_id) DO UPDATE SET name = excluded.name"_s);
        if (!query) {
            return std::unexpected(query.error());
        }
        for (const GenreRecord &genre : genres) {
            query->bindValue(0, genre.tmdbId);
            query->bindValue(1, genre.name);
            if (auto done = Database::exec(*query); !done) {
                return std::unexpected(done.error());
            }
        }
        return {};
    });
}

std::expected<std::optional<MovieRecord>, Error> MetadataRepository::movie(qint64 id) const
{
    auto query = m_database.prepare(kMovieColumns + u"WHERE id = ?"_s);
    if (!query) {
        return std::unexpected(query.error());
    }
    query->addBindValue(id);
    if (auto done = Database::exec(*query); !done) {
        return std::unexpected(done.error());
    }
    if (!query->next()) {
        return std::optional<MovieRecord>();
    }
    MovieRecord record = readMovie(*query);
    query->finish();
    auto genreIds = genreIdsOf(u"SELECT genre_id FROM movie_genres WHERE movie_id = ? ORDER BY genre_id"_s, record.id);
    if (!genreIds) {
        return std::unexpected(genreIds.error());
    }
    record.genreIds = *genreIds;
    return record;
}

std::expected<std::optional<MovieRecord>, Error> MetadataRepository::movieByTmdbId(qint64 tmdbId) const
{
    auto query = m_database.prepare(u"SELECT id FROM movies WHERE tmdb_id = ?"_s);
    if (!query) {
        return std::unexpected(query.error());
    }
    query->addBindValue(tmdbId);
    if (auto done = Database::exec(*query); !done) {
        return std::unexpected(done.error());
    }
    if (!query->next()) {
        return std::optional<MovieRecord>();
    }
    const qint64 id = query->value(0).toLongLong();
    query->finish();
    return movie(id);
}

std::expected<std::optional<SeriesRecord>, Error> MetadataRepository::series(qint64 id) const
{
    auto query = m_database.prepare(kSeriesColumns + u"WHERE id = ?"_s);
    if (!query) {
        return std::unexpected(query.error());
    }
    query->addBindValue(id);
    if (auto done = Database::exec(*query); !done) {
        return std::unexpected(done.error());
    }
    if (!query->next()) {
        return std::optional<SeriesRecord>();
    }
    SeriesRecord record = readSeries(*query);
    query->finish();
    auto genreIds =
        genreIdsOf(u"SELECT genre_id FROM series_genres WHERE series_id = ? ORDER BY genre_id"_s, record.id);
    if (!genreIds) {
        return std::unexpected(genreIds.error());
    }
    record.genreIds = *genreIds;
    return record;
}

std::expected<std::optional<SeriesRecord>, Error> MetadataRepository::seriesByTmdbId(qint64 tmdbId) const
{
    auto query = m_database.prepare(u"SELECT id FROM series WHERE tmdb_id = ?"_s);
    if (!query) {
        return std::unexpected(query.error());
    }
    query->addBindValue(tmdbId);
    if (auto done = Database::exec(*query); !done) {
        return std::unexpected(done.error());
    }
    if (!query->next()) {
        return std::optional<SeriesRecord>();
    }
    const qint64 id = query->value(0).toLongLong();
    query->finish();
    return series(id);
}

std::expected<QList<EpisodeRecord>, Error> MetadataRepository::episodes(qint64 seriesId) const
{
    return episodesWhere(u"series_id = ? ORDER BY season, episode"_s, seriesId);
}

std::expected<std::optional<EpisodeRecord>, Error> MetadataRepository::episode(qint64 id) const
{
    const auto rows = episodesWhere(u"id = ?"_s, id);
    if (!rows) {
        return std::unexpected(rows.error());
    }
    return rows->isEmpty() ? std::nullopt : std::optional<EpisodeRecord>(rows->constFirst());
}

std::expected<QList<EpisodeRecord>, Error> MetadataRepository::episodesWhere(const QString &where, qint64 value) const
{
    auto query = m_database.prepare(u"SELECT id, series_id, season, episode, title, overview, runtime_min, still_file "
                                    u"FROM episodes WHERE "_s +
                                    where);
    if (!query) {
        return std::unexpected(query.error());
    }
    query->addBindValue(value);
    if (auto done = Database::exec(*query); !done) {
        return std::unexpected(done.error());
    }
    QList<EpisodeRecord> result;
    while (query->next()) {
        result.append(EpisodeRecord{
            .id = query->value(0).toLongLong(),
            .seriesId = query->value(1).toLongLong(),
            .season = query->value(2).toInt(),
            .episode = query->value(3).toInt(),
            .title = SqlValues::text(query->value(4)),
            .overview = SqlValues::text(query->value(5)),
            .runtimeMin = SqlValues::optionalInt(query->value(6)),
            .stillFile = SqlValues::text(query->value(7)),
        });
    }
    return result;
}

std::expected<QList<GenreRecord>, Error> MetadataRepository::genres() const
{
    auto query = m_database.execute(u"SELECT tmdb_id, name FROM genres ORDER BY name, tmdb_id"_s);
    if (!query) {
        return std::unexpected(query.error());
    }
    QList<GenreRecord> result;
    while (query->next()) {
        result.append(GenreRecord{.tmdbId = query->value(0).toInt(), .name = query->value(1).toString()});
    }
    return result;
}

std::expected<QList<int>, Error> MetadataRepository::moviesNotIn(const QString &metaLanguage) const
{
    return notIn(u"SELECT tmdb_id FROM movies WHERE meta_language <> ? ORDER BY id DESC"_s, metaLanguage);
}

std::expected<QList<int>, Error> MetadataRepository::seriesNotIn(const QString &metaLanguage) const
{
    return notIn(u"SELECT tmdb_id FROM series WHERE meta_language <> ? ORDER BY id DESC"_s, metaLanguage);
}

std::expected<QList<int>, Error> MetadataRepository::notIn(const QString &sql, const QString &metaLanguage) const
{
    auto query = m_database.prepare(sql);
    if (!query) {
        return std::unexpected(query.error());
    }
    query->addBindValue(metaLanguage);
    if (auto done = Database::exec(*query); !done) {
        return std::unexpected(done.error());
    }
    QList<int> ids;
    while (query->next()) {
        ids.append(query->value(0).toInt());
    }
    return ids;
}

std::expected<std::optional<int>, Error> MetadataRepository::manualSeries(qint64 folderId,
                                                                          const QString &seriesGroupKey) const
{
    auto query = m_database.prepare(
        u"SELECT s.tmdb_id FROM media_files f JOIN episodes e ON e.id = f.episode_id JOIN series s ON s.id = "
        u"e.series_id "
        u"WHERE f.series_group_key = ? AND f.folder_id = ? AND f.manual_match = 1 ORDER BY f.id DESC LIMIT 1"_s);
    if (!query) {
        return std::unexpected(query.error());
    }
    query->addBindValue(seriesGroupKey);
    query->addBindValue(folderId);
    if (auto done = Database::exec(*query); !done) {
        return std::unexpected(done.error());
    }
    return query->next() ? std::optional<int>(query->value(0).toInt()) : std::nullopt;
}

std::expected<int, Error> MetadataRepository::pruneOrphans()
{
    int removed = 0;
    auto pruned = m_database.transaction([&]() -> std::expected<void, Error> {
        auto movies = m_database.execute(
            u"DELETE FROM movies WHERE NOT EXISTS (SELECT 1 FROM media_files f WHERE f.movie_id = movies.id)"_s);
        if (!movies) {
            return std::unexpected(movies.error());
        }
        removed += movies->numRowsAffected();
        auto series = m_database.execute(
            u"DELETE FROM series WHERE NOT EXISTS (SELECT 1 FROM episodes e JOIN media_files f ON f.episode_id = e.id "
            u"WHERE e.series_id = series.id)"_s);
        if (!series) {
            return std::unexpected(series.error());
        }
        removed += series->numRowsAffected();
        return {};
    });
    if (!pruned) {
        return std::unexpected(pruned.error());
    }
    return removed;
}

std::expected<void, Error> MetadataRepository::replaceGenres(const QString &deleteSql, const QString &insertSql,
                                                             qint64 ownerId, const QList<int> &genreIds)
{
    auto removed = m_database.prepare(deleteSql);
    if (!removed) {
        return std::unexpected(removed.error());
    }
    removed->addBindValue(ownerId);
    if (auto done = Database::exec(*removed); !done) {
        return std::unexpected(done.error());
    }
    auto insert = m_database.prepare(insertSql);
    if (!insert) {
        return std::unexpected(insert.error());
    }
    for (const int genreId : genreIds) {
        insert->bindValue(0, ownerId);
        insert->bindValue(1, genreId);
        if (auto done = Database::exec(*insert); !done) {
            return std::unexpected(done.error());
        }
    }
    return {};
}

std::expected<QList<int>, Error> MetadataRepository::genreIdsOf(const QString &sql, qint64 ownerId) const
{
    auto query = m_database.prepare(sql);
    if (!query) {
        return std::unexpected(query.error());
    }
    query->addBindValue(ownerId);
    if (auto done = Database::exec(*query); !done) {
        return std::unexpected(done.error());
    }
    QList<int> ids;
    while (query->next()) {
        ids.append(query->value(0).toInt());
    }
    return ids;
}
