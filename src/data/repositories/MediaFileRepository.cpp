// SPDX-License-Identifier: GPL-3.0-or-later
#include "MediaFileRepository.h"

#include "Clock.h"
#include "Database.h"
#include "SqlValues.h"

#include <QSqlQuery>
#include <QVariant>

using namespace Qt::StringLiterals;

namespace {

// True when a scan parsed the file differently than before (SET expressions of an upsert see the old row values).
#define MAKARA_PARSE_CHANGED                                                                                           \
    "(manual_match = 0 AND (parsed_kind IS NOT excluded.parsed_kind OR parsed_title IS NOT excluded.parsed_title "     \
    "OR parsed_year IS NOT excluded.parsed_year OR parsed_season IS NOT excluded.parsed_season "                       \
    "OR parsed_episode IS NOT excluded.parsed_episode OR series_group_key IS NOT excluded.series_group_key "           \
    "OR parsed_season_assumed IS NOT excluded.parsed_season_assumed OR is_extra IS NOT excluded.is_extra))"

const QString kUpsertSql = QStringLiteral(
    "INSERT INTO media_files (folder_id, rel_path, size_bytes, mtime, added_at, presence, parsed_kind, parsed_title, "
    "parsed_year, parsed_season, parsed_episode, series_group_key, parsed_season_assumed, is_extra, match_state, "
    "unmatched_reason) "
    "VALUES (?, ?, ?, ?, ?, 'present', ?, ?, ?, ?, ?, ?, ?, ?, ?, ?) "
    "ON CONFLICT (folder_id, rel_path) DO UPDATE SET "
    "size_bytes = excluded.size_bytes, mtime = excluded.mtime, presence = 'present', "
    "match_state = CASE WHEN " MAKARA_PARSE_CHANGED " THEN excluded.match_state ELSE match_state END, "
    "unmatched_reason = CASE WHEN " MAKARA_PARSE_CHANGED " THEN excluded.unmatched_reason ELSE unmatched_reason END, "
    "movie_id = CASE WHEN " MAKARA_PARSE_CHANGED " THEN NULL ELSE movie_id END, "
    "episode_id = CASE WHEN " MAKARA_PARSE_CHANGED " THEN NULL ELSE episode_id END, "
    "parsed_kind = excluded.parsed_kind, parsed_title = excluded.parsed_title, parsed_year = excluded.parsed_year, "
    "parsed_season = excluded.parsed_season, parsed_episode = excluded.parsed_episode, "
    "series_group_key = excluded.series_group_key, parsed_season_assumed = excluded.parsed_season_assumed, "
    "is_extra = CASE WHEN manual_match = 1 THEN is_extra ELSE excluded.is_extra END "
    "RETURNING id");

#undef MAKARA_PARSE_CHANGED

const QString kSelectColumns =
    u"SELECT id, folder_id, rel_path, size_bytes, mtime, added_at, presence, parsed_kind, parsed_title, parsed_year, "
    u"parsed_season, parsed_episode, series_group_key, match_state, unmatched_reason, manual_match, movie_id, "
    u"episode_id, parsed_season_assumed, is_extra FROM media_files "_s;

QString kindName(ParsedKind kind)
{
    switch (kind) {
    case ParsedKind::Movie:
        return u"movie"_s;
    case ParsedKind::Episode:
        return u"episode"_s;
    case ParsedKind::Unknown:
        break;
    }
    return u"unknown"_s;
}

QString stateName(MatchState state)
{
    switch (state) {
    case MatchState::Matched:
        return u"matched"_s;
    case MatchState::Unmatched:
        return u"unmatched"_s;
    case MatchState::Pending:
        break;
    }
    return u"pending"_s;
}

MatchState stateFromName(const QString &name)
{
    if (name == u"matched"_s) {
        return MatchState::Matched;
    }
    return name == u"unmatched"_s ? MatchState::Unmatched : MatchState::Pending;
}

QVariant reasonValue(UnmatchedReason reason)
{
    switch (reason) {
    case UnmatchedReason::ParseFailed:
        return u"parse_failed"_s;
    case UnmatchedReason::NoResult:
        return u"no_result"_s;
    case UnmatchedReason::Ambiguous:
        return u"ambiguous"_s;
    case UnmatchedReason::None:
        break;
    }
    return {};
}

MediaFileRecord readFile(const QSqlQuery &query)
{
    return MediaFileRecord{
        .id = query.value(0).toLongLong(),
        .folderId = query.value(1).toLongLong(),
        .relPath = query.value(2).toString(),
        .sizeBytes = SqlValues::optionalInt64(query.value(3)),
        .mtime = SqlValues::optionalInt64(query.value(4)),
        .addedAt = query.value(5).toLongLong(),
        .presence = query.value(6).toString() == u"missing"_s ? FilePresence::Missing : FilePresence::Present,
        .parsedKind = MediaFileRepository::kindFromName(query.value(7).toString()),
        .parsedTitle = SqlValues::text(query.value(8)),
        .parsedYear = SqlValues::optionalInt(query.value(9)),
        .parsedSeason = SqlValues::optionalInt(query.value(10)),
        .parsedEpisode = SqlValues::optionalInt(query.value(11)),
        .seriesGroupKey = SqlValues::text(query.value(12)),
        .parsedSeasonAssumed = query.value(18).toInt() != 0,
        .isExtra = query.value(19).toInt() != 0,
        .matchState = stateFromName(query.value(13).toString()),
        .unmatchedReason = MediaFileRepository::reasonFromName(SqlValues::text(query.value(14))),
        .manualMatch = query.value(15).toInt() != 0,
        .movieId = SqlValues::optionalInt64(query.value(16)),
        .episodeId = SqlValues::optionalInt64(query.value(17)),
    };
}

std::expected<std::optional<MediaFileRecord>, Error> readOne(QSqlQuery &query)
{
    if (auto done = Database::exec(query); !done) {
        return std::unexpected(done.error());
    }
    if (!query.next()) {
        return std::optional<MediaFileRecord>();
    }
    return readFile(query);
}

} // namespace

