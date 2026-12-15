// SPDX-License-Identifier: GPL-3.0-or-later
#include "PlaybackStateRepository.h"

#include "Clock.h"
#include "Database.h"
#include "SqlValues.h"

#include <QSqlQuery>

using namespace Qt::StringLiterals;

PlaybackStateRepository::PlaybackStateRepository(Database &database, const Clock &clock)
    : m_database(database)
    , m_clock(clock)
{}

std::expected<std::optional<PlaybackState>, Error> PlaybackStateRepository::get(qint64 fileId) const
{
    auto query = m_database.prepare(
        u"SELECT file_id, position_s, duration_s, watched, watched_at, last_played_at, audio_track, subtitle_track, "
        u"sub_delay_ms, hidden_from_continue FROM playback_state WHERE file_id = ?"_s);
    if (!query) {
        return std::unexpected(query.error());
    }
    query->addBindValue(fileId);
    if (auto done = Database::exec(*query); !done) {
        return std::unexpected(done.error());
    }
    if (!query->next()) {
        return std::optional<PlaybackState>();
    }
    return PlaybackState{
        .fileId = query->value(0).toLongLong(),
        .positionS = SqlValues::optionalDouble(query->value(1)),
        .durationS = SqlValues::optionalDouble(query->value(2)),
        .watched = query->value(3).toInt() != 0,
        .watchedAt = SqlValues::optionalInt64(query->value(4)),
        .lastPlayedAt = SqlValues::optionalInt64(query->value(5)),
        .audioTrack = SqlValues::text(query->value(6)),
        .subtitleTrack = SqlValues::text(query->value(7)),
        .subDelayMs = query->value(8).toInt(),
        .hiddenFromContinue = query->value(9).toInt() != 0,
    };
}

std::expected<void, Error> PlaybackStateRepository::savePosition(qint64 fileId, double positionS,
                                                                 std::optional<double> durationS)
{
    return write(u"INSERT INTO playback_state (file_id, position_s, duration_s, last_played_at) VALUES (?, ?, ?, ?) "
                 u"ON CONFLICT (file_id) DO UPDATE SET position_s = excluded.position_s, "
                 u"duration_s = excluded.duration_s, last_played_at = excluded.last_played_at"_s,
                 fileId, {positionS, SqlValues::bindOptional(durationS), m_clock.nowSecs()});
}

std::expected<void, Error> PlaybackStateRepository::finish(qint64 fileId, double durationS)
{
    const qint64 now = m_clock.nowSecs();
    return write(u"INSERT INTO playback_state (file_id, position_s, duration_s, watched, watched_at, last_played_at) "
                 u"VALUES (?, NULL, ?, 1, ?, ?) ON CONFLICT (file_id) DO UPDATE SET position_s = NULL, "
                 u"duration_s = excluded.duration_s, watched = 1, watched_at = excluded.watched_at, "
                 u"last_played_at = excluded.last_played_at"_s,
                 fileId, {durationS, now, now});
}

std::expected<void, Error> PlaybackStateRepository::clearPosition(qint64 fileId)
{
    return write(u"INSERT INTO playback_state (file_id, position_s) VALUES (?, NULL) "
                 u"ON CONFLICT (file_id) DO UPDATE SET position_s = NULL"_s,
                 fileId, {});
}

std::expected<void, Error> PlaybackStateRepository::setWatched(qint64 fileId, bool watched)
{
    return write(u"INSERT INTO playback_state (file_id, watched, watched_at) VALUES (?, ?, ?) "
                 u"ON CONFLICT (file_id) DO UPDATE SET watched = excluded.watched, watched_at = excluded.watched_at"_s,
                 fileId, {watched ? 1 : 0, watched ? QVariant(m_clock.nowSecs()) : QVariant()});
}

std::expected<void, Error> PlaybackStateRepository::setTracks(qint64 fileId, const QString &audioTrack,
                                                              const QString &subtitleTrack)
{
    return write(u"INSERT INTO playback_state (file_id, audio_track, subtitle_track) VALUES (?, ?, ?) "
                 u"ON CONFLICT (file_id) DO UPDATE SET audio_track = excluded.audio_track, "
                 u"subtitle_track = excluded.subtitle_track"_s,
                 fileId, {SqlValues::bindText(audioTrack), SqlValues::bindText(subtitleTrack)});
}

std::expected<void, Error> PlaybackStateRepository::setSubDelay(qint64 fileId, int subDelayMs)
{
    return write(u"INSERT INTO playback_state (file_id, sub_delay_ms) VALUES (?, ?) "
                 u"ON CONFLICT (file_id) DO UPDATE SET sub_delay_ms = excluded.sub_delay_ms"_s,
                 fileId, {subDelayMs});
}

std::expected<void, Error> PlaybackStateRepository::setHiddenFromContinue(qint64 fileId, bool hidden)
{
    return write(u"INSERT INTO playback_state (file_id, hidden_from_continue) VALUES (?, ?) "
                 u"ON CONFLICT (file_id) DO UPDATE SET hidden_from_continue = excluded.hidden_from_continue"_s,
                 fileId, {hidden ? 1 : 0});
}

std::expected<void, Error> PlaybackStateRepository::setSeriesHiddenFromContinue(qint64 seriesId, bool hidden)
{
    auto query = hidden ? m_database.prepare(u"INSERT INTO series_continue_hidden (series_id, hidden_at) VALUES (?, ?) "
                                             u"ON CONFLICT (series_id) DO UPDATE SET hidden_at = excluded.hidden_at"_s)
                        : m_database.prepare(u"DELETE FROM series_continue_hidden WHERE series_id = ?"_s);
    if (!query) {
        return std::unexpected(query.error());
    }
    query->addBindValue(seriesId);
    if (hidden) {
        query->addBindValue(m_clock.nowSecs());
    }
    return Database::exec(*query);
}

std::expected<bool, Error> PlaybackStateRepository::isSeriesHiddenFromContinue(qint64 seriesId) const
{
    auto query = m_database.prepare(u"SELECT 1 FROM series_continue_hidden WHERE series_id = ?"_s);
    if (!query) {
        return std::unexpected(query.error());
    }
    query->addBindValue(seriesId);
    if (auto done = Database::exec(*query); !done) {
        return std::unexpected(done.error());
    }
    return query->next();
}

std::expected<void, Error> PlaybackStateRepository::write(const QString &sql, qint64 fileId, const QVariantList &values)
{
    auto query = m_database.prepare(sql);
    if (!query) {
        return std::unexpected(query.error());
    }
    query->addBindValue(fileId);
    for (const QVariant &value : values) {
        query->addBindValue(value);
    }
    return Database::exec(*query);
}
