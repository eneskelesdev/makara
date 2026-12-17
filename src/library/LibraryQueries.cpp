// SPDX-License-Identifier: GPL-3.0-or-later
#include "LibraryQueries.h"

#include "Database.h"
#include "TextNormalize.h"
#include "library/ContinueWatching.h"
#include "repositories/SqlValues.h"

#include <QCollator>
#include <QSet>
#include <QSqlQuery>
#include <QStringView>
#include <QVariant>

#include <algorithm>
#include <initializer_list>

using namespace Qt::StringLiterals;

namespace {

// Item kinds of the item query.
constexpr int kMatchedMovie = 0;
constexpr int kMatchedSeries = 1;
constexpr int kPendingMovie = 2;
constexpr int kPendingSeries = 3;

// Per item aggregates of its files (see GridItem). `counted`: the files of the watched totals. A pending episode that
// joined a matched series is left out, so a series' N/M is the same as on its detail page (US-017).
#define MAKARA_ITEM_AGGREGATES                                                                                         \
    " MAX(added_at) AS added, MAX(id) AS last_id, GROUP_CONCAT(DISTINCT folder_id) AS folders,"                        \
    " MAX(watched) AS any_watched, MIN(CASE WHEN counted THEN watched END) AS all_watched,"                            \
    " SUM(CASE WHEN counted THEN watched ELSE 0 END) AS watched_count, SUM(counted) AS file_count,"                    \
    " MAX(CASE WHEN watched = 0 AND duration_s > 0 AND position_s > 0 THEN MIN(position_s / duration_s, 1.0) END)"     \
    " AS progress"

// Items (see LibraryQueries): kind, item_id (matched), group_key / title / year (pending; title also for matched items:
// the parsed one, a fallback for a missing metadata title) and the aggregates. Files that are missing, extras or
// unmatched never count. A pending file takes the movie / series of a matched file with the same parsed movie title +
// year / series_group_key (indexes of 0004_browse_indexes.sql) that is on disk itself: a moved file whose old row is
// missing stays an item of its own, with a file to play, until it is matched.
const QString kItemsCte = QStringLiteral(
    "WITH joined AS ("
    " SELECT f.id, f.added_at, f.folder_id, f.match_state, f.parsed_kind, f.parsed_title, f.parsed_year,"
    " f.series_group_key, COALESCE(ps.watched, 0) AS watched, ps.position_s, ps.duration_s,"
    " CASE WHEN f.match_state = 'matched' THEN f.movie_id"
    " WHEN f.parsed_kind = 'movie' THEN (SELECT o.movie_id FROM media_files o WHERE o.parsed_title = f.parsed_title"
    " AND o.parsed_year IS f.parsed_year AND o.match_state = 'matched' AND o.parsed_kind = 'movie'"
    " AND o.presence = 'present' AND o.is_extra = 0"
    " AND o.movie_id IS NOT NULL ORDER BY o.id LIMIT 1) END AS movie_id,"
    " CASE WHEN f.match_state = 'matched' THEN e.series_id"
    " WHEN f.parsed_kind = 'episode' THEN (SELECT oe.series_id FROM media_files o JOIN episodes oe"
    " ON oe.id = o.episode_id WHERE o.series_group_key = f.series_group_key AND o.match_state = 'matched'"
    " AND o.presence = 'present' AND o.is_extra = 0"
    " ORDER BY o.id LIMIT 1) END AS series_id"
    " FROM media_files f LEFT JOIN episodes e ON e.id = f.episode_id LEFT JOIN playback_state ps ON ps.file_id = f.id"
    " WHERE f.presence = 'present' AND f.is_extra = 0 AND f.match_state IN ('matched', 'pending')),"
    " files AS (SELECT *, (match_state = 'matched' OR series_id IS NULL) AS counted FROM joined),"
    " items AS ("
    " SELECT 0 AS kind, movie_id AS item_id, NULL AS group_key, MIN(parsed_title) AS title, NULL AS "
    "year," MAKARA_ITEM_AGGREGATES " FROM files WHERE movie_id IS NOT NULL GROUP BY movie_id"
    " UNION ALL"
    " SELECT 1, series_id, NULL, MIN(parsed_title), NULL," MAKARA_ITEM_AGGREGATES
    " FROM files WHERE series_id IS NOT NULL GROUP BY series_id"
    " UNION ALL"
    " SELECT 2, 0, NULL, parsed_title, parsed_year," MAKARA_ITEM_AGGREGATES
    " FROM files WHERE match_state = 'pending' AND parsed_kind = 'movie' AND movie_id IS NULL"
    " GROUP BY parsed_title, parsed_year"
    " UNION ALL"
    " SELECT 3, 0, series_group_key, MIN(parsed_title), NULL," MAKARA_ITEM_AGGREGATES
    " FROM files WHERE match_state = 'pending' AND parsed_kind = 'episode' AND series_id IS NULL"
    " GROUP BY series_group_key) ");

#undef MAKARA_ITEM_AGGREGATES

// Columns of readItem() / readGridItem().
#define MAKARA_ITEM_COLUMNS                                                                                            \
    "SELECT i.kind, i.item_id, i.group_key, i.added, i.last_id,"                                                       \
    " COALESCE(m.title, s.title, i.title), COALESCE(m.year, s.first_air_year, i.year),"                                \
    " COALESCE(m.overview, s.overview), COALESCE(m.poster_file, s.poster_file),"                                       \
    " COALESCE(m.backdrop_file, s.backdrop_file),"                                                                     \
    " i.folders, i.any_watched, i.all_watched, i.watched_count, i.file_count, i.progress"
#define MAKARA_ITEM_JOINS                                                                                              \
    " LEFT JOIN movies m ON i.kind = 0 AND m.id = i.item_id LEFT JOIN series s ON i.kind = 1 AND s.id = i.item_id "

const QString kItemsSelect = kItemsCte + QStringLiteral(MAKARA_ITEM_COLUMNS " FROM items i" MAKARA_ITEM_JOINS);

const QString kRecentSql = kItemsSelect + QStringLiteral("ORDER BY i.added DESC, i.last_id DESC LIMIT ?");
const QString kGridSql = kItemsSelect + QStringLiteral("WHERE i.kind IN (?, ?)");
const QString kGenreGridSql =
    kItemsSelect +
    QStringLiteral("WHERE (i.kind = 0 AND i.item_id IN (SELECT movie_id FROM movie_genres WHERE genre_id = ?))"
                   " OR (i.kind = 1 AND i.item_id IN (SELECT series_id FROM series_genres WHERE genre_id = ?))");
const QString kSearchSql =
    kItemsCte + QStringLiteral(MAKARA_ITEM_COLUMNS ", COALESCE(m.original_title, s.original_title)"
                                                   " FROM items i" MAKARA_ITEM_JOINS);
const QString kGenreNameSql = QStringLiteral("SELECT name FROM genres WHERE tmdb_id = ?");
// The newest items of every genre with enough of them, and the genre's id, name and item count (columns 16 - 18).
const QString kGenreShelvesSql =
    kItemsCte +
    QStringLiteral(", tagged AS (SELECT i.*, g.genre_id FROM items i JOIN movie_genres g ON g.movie_id = i.item_id"
                   " WHERE i.kind = 0 UNION ALL SELECT i.*, g.genre_id FROM items i"
                   " JOIN series_genres g ON g.series_id = i.item_id WHERE i.kind = 1),"
                   " ranked AS (SELECT *, COUNT(*) OVER (PARTITION BY genre_id) AS genre_items,"
                   " ROW_NUMBER() OVER (PARTITION BY genre_id ORDER BY added DESC, last_id DESC) AS place"
                   " FROM tagged) " MAKARA_ITEM_COLUMNS ", i.genre_id, n.name, i.genre_items FROM ranked i"
                   " JOIN genres n ON n.tmdb_id = i.genre_id" MAKARA_ITEM_JOINS
                   "WHERE i.genre_items >= ? AND i.place <= ? ORDER BY i.genre_id, i.place");
#undef MAKARA_ITEM_JOINS
#undef MAKARA_ITEM_COLUMNS
const QString kCountSql = kItemsCte + QStringLiteral("SELECT COUNT(*) FROM items");

#define MAKARA_UNMATCHED "f.match_state = 'unmatched' AND f.presence = 'present'"
const QString kUnmatchedSql = QStringLiteral(
    "SELECT f.id, f.folder_id, f.rel_path, f.parsed_kind, f.unmatched_reason, f.is_extra, ps.position_s, ps.duration_s,"
    " COALESCE(ps.watched, 0) FROM media_files f LEFT JOIN playback_state ps ON ps.file_id = f.id"
    " WHERE " MAKARA_UNMATCHED " ORDER BY f.is_extra, f.folder_id, f.rel_path");
const QString kUnmatchedCountSql =
    QStringLiteral("SELECT COUNT(*) FROM media_files f WHERE f.is_extra = 0 AND " MAKARA_UNMATCHED);
#undef MAKARA_UNMATCHED

// Common filter of playable files.
#define MAKARA_PLAYABLE "presence = 'present' AND is_extra = 0"

const QString kMovieFileSql = QStringLiteral(
    "SELECT id, folder_id, rel_path, 0, 0 FROM media_files WHERE movie_id = ? AND match_state = 'matched' "
    "AND " MAKARA_PLAYABLE " ORDER BY COALESCE(size_bytes, 0) DESC, id");
const QString kSeriesFileSql =
    QStringLiteral("SELECT f.id, f.folder_id, f.rel_path, e.season, e.episode FROM media_files f"
                   " JOIN episodes e ON e.id = f.episode_id WHERE e.series_id = ? AND f.match_state = 'matched' AND "
                   "f.presence = 'present' AND f.is_extra = 0"
                   " ORDER BY (e.season = 0), e.season, e.episode, f.id");
const QString kPendingMovieFileSql = QStringLiteral(
    "SELECT id, folder_id, rel_path, 0, 0 FROM media_files WHERE match_state = 'pending' AND parsed_kind = 'movie'"
    " AND parsed_title IS ? AND parsed_year IS ? AND " MAKARA_PLAYABLE " ORDER BY COALESCE(size_bytes, 0) DESC, id");
const QString kPendingSeriesFileSql =
    QStringLiteral("SELECT id, folder_id, rel_path, COALESCE(parsed_season, 1), parsed_episode FROM media_files"
                   " WHERE match_state = 'pending' AND parsed_kind = 'episode'"
                   " AND series_group_key IS ? AND " MAKARA_PLAYABLE
                   " ORDER BY (COALESCE(parsed_season, 1) = 0), parsed_season, parsed_episode, id");
const QString kPlayTitleSql = QStringLiteral(
    "SELECT m.title, s.title, e.season, e.episode, e.title, f.parsed_title, f.parsed_season, f.parsed_episode"
    " FROM media_files f LEFT JOIN movies m ON m.id = f.movie_id LEFT JOIN episodes e ON e.id = f.episode_id"
    " LEFT JOIN series s ON s.id = e.series_id WHERE f.id = ?");

const QString kMovieSql = QStringLiteral("SELECT title, original_title, year, runtime_min, rating, overview,"
                                         " poster_file, backdrop_file FROM movies WHERE id = ?");
const QString kMovieGenresSql =
    QStringLiteral("SELECT g.name FROM movie_genres mg JOIN genres g ON g.tmdb_id = mg.genre_id"
                   " WHERE mg.movie_id = ? ORDER BY mg.rowid");
const QString kMovieDetailFileSql = QStringLiteral(
    "SELECT f.id, f.folder_id, f.rel_path, ps.position_s, ps.duration_s FROM media_files f"
    " LEFT JOIN playback_state ps ON ps.file_id = f.id WHERE f.movie_id = ? AND f.match_state = 'matched'"
    " AND f.presence = 'present' AND f.is_extra = 0 ORDER BY COALESCE(f.size_bytes, 0) DESC, f.id");
const QString kMovieWatchedSql =
    QStringLiteral("SELECT COALESCE(MAX(ps.watched), 0) FROM media_files f JOIN playback_state ps ON ps.file_id = f.id"
                   " WHERE f.movie_id = ? AND f.match_state = 'matched' AND f.presence = 'present' AND f.is_extra = 0");

const QString kSeriesSql = QStringLiteral("SELECT title, original_title, first_air_year, last_air_year, overview,"
                                          " poster_file, backdrop_file FROM series WHERE id = ?");
const QString kSeriesGenresSql =
    QStringLiteral("SELECT g.name FROM series_genres sg JOIN genres g ON g.tmdb_id = sg.genre_id"
                   " WHERE sg.series_id = ? ORDER BY sg.rowid");
// Episode files on disk of a series.
#define MAKARA_EPISODE_FILES                                                                                           \
    " FROM media_files f JOIN episodes e ON e.id = f.episode_id LEFT JOIN playback_state ps ON ps.file_id = f.id"      \
    " WHERE e.series_id = ? AND f.match_state = 'matched' AND f.presence = 'present' AND f.is_extra = 0"
const QString kSeasonsSql =
    QStringLiteral("SELECT e.season, COUNT(*), SUM(COALESCE(ps.watched, 0))" MAKARA_EPISODE_FILES
                   " GROUP BY e.season ORDER BY (e.season = 0), e.season");
const QString kSeriesFoldersSql =
    QStringLiteral("SELECT DISTINCT f.folder_id" MAKARA_EPISODE_FILES " ORDER BY f.folder_id");
const QString kEpisodeRowsSql =
    QStringLiteral("SELECT f.id, f.folder_id, e.season, e.episode, e.title, e.overview, e.still_file, e.runtime_min,"
                   " COALESCE(ps.watched, 0), ps.position_s, ps.duration_s, f.rel_path" MAKARA_EPISODE_FILES);
const QString kEpisodesSql = kEpisodeRowsSql + QStringLiteral(" AND e.season = ? ORDER BY e.episode, f.id");
const QString kNextEpisodeSql =
    kEpisodeRowsSql +
    QStringLiteral(" ORDER BY (e.season = 0), COALESCE(ps.watched, 0), e.season, e.episode, f.id LIMIT 1");
const QString kSeriesOfFileSql = QStringLiteral("SELECT e.series_id FROM media_files f JOIN episodes e"
                                                " ON e.id = f.episode_id WHERE f.id = ? AND f.match_state = 'matched'");
const QString kEpisodeFileSql = kEpisodeRowsSql + QStringLiteral(" AND f.id = ?");

// Last played or marked as watched.
#define MAKARA_ACTIVITY "MAX(COALESCE(ps.last_played_at, 0), COALESCE(ps.watched_at, 0))"
#define MAKARA_ACTIVITY_COLUMNS                                                                                        \
    "SELECT e.series_id, f.id, f.folder_id, e.season, e.episode, COALESCE(ps.watched, 0), ps.position_s,"              \
    " ps.duration_s, " MAKARA_ACTIVITY
const QString kSeriesActivitySql =
    QStringLiteral(MAKARA_ACTIVITY_COLUMNS ", NULL" MAKARA_EPISODE_FILES " ORDER BY f.id");
// Every episode on disk of the series that were watched at all, with the time they were removed from the shelf.
const QString kContinueSeriesSql = QStringLiteral(
    MAKARA_ACTIVITY_COLUMNS
    ", h.hidden_at FROM episodes e JOIN media_files f ON f.episode_id = e.id"
    " LEFT JOIN playback_state ps ON ps.file_id = f.id LEFT JOIN series_continue_hidden h ON h.series_id = e.series_id"
    " WHERE f.match_state = 'matched' AND f.presence = 'present' AND f.is_extra = 0 AND e.series_id IN"
    " (SELECT we.series_id FROM playback_state wp JOIN media_files wf ON wf.id = wp.file_id"
    " JOIN episodes we ON we.id = wf.episode_id WHERE wp.watched = 1 OR wp.position_s > 0)"
    " ORDER BY e.series_id, f.id");
const QString kContinueMoviesSql = QStringLiteral(
    "SELECT f.movie_id, f.id, f.folder_id, f.rel_path, ps.position_s, ps.duration_s, " MAKARA_ACTIVITY " AS activity"
    " FROM playback_state ps JOIN media_files f ON f.id = ps.file_id WHERE ps.position_s > 0 AND ps.watched = 0"
    " AND ps.hidden_from_continue = 0 AND f.movie_id IS NOT NULL AND f.match_state = 'matched'"
    " AND f.presence = 'present' AND f.is_extra = 0 AND NOT EXISTS (SELECT 1 FROM media_files o"
    " JOIN playback_state op ON op.file_id = o.id WHERE o.movie_id = f.movie_id AND op.watched = 1"
    " AND o.match_state = 'matched' AND o.presence = 'present' AND o.is_extra = 0)"
    " ORDER BY activity DESC, f.id DESC");
const QString kContinueMovieInfoSql =
    QStringLiteral("SELECT title, year, overview, backdrop_file FROM movies WHERE id = ?");
const QString kContinueEpisodeInfoSql =
    QStringLiteral("SELECT s.title, s.first_air_year, s.overview, s.backdrop_file, e.still_file, f.rel_path"
                   " FROM media_files f JOIN episodes e ON e.id = f.episode_id JOIN series s ON s.id = e.series_id"
                   " WHERE f.id = ?");

#undef MAKARA_ACTIVITY_COLUMNS
#undef MAKARA_ACTIVITY
#undef MAKARA_EPISODE_FILES
#undef MAKARA_PLAYABLE

QList<qint64> idList(const QString &commaSeparated)
{
    QList<qint64> ids;
    for (const QStringView part : QStringView(commaSeparated).split(u',', Qt::SkipEmptyParts)) {
        ids.append(part.toLongLong());
    }
    std::ranges::sort(ids);
    return ids;
}

ShelfItem readItem(const QSqlQuery &query)
{
    using SqlValues::optionalInt;
    using SqlValues::text;
    ShelfItem item;
    const int kind = query.value(0).toInt();
    item.kind = (kind == kMatchedSeries || kind == kPendingSeries) ? ShelfItem::Kind::Series : ShelfItem::Kind::Movie;
    item.pending = kind == kPendingMovie || kind == kPendingSeries;
    item.itemId = item.pending ? 0 : query.value(1).toLongLong();
    item.groupKey = kind == kPendingSeries ? text(query.value(2)) : QString();
    item.addedAt = query.value(3).toLongLong();
    item.title = text(query.value(5));
    item.year = optionalInt(query.value(6));
    item.overview = text(query.value(7));
    item.posterFile = text(query.value(8));
    item.backdropFile = text(query.value(9));
    item.folderIds = idList(query.value(10).toString());
    const bool series = item.kind == ShelfItem::Kind::Series;
    const int watchedCount = query.value(13).toInt();
    const int fileCount = query.value(14).toInt();
    item.watched = series ? (fileCount > 0 && query.value(12).toInt() != 0) : query.value(11).toInt() != 0;
    if (!item.watched) {
        item.progress = series ? (fileCount > 0 ? static_cast<double>(watchedCount) / fileCount : 0.0)
                               : std::clamp(query.value(15).toDouble(), 0.0, 1.0);
    }
    return item;
}

double progressOf(bool watched, const QVariant &positionS, const QVariant &durationS)
{
    const double duration = durationS.toDouble();
    if (watched || positionS.isNull() || duration <= 0.0) {
        return 0.0;
    }
    return std::clamp(positionS.toDouble() / duration, 0.0, 1.0);
}

GridItem readGridItem(const QSqlQuery &query)
{
    GridItem grid;
    grid.item = readItem(query);
    grid.lastFileId = query.value(4).toLongLong();
    return grid;
}

// Columns of kEpisodeRowsSql.
EpisodeRow readEpisode(const QSqlQuery &query)
{
    using SqlValues::optionalDouble;
    using SqlValues::text;
    EpisodeRow row;
    row.fileId = query.value(0).toLongLong();
    row.folderId = query.value(1).toLongLong();
    row.season = query.value(2).toInt();
    row.episode = query.value(3).toInt();
    row.title = text(query.value(4));
    row.overview = text(query.value(5));
    row.stillFile = text(query.value(6));
    row.runtimeMin = SqlValues::optionalInt(query.value(7));
    row.watched = query.value(8).toInt() != 0;
    row.progress = progressOf(row.watched, query.value(9), query.value(10));
    row.positionS = optionalDouble(query.value(9));
    row.durationS = optionalDouble(query.value(10));
    row.relPath = query.value(11).toString();
    return row;
}

// Columns of MAKARA_ACTIVITY_COLUMNS after the series id.
ContinueWatching::Episode readActivity(const QSqlQuery &query)
{
    return {.fileId = query.value(1).toLongLong(),
            .folderId = query.value(2).toLongLong(),
            .season = query.value(3).toInt(),
            .episode = query.value(4).toInt(),
            .watched = query.value(5).toInt() != 0,
            .positionS = SqlValues::optionalDouble(query.value(6)),
            .durationS = SqlValues::optionalDouble(query.value(7)),
            .activity = query.value(8).toLongLong()};
}

std::expected<QSqlQuery, Error> run(const Database &database, const QString &sql, std::initializer_list<QVariant> binds)
{
    auto query = database.prepare(sql);
    if (!query) {
        return std::unexpected(query.error());
    }
    for (const QVariant &value : binds) {
        query->addBindValue(value);
    }
    if (auto done = Database::exec(*query); !done) {
        return std::unexpected(done.error());
    }
    return std::move(*query);
}

std::expected<QStringList, Error> names(const Database &database, const QString &sql, qint64 id)
{
    auto query = run(database, sql, {id});
    if (!query) {
        return std::unexpected(query.error());
    }
    QStringList list;
    while (query->next()) {
        list.append(query->value(0).toString());
    }
    return list;
}

} // namespace

