// SPDX-License-Identifier: GPL-3.0-or-later
#include "LibraryQueries.h"

#include "Database.h"
#include "repositories/SqlValues.h"

#include <QSqlQuery>
#include <QVariant>

using namespace Qt::StringLiterals;

namespace {

// Item kinds of the shelf query.
constexpr int kMatchedMovie = 0;
constexpr int kMatchedSeries = 1;
constexpr int kPendingMovie = 2;
constexpr int kPendingSeries = 3;

// Shelf items (see LibraryQueries): kind, item_id (matched), group_key / title / year (pending), newest added_at and
// file id. Files that are missing, extras or unmatched never count.
const QString kShelfItems = QStringLiteral(
    "WITH files AS ("
    " SELECT f.id, f.added_at, f.match_state, f.parsed_kind, f.parsed_title, f.parsed_year, f.series_group_key,"
    " f.movie_id, e.series_id"
    " FROM media_files f LEFT JOIN episodes e ON e.id = f.episode_id"
    " WHERE f.presence = 'present' AND f.is_extra = 0 AND f.match_state IN ('matched', 'pending')),"
    " items AS ("
    " SELECT 0 AS kind, movie_id AS item_id, NULL AS group_key, NULL AS title, NULL AS year,"
    " MAX(added_at) AS added, MAX(id) AS last_id"
    " FROM files WHERE match_state = 'matched' AND movie_id IS NOT NULL GROUP BY movie_id"
    " UNION ALL"
    " SELECT 1, series_id, NULL, NULL, NULL, MAX(added_at), MAX(id)"
    " FROM files WHERE match_state = 'matched' AND series_id IS NOT NULL GROUP BY series_id"
    " UNION ALL"
    " SELECT 2, 0, NULL, parsed_title, parsed_year, MAX(added_at), MAX(id)"
    " FROM files WHERE match_state = 'pending' AND parsed_kind = 'movie' GROUP BY parsed_title, parsed_year"
    " UNION ALL"
    " SELECT 3, 0, series_group_key, MIN(parsed_title), NULL, MAX(added_at), MAX(id)"
    " FROM files WHERE match_state = 'pending' AND parsed_kind = 'episode' GROUP BY series_group_key) ");

const QString kRecentSql =
    kShelfItems + QStringLiteral("SELECT i.kind, i.item_id, i.group_key, i.title, i.year, i.added,"
                                 " m.title, m.year, m.overview, m.poster_file, m.backdrop_file,"
                                 " s.title, s.first_air_year, s.overview, s.poster_file, s.backdrop_file"
                                 " FROM items i"
                                 " LEFT JOIN movies m ON i.kind = 0 AND m.id = i.item_id"
                                 " LEFT JOIN series s ON i.kind = 1 AND s.id = i.item_id"
                                 " ORDER BY i.added DESC, i.last_id DESC LIMIT ?");

const QString kCountSql = kShelfItems + QStringLiteral("SELECT COUNT(*) FROM items");

// Common filter of playable files.
#define MAKARA_PLAYABLE "presence = 'present' AND is_extra = 0"

const QString kMovieFileSql =
    QStringLiteral("SELECT id, folder_id, rel_path FROM media_files WHERE movie_id = ? AND match_state = 'matched' "
                   "AND " MAKARA_PLAYABLE " ORDER BY COALESCE(size_bytes, 0) DESC, id LIMIT 1");
const QString kSeriesFileSql =
    QStringLiteral("SELECT f.id, f.folder_id, f.rel_path FROM media_files f JOIN episodes e ON e.id = f.episode_id"
                   " WHERE e.series_id = ? AND f.match_state = 'matched' AND f.presence = 'present' AND f.is_extra = 0"
                   " ORDER BY (e.season = 0), e.season, e.episode, f.id LIMIT 1");
const QString kPendingMovieFileSql = QStringLiteral(
    "SELECT id, folder_id, rel_path FROM media_files WHERE match_state = 'pending' AND parsed_kind = 'movie'"
    " AND parsed_title IS ? AND parsed_year IS ? AND " MAKARA_PLAYABLE
    " ORDER BY COALESCE(size_bytes, 0) DESC, id LIMIT 1");
const QString kPendingSeriesFileSql = QStringLiteral(
    "SELECT id, folder_id, rel_path FROM media_files WHERE match_state = 'pending' AND parsed_kind = 'episode'"
    " AND series_group_key IS ? AND " MAKARA_PLAYABLE
    " ORDER BY (COALESCE(parsed_season, 1) = 0), parsed_season, parsed_episode, id LIMIT 1");

#undef MAKARA_PLAYABLE

ShelfItem readItem(const QSqlQuery &query)
{
    using SqlValues::optionalInt;
    using SqlValues::text;
    ShelfItem item;
    const int kind = query.value(0).toInt();
    item.addedAt = query.value(5).toLongLong();
    switch (kind) {
    case kMatchedMovie:
        item.kind = ShelfItem::Kind::Movie;
        item.itemId = query.value(1).toLongLong();
        item.title = text(query.value(6));
        item.year = optionalInt(query.value(7));
        item.overview = text(query.value(8));
        item.posterFile = text(query.value(9));
        item.backdropFile = text(query.value(10));
        break;
    case kMatchedSeries:
        item.kind = ShelfItem::Kind::Series;
        item.itemId = query.value(1).toLongLong();
        item.title = text(query.value(11));
        item.year = optionalInt(query.value(12));
        item.overview = text(query.value(13));
        item.posterFile = text(query.value(14));
        item.backdropFile = text(query.value(15));
        break;
    case kPendingMovie:
    case kPendingSeries:
    default:
        item.kind = kind == kPendingSeries ? ShelfItem::Kind::Series : ShelfItem::Kind::Movie;
        item.pending = true;
        item.groupKey = kind == kPendingSeries ? text(query.value(2)) : QString();
        item.title = text(query.value(3));
        item.year = optionalInt(query.value(4));
        break;
    }
    return item;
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

std::expected<std::optional<PlayableFile>, Error> LibraryQueries::firstPlayable(const ShelfItem &item) const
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
    if (!query->next()) {
        return std::optional<PlayableFile>();
    }
    return std::optional<PlayableFile>(PlayableFile{.fileId = query->value(0).toLongLong(),
                                                    .folderId = query->value(1).toLongLong(),
                                                    .relPath = query->value(2).toString()});
}