ParsedKind MediaFileRepository::kindFromName(const QString &name)
{
    if (name == u"movie"_s) {
        return ParsedKind::Movie;
    }
    return name == u"episode"_s ? ParsedKind::Episode : ParsedKind::Unknown;
}

UnmatchedReason MediaFileRepository::reasonFromName(const QString &name)
{
    if (name == u"parse_failed"_s) {
        return UnmatchedReason::ParseFailed;
    }
    if (name == u"no_result"_s) {
        return UnmatchedReason::NoResult;
    }
    return name == u"ambiguous"_s ? UnmatchedReason::Ambiguous : UnmatchedReason::None;
}

MediaFileRepository::MediaFileRepository(Database &database, const Clock &clock)
    : m_database(database)
    , m_clock(clock)
{}

std::expected<QList<qint64>, Error> MediaFileRepository::upsertBatch(qint64 folderId, const QList<ScannedFile> &files)
{
    QList<qint64> ids;
    ids.reserve(files.size());
    auto written = m_database.transaction([&]() -> std::expected<void, Error> {
        auto query = m_database.prepare(kUpsertSql);
        if (!query) {
            return std::unexpected(query.error());
        }
        const qint64 now = m_clock.nowSecs();
        for (const ScannedFile &file : files) {
            if (file.relPath.isEmpty()) {
                return std::unexpected(Error{.code = ErrorCode::InvalidArgument, .detail = u"empty relative path"_s});
            }
            query->bindValue(0, folderId);
            query->bindValue(1, file.relPath);
            query->bindValue(2, SqlValues::bindOptional(file.sizeBytes));
            query->bindValue(3, SqlValues::bindOptional(file.mtime));
            query->bindValue(4, now);
            query->bindValue(5, kindName(file.parsedKind));
            query->bindValue(6, SqlValues::bindText(file.parsedTitle));
            query->bindValue(7, SqlValues::bindOptional(file.parsedYear));
            query->bindValue(8, SqlValues::bindOptional(file.parsedSeason));
            query->bindValue(9, SqlValues::bindOptional(file.parsedEpisode));
            query->bindValue(10, SqlValues::bindText(file.seriesGroupKey));
            query->bindValue(11, file.parsedSeasonAssumed ? 1 : 0);
            query->bindValue(12, file.isExtra ? 1 : 0);
            // Initial state: a file the parser could not read (extras included) goes straight to Unmatched (US-019).
            const bool parsed = file.parsedKind != ParsedKind::Unknown;
            query->bindValue(13, stateName(parsed ? MatchState::Pending : MatchState::Unmatched));
            query->bindValue(14, parsed ? QVariant() : reasonValue(UnmatchedReason::ParseFailed));
            if (auto done = Database::exec(*query); !done) {
                return std::unexpected(done.error());
            }
            if (!query->next()) {
                return std::unexpected(Error{.code = ErrorCode::DatabaseQueryFailed,
                                             .detail = u"upsert returned no id for "_s + file.relPath});
            }
            ids.append(query->value(0).toLongLong());
            query->finish();
        }
        return {};
    });
    if (!written) {
        return std::unexpected(written.error());
    }
    return ids;
}