LibraryQueries::LibraryQueries(Database &database)
    : m_database(database)
{}

std::expected<QList<ShelfItem>, Error> LibraryQueries::recentlyAdded(int limit) const
{
    auto query = m_database.prepare(kRecentSql);
    if (!query) {
        return std::unexpected(query.error());
    }
    query->addBindValue(qMax(0, limit));
    if (auto done = Database::exec(*query); !done) {
        return std::unexpected(done.error());
    }
    QList<ShelfItem> items;
    while (query->next()) {
        items.append(readItem(*query));
    }
    return items;
}

std::expected<int, Error> LibraryQueries::shelfItemCount() const
{
    auto query = m_database.execute(kCountSql);
    if (!query) {
        return std::unexpected(query.error());
    }
    return query->next() ? query->value(0).toInt() : 0;
}

std::expected<QList<UnmatchedFile>, Error> LibraryQueries::unmatchedFiles() const
{
    auto query = m_database.execute(kUnmatchedSql);
    if (!query) {
        return std::unexpected(query.error());
    }
    QList<UnmatchedFile> files;
    while (query->next()) {
        const std::optional<double> position = SqlValues::optionalDouble(query->value(6));
        const bool halfWatched = ContinueWatching::isHalfWatched(query->value(8).toInt() != 0, position,
                                                                 SqlValues::optionalDouble(query->value(7)));
        files.append({.file = {.fileId = query->value(0).toLongLong(),
                               .folderId = query->value(1).toLongLong(),
                               .relPath = query->value(2).toString()},
                      .parsedKind = MediaFileRepository::kindFromName(query->value(3).toString()),
                      .reason = MediaFileRepository::reasonFromName(query->value(4).toString()),
                      .isExtra = query->value(5).toInt() != 0,
                      .savedPosition = halfWatched ? *position : 0.0});
    }
    return files;
}

std::expected<int, Error> LibraryQueries::unmatchedCount() const
{
    auto query = m_database.execute(kUnmatchedCountSql);
    if (!query) {
        return std::unexpected(query.error());
    }
    return query->next() ? query->value(0).toInt() : 0;
}

std::expected<std::optional<PlayableFile>, Error>
LibraryQueries::firstPlayable(const ShelfItem &item, const QList<qint64> &preferredFolders) const
{
    const bool series = item.kind == ShelfItem::Kind::Series;
    const QString &sql = item.pending ? (series ? kPendingSeriesFileSql : kPendingMovieFileSql)
                                      : (series ? kSeriesFileSql : kMovieFileSql);
    auto query = m_database.prepare(sql);
    if (!query) {
        return std::unexpected(query.error());
    }
    if (!item.pending) {
        query->addBindValue(item.itemId);
    } else if (series) {
        query->addBindValue(SqlValues::bindText(item.groupKey));
    } else {
        query->addBindValue(SqlValues::bindText(item.title));
        query->addBindValue(SqlValues::bindOptional(item.year));
    }
    if (auto done = Database::exec(*query); !done) {
        return std::unexpected(done.error());
    }
    std::optional<PlayableFile> first;
    std::pair<QVariant, QVariant> episode; // of the first row; later rows count only as other copies of it
    while (query->next()) {
        const std::pair rowEpisode{query->value(3), query->value(4)};
        if (first && rowEpisode != episode) {
            break;
        }
        PlayableFile file{.fileId = query->value(0).toLongLong(),
                          .folderId = query->value(1).toLongLong(),
                          .relPath = query->value(2).toString()};
        if (preferredFolders.contains(file.folderId)) {
            return std::optional(std::move(file));
        }
        if (!first) {
            first = std::move(file);
            episode = rowEpisode;
        }
    }
    return first;
}