std::expected<void, Error> MediaFileRepository::setPresence(const QList<qint64> &fileIds, FilePresence presence)
{
    return m_database.transaction([&]() -> std::expected<void, Error> {
        auto query = m_database.prepare(u"UPDATE media_files SET presence = ? WHERE id = ?"_s);
        if (!query) {
            return std::unexpected(query.error());
        }
        const QString value = presence == FilePresence::Missing ? u"missing"_s : u"present"_s;
        for (const qint64 id : fileIds) {
            query->bindValue(0, value);
            query->bindValue(1, id);
            if (auto done = Database::exec(*query); !done) {
                return std::unexpected(done.error());
            }
        }
        return {};
    });
}

std::expected<QList<MediaFileRecord>, Error> MediaFileRepository::listMissing(qint64 folderId) const
{
    return list(u"WHERE folder_id = ? AND presence = 'missing' ORDER BY rel_path"_s, {folderId});
}

std::expected<int, Error> MediaFileRepository::countMissing(qint64 folderId) const
{
    auto query = m_database.prepare(u"SELECT COUNT(*) FROM media_files WHERE folder_id = ? AND presence = 'missing'"_s);
    if (!query) {
        return std::unexpected(query.error());
    }
    query->addBindValue(folderId);
    if (auto done = Database::exec(*query); !done) {
        return std::unexpected(done.error());
    }
    return query->next() ? query->value(0).toInt() : 0;
}

std::expected<void, Error> MediaFileRepository::remove(const QList<qint64> &fileIds)
{
    return m_database.transaction([&]() -> std::expected<void, Error> {
        auto query = m_database.prepare(u"DELETE FROM media_files WHERE id = ?"_s);
        if (!query) {
            return std::unexpected(query.error());
        }
        for (const qint64 id : fileIds) {
            query->bindValue(0, id);
            if (auto done = Database::exec(*query); !done) {
                return std::unexpected(done.error());
            }
        }
        return {};
    });
}

std::expected<void, Error> MediaFileRepository::setMatch(qint64 fileId, const MatchUpdate &match)
{
    auto query = m_database.prepare(u"UPDATE media_files SET match_state = ?, unmatched_reason = ?, movie_id = ?, "
                                    u"episode_id = ?, manual_match = ?, "
                                    u"is_extra = CASE WHEN ? THEN 0 ELSE is_extra END WHERE id = ?"_s);
    if (!query) {
        return std::unexpected(query.error());
    }
    query->addBindValue(stateName(match.state));
    query->addBindValue(match.state == MatchState::Unmatched ? reasonValue(match.reason) : QVariant());
    query->addBindValue(SqlValues::bindOptional(match.movieId));
    query->addBindValue(SqlValues::bindOptional(match.episodeId));
    query->addBindValue(match.manual ? 1 : 0);
    query->addBindValue(match.manual ? 1 : 0);
    query->addBindValue(fileId);
    if (auto done = Database::exec(*query); !done) {
        return std::unexpected(done.error());
    }
    if (query->numRowsAffected() == 0) {
        return std::unexpected(
            Error{.code = ErrorCode::NotFound, .detail = u"no media file with id "_s + QString::number(fileId)});
    }
    return {};
}