std::expected<QString, Error> LibraryQueries::playTitle(qint64 fileId) const
{
    auto query = run(m_database, kPlayTitleSql, {fileId});
    if (!query) {
        return std::unexpected(query.error());
    }
    if (!query->next()) {
        return QString();
    }
    if (const QString movie = query->value(0).toString(); !movie.isEmpty()) {
        return movie;
    }
    const bool matched = !query->value(1).isNull();
    QStringList parts{query->value(matched ? 1 : 5).toString()};
    const QVariant season = query->value(matched ? 2 : 6);
    const QVariant number = query->value(matched ? 3 : 7);
    if (!number.isNull()) {
        parts.append(QStringLiteral("S%1E%2")
                         .arg(season.isNull() ? 1 : season.toInt(), 2, 10, QLatin1Char('0'))
                         .arg(number.toInt(), 2, 10, QLatin1Char('0')));
    }
    parts.append(query->value(4).toString());
    parts.removeAll(QString());
    return parts.join(QStringLiteral(" – "));
}

std::expected<QList<GridItem>, Error> LibraryQueries::gridItems(ShelfItem::Kind kind) const
{
    const bool series = kind == ShelfItem::Kind::Series;
    auto query =
        run(m_database, kGridSql, {series ? kMatchedSeries : kMatchedMovie, series ? kPendingSeries : kPendingMovie});
    if (!query) {
        return std::unexpected(query.error());
    }
    QList<GridItem> items;
    while (query->next()) {
        items.append(readGridItem(*query));
    }
    return items;
}

std::expected<QList<GridItem>, Error> LibraryQueries::genreItems(int genreId) const
{
    auto query = run(m_database, kGenreGridSql, {genreId, genreId});
    if (!query) {
        return std::unexpected(query.error());
    }
    QList<GridItem> items;
    while (query->next()) {
        items.append(readGridItem(*query));
    }
    return items;
}

std::expected<QList<GridItem>, Error> LibraryQueries::searchItems(const QString &text) const
{
    const QString term = TextNormalize::fold(text).trimmed();
    QList<GridItem> items;
    if (term.isEmpty()) {
        return items;
    }
    auto query = run(m_database, kSearchSql, {});
    if (!query) {
        return std::unexpected(query.error());
    }
    while (query->next()) {
        // 5: title, 16: original title
        if (TextNormalize::fold(query->value(5).toString()).contains(term) ||
            TextNormalize::fold(query->value(16).toString()).contains(term)) {
            items.append(readGridItem(*query));
        }
    }
    return items;
}

std::expected<QString, Error> LibraryQueries::genreName(int genreId) const
{
    auto query = run(m_database, kGenreNameSql, {genreId});
    if (!query) {
        return std::unexpected(query.error());
    }
    return query->next() ? query->value(0).toString() : QString();
}

std::expected<QList<GenreShelf>, Error> LibraryQueries::genreShelves(int limitShelves, int limitItems,
                                                                     int minItems) const
{
    auto query = run(m_database, kGenreShelvesSql, {minItems, limitItems});
    if (!query) {
        return std::unexpected(query.error());
    }
    QList<GenreShelf> shelves;
    while (query->next()) {
        const int genreId = query->value(16).toInt();
        if (shelves.isEmpty() || shelves.constLast().genreId != genreId) {
            shelves.append({.genreId = genreId,
                            .name = query->value(17).toString(),
                            .itemCount = query->value(18).toInt(),
                            .items = {}});
        }
        shelves.last().items.append(readItem(*query));
    }
    // Names by the interface language (LanguageManager sets the default locale).
    const QCollator collator{QLocale()};
    std::ranges::stable_sort(shelves, [&collator](const GenreShelf &a, const GenreShelf &b) {
        return a.itemCount != b.itemCount ? a.itemCount > b.itemCount : collator.compare(a.name, b.name) < 0;
    });
    shelves.resize(std::clamp<qsizetype>(limitShelves, 0, shelves.size()));
    return shelves;
}