std::expected<bool, Error> MediaFileRepository::setAutoMatch(qint64 fileId, const MatchUpdate &match)
{
    auto query = m_database.prepare(u"UPDATE media_files SET match_state = ?, unmatched_reason = ?, movie_id = ?, "
                                    u"episode_id = ? WHERE id = ? AND manual_match = 0"_s);
    if (!query) {
        return std::unexpected(query.error());
    }
    query->addBindValue(stateName(match.state));
    query->addBindValue(match.state == MatchState::Unmatched ? reasonValue(match.reason) : QVariant());
    query->addBindValue(SqlValues::bindOptional(match.movieId));
    query->addBindValue(SqlValues::bindOptional(match.episodeId));
    query->addBindValue(fileId);
    if (auto done = Database::exec(*query); !done) {
        return std::unexpected(done.error());
    }
    return query->numRowsAffected() > 0;
}

std::expected<QList<MediaFileRecord>, Error> MediaFileRepository::list(const QString &where,
                                                                       const QVariantList &values) const
{
    auto query = m_database.prepare(kSelectColumns + where);
    if (!query) {
        return std::unexpected(query.error());
    }
    for (const QVariant &value : values) {
        query->addBindValue(value);
    }
    if (auto done = Database::exec(*query); !done) {
        return std::unexpected(done.error());
    }
    QList<MediaFileRecord> files;
    while (query->next()) {
        files.append(readFile(*query));
    }
    return files;
}

std::expected<QList<MediaFileRecord>, Error> MediaFileRepository::listPending() const
{
    return list(u"WHERE match_state = 'pending' AND manual_match = 0 AND is_extra = 0 ORDER BY id"_s, {});
}

std::expected<QList<MediaFileRecord>, Error> MediaFileRepository::listByFolder(qint64 folderId) const
{
    return list(u"WHERE folder_id = ? ORDER BY rel_path"_s, {folderId});
}

std::expected<QList<MediaFileRecord>, Error> MediaFileRepository::listByGroup(qint64 folderId,
                                                                              const QString &seriesGroupKey) const
{
    return list(u"WHERE folder_id = ? AND series_group_key = ? AND parsed_kind = 'episode' ORDER BY rel_path"_s,
                {folderId, seriesGroupKey});
}

std::expected<QList<MediaFileRecord>, Error> MediaFileRepository::listByMovie(qint64 movieId) const
{
    return list(u"WHERE movie_id = ? ORDER BY id"_s, {movieId});
}

std::expected<QList<MediaFileRecord>, Error> MediaFileRepository::listBySeries(qint64 seriesId) const
{
    return list(u"WHERE episode_id IN (SELECT id FROM episodes WHERE series_id = ?) ORDER BY id"_s, {seriesId});
}

std::expected<int, Error> MediaFileRepository::countByFolder(qint64 folderId) const
{
    auto query = m_database.prepare(u"SELECT COUNT(*) FROM media_files WHERE folder_id = ?"_s);
    if (!query) {
        return std::unexpected(query.error());
    }
    query->addBindValue(folderId);
    if (auto done = Database::exec(*query); !done) {
        return std::unexpected(done.error());
    }
    return query->next() ? query->value(0).toInt() : 0;
}

std::expected<std::optional<MediaFileRecord>, Error> MediaFileRepository::find(qint64 fileId) const
{
    auto query = m_database.prepare(kSelectColumns + u"WHERE id = ?"_s);
    if (!query) {
        return std::unexpected(query.error());
    }
    query->addBindValue(fileId);
    return readOne(*query);
}

std::expected<std::optional<MediaFileRecord>, Error> MediaFileRepository::findByPath(qint64 folderId,
                                                                                     const QString &relPath) const
{
    auto query = m_database.prepare(kSelectColumns + u"WHERE folder_id = ? AND rel_path = ?"_s);
    if (!query) {
        return std::unexpected(query.error());
    }
    query->addBindValue(folderId);
    query->addBindValue(relPath);
    return readOne(*query);
}