std::expected<std::optional<MovieDetail>, Error>
LibraryQueries::movieDetail(qint64 movieId, const QList<qint64> &preferredFolders) const
{
    using SqlValues::optionalDouble;
    using SqlValues::optionalInt;
    using SqlValues::text;
    auto movie = run(m_database, kMovieSql, {movieId});
    if (!movie) {
        return std::unexpected(movie.error());
    }
    if (!movie->next()) {
        return std::optional<MovieDetail>();
    }
    MovieDetail detail;
    detail.movieId = movieId;
    detail.title = text(movie->value(0));
    detail.originalTitle = text(movie->value(1));
    detail.year = optionalInt(movie->value(2));
    detail.runtimeMin = optionalInt(movie->value(3));
    detail.rating = optionalDouble(movie->value(4));
    detail.overview = text(movie->value(5));
    detail.posterFile = text(movie->value(6));
    detail.backdropFile = text(movie->value(7));

    auto genres = names(m_database, kMovieGenresSql, movieId);
    if (!genres) {
        return std::unexpected(genres.error());
    }
    detail.genres = *genres;

    auto file = run(m_database, kMovieDetailFileSql, {movieId});
    if (!file) {
        return std::unexpected(file.error());
    }
    while (file->next()) {
        const bool preferred = preferredFolders.contains(file->value(1).toLongLong());
        if (detail.file && !preferred) {
            continue;
        }
        detail.file = PlayableFile{.fileId = file->value(0).toLongLong(),
                                   .folderId = file->value(1).toLongLong(),
                                   .relPath = file->value(2).toString()};
        detail.positionS = optionalDouble(file->value(3));
        detail.durationS = optionalDouble(file->value(4));
        if (preferred) {
            break;
        }
    }

    auto watched = run(m_database, kMovieWatchedSql, {movieId});
    if (!watched) {
        return std::unexpected(watched.error());
    }
    detail.watched = watched->next() && watched->value(0).toInt() != 0;
    return std::optional<MovieDetail>(std::move(detail));
}

std::expected<std::optional<SeriesDetail>, Error> LibraryQueries::seriesDetail(qint64 seriesId) const
{
    using SqlValues::optionalInt;
    using SqlValues::text;
    auto series = run(m_database, kSeriesSql, {seriesId});
    if (!series) {
        return std::unexpected(series.error());
    }
    if (!series->next()) {
        return std::optional<SeriesDetail>();
    }
    SeriesDetail detail;
    detail.seriesId = seriesId;
    detail.title = text(series->value(0));
    detail.originalTitle = text(series->value(1));
    detail.firstAirYear = optionalInt(series->value(2));
    detail.lastAirYear = optionalInt(series->value(3));
    detail.overview = text(series->value(4));
    detail.posterFile = text(series->value(5));
    detail.backdropFile = text(series->value(6));

    auto genres = names(m_database, kSeriesGenresSql, seriesId);
    if (!genres) {
        return std::unexpected(genres.error());
    }
    detail.genres = *genres;

    auto seasons = run(m_database, kSeasonsSql, {seriesId});
    if (!seasons) {
        return std::unexpected(seasons.error());
    }
    while (seasons->next()) {
        detail.seasons.append(SeasonInfo{.season = seasons->value(0).toInt(),
                                         .episodeCount = seasons->value(1).toInt(),
                                         .watchedCount = seasons->value(2).toInt()});
    }

    auto folders = run(m_database, kSeriesFoldersSql, {seriesId});
    if (!folders) {
        return std::unexpected(folders.error());
    }
    while (folders->next()) {
        detail.folderIds.append(folders->value(0).toLongLong());
    }
    return std::optional<SeriesDetail>(std::move(detail));
}

std::expected<QList<EpisodeRow>, Error> LibraryQueries::episodes(qint64 seriesId, int season) const
{
    auto query = run(m_database, kEpisodesSql, {seriesId, season});
    if (!query) {
        return std::unexpected(query.error());
    }
    QList<EpisodeRow> rows;
    while (query->next()) {
        rows.append(readEpisode(*query));
    }
    return rows;
}

std::expected<std::optional<EpisodeRow>, Error> LibraryQueries::nextEpisode(qint64 seriesId,
                                                                            const QList<qint64> &preferredFolders) const
{
    auto activity = run(m_database, kSeriesActivitySql, {seriesId});
    if (!activity) {
        return std::unexpected(activity.error());
    }
    QList<ContinueWatching::Episode> episodes;
    while (activity->next()) {
        episodes.append(readActivity(*activity));
    }
    const auto target = ContinueWatching::target(episodes, preferredFolders);
    auto query = target ? run(m_database, kEpisodeFileSql, {seriesId, episodes.at(target->index).fileId})
                        : run(m_database, kNextEpisodeSql, {seriesId});
    if (!query) {
        return std::unexpected(query.error());
    }
    return query->next() ? std::optional<EpisodeRow>(readEpisode(*query)) : std::nullopt;
}

std::expected<std::optional<EpisodeRow>, Error>
LibraryQueries::episodeAfter(qint64 fileId, const QList<qint64> &preferredFolders) const
{
    auto series = run(m_database, kSeriesOfFileSql, {fileId});
    if (!series) {
        return std::unexpected(series.error());
    }
    if (!series->next()) {
        return std::optional<EpisodeRow>();
    }
    const qint64 seriesId = series->value(0).toLongLong();
    auto activity = run(m_database, kSeriesActivitySql, {seriesId});
    if (!activity) {
        return std::unexpected(activity.error());
    }
    QList<ContinueWatching::Episode> episodes;
    while (activity->next()) {
        episodes.append(readActivity(*activity));
    }
    const auto next = ContinueWatching::after(episodes, fileId, preferredFolders);
    if (!next) {
        return std::optional<EpisodeRow>();
    }
    auto query = run(m_database, kEpisodeFileSql, {seriesId, episodes.at(*next).fileId});
    if (!query) {
        return std::unexpected(query.error());
    }
    return query->next() ? std::optional<EpisodeRow>(readEpisode(*query)) : std::nullopt;
}

std::expected<QList<ContinueItem>, Error> LibraryQueries::continueWatching(int limit,
                                                                           const QList<qint64> &preferredFolders) const
{
    QList<ContinueItem> items;

    auto movies = run(m_database, kContinueMoviesSql, {});
    if (!movies) {
        return std::unexpected(movies.error());
    }
    QSet<qint64> seen; // of several files of a movie the one played last
    while (movies->next()) {
        const qint64 movieId = movies->value(0).toLongLong();
        const double position = movies->value(4).toDouble();
        const std::optional<double> duration = SqlValues::optionalDouble(movies->value(5));
        if (!ContinueWatching::isHalfWatched(false, position, duration) || seen.contains(movieId)) {
            continue;
        }
        seen.insert(movieId);
        ContinueItem item;
        item.itemId = movieId;
        item.file = {.fileId = movies->value(1).toLongLong(),
                     .folderId = movies->value(2).toLongLong(),
                     .relPath = movies->value(3).toString()};
        item.positionS = position;
        item.durationS = duration.value_or(0.0);
        item.activity = movies->value(6).toLongLong();
        items.append(item);
    }

    auto series = run(m_database, kContinueSeriesSql, {});
    if (!series) {
        return std::unexpected(series.error());
    }
    qint64 seriesId = 0;
    std::optional<qint64> hiddenAt;
    QList<ContinueWatching::Episode> episodes;
    const auto finishSeries = [&] {
        const auto target = ContinueWatching::target(episodes, preferredFolders);
        if (target && (!hiddenAt || target->activity > *hiddenAt)) {
            const ContinueWatching::Episode &episode = episodes.at(target->index);
            ContinueItem item;
            item.kind = ShelfItem::Kind::Series;
            item.itemId = seriesId;
            item.file = {.fileId = episode.fileId, .folderId = episode.folderId, .relPath = {}};
            item.season = episode.season;
            item.episode = episode.episode;
            item.upNext = !target->resume;
            if (target->resume) {
                item.positionS = episode.positionS.value_or(0.0);
                item.durationS = episode.durationS.value_or(0.0);
            }
            item.activity = target->activity;
            items.append(item);
        }
        episodes.clear();
    };
    while (series->next()) {
        if (const qint64 id = series->value(0).toLongLong(); id != seriesId) {
            finishSeries();
            seriesId = id;
            hiddenAt = SqlValues::optionalInt64(series->value(9));
        }
        episodes.append(readActivity(*series));
    }
    finishSeries();

    std::ranges::stable_sort(items, [](const ContinueItem &a, const ContinueItem &b) {
        return a.activity != b.activity ? a.activity > b.activity : a.file.fileId > b.file.fileId;
    });
    QList<ContinueItem> shown;
    for (ContinueItem &item : items) {
        if (shown.size() >= limit) {
            break;
        }
        const auto described = describe(item);
        if (!described) {
            return std::unexpected(described.error());
        }
        if (*described) {
            shown.append(item);
        }
    }
    return shown;
}

std::expected<bool, Error> LibraryQueries::describe(ContinueItem &item) const
{
    const bool series = item.kind == ShelfItem::Kind::Series;
    auto query = series ? run(m_database, kContinueEpisodeInfoSql, {item.file.fileId})
                        : run(m_database, kContinueMovieInfoSql, {item.itemId});
    if (!query) {
        return std::unexpected(query.error());
    }
    if (!query->next()) {
        return false;
    }
    using SqlValues::text;
    item.title = text(query->value(0));
    item.year = SqlValues::optionalInt(query->value(1));
    item.overview = text(query->value(2));
    item.backdropFile = text(query->value(3));
    if (series) {
        item.stillFile = text(query->value(4));
        item.file.relPath = query->value(5).toString();
    }
    return true;
}
