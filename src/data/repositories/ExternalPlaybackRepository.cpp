// SPDX-License-Identifier: GPL-3.0-or-later
#include "ExternalPlaybackRepository.h"

#include "Clock.h"
#include "Database.h"
#include "SqlValues.h"

#include <QSqlQuery>

using namespace Qt::StringLiterals;

ExternalPlaybackRepository::ExternalPlaybackRepository(Database &database, const Clock &clock)
    : m_database(database)
    , m_clock(clock)
{}

std::expected<qint64, Error> ExternalPlaybackRepository::idFor(const QString &path)
{
    if (path.isEmpty()) {
        return std::unexpected(Error{.code = ErrorCode::InvalidArgument, .detail = u"empty path"_s});
    }
    auto insert =
        m_database.prepare(u"INSERT INTO external_playback_state (path) VALUES (?) ON CONFLICT (path) DO NOTHING"_s);
    if (!insert) {
        return std::unexpected(insert.error());
    }
    insert->addBindValue(path);
    if (auto done = Database::exec(*insert); !done) {
        return std::unexpected(done.error());
    }
    auto query = m_database.prepare(u"SELECT id FROM external_playback_state WHERE path = ?"_s);
    if (!query) {
        return std::unexpected(query.error());
    }
    query->addBindValue(path);
    if (auto done = Database::exec(*query); !done) {
        return std::unexpected(done.error());
    }
    if (!query->next()) {
        return std::unexpected(Error{.code = ErrorCode::NotFound, .detail = u"no row for the file"_s});
    }
    return query->value(0).toLongLong();
}

std::expected<std::optional<PlaybackState>, Error> ExternalPlaybackRepository::get(qint64 id) const
{
    auto query = m_database.prepare(u"SELECT id, position_s, duration_s, last_played_at, audio_track, subtitle_track,"
                                    u" sub_delay_ms FROM external_playback_state WHERE id = ?"_s);
    if (!query) {
        return std::unexpected(query.error());
    }
    query->addBindValue(id);
    if (auto done = Database::exec(*query); !done) {
        return std::unexpected(done.error());
    }
    if (!query->next()) {
        return std::optional<PlaybackState>();
    }
    PlaybackState state;
    state.fileId = query->value(0).toLongLong();
    state.positionS = SqlValues::optionalDouble(query->value(1));
    state.durationS = SqlValues::optionalDouble(query->value(2));
    state.lastPlayedAt = SqlValues::optionalInt64(query->value(3));
    state.audioTrack = SqlValues::text(query->value(4));
    state.subtitleTrack = SqlValues::text(query->value(5));
    state.subDelayMs = query->value(6).toInt();
    return std::optional(state);
}

std::expected<void, Error> ExternalPlaybackRepository::savePosition(qint64 id, double positionS,
                                                                    std::optional<double> durationS)
{
    return update(u"position_s = ?, duration_s = ?, last_played_at = ?"_s,
                  {positionS, SqlValues::bindOptional(durationS), m_clock.nowSecs()}, id);
}

std::expected<void, Error> ExternalPlaybackRepository::finish(qint64 id, double durationS)
{
    return update(u"position_s = NULL, duration_s = ?, last_played_at = ?"_s, {durationS, m_clock.nowSecs()}, id);
}

std::expected<void, Error> ExternalPlaybackRepository::setTracks(qint64 id, const QString &audioTrack,
                                                                 const QString &subtitleTrack)
{
    return update(u"audio_track = ?, subtitle_track = ?"_s,
                  {SqlValues::bindText(audioTrack), SqlValues::bindText(subtitleTrack)}, id);
}

std::expected<void, Error> ExternalPlaybackRepository::setSubDelay(qint64 id, int subDelayMs)
{
    return update(u"sub_delay_ms = ?"_s, {subDelayMs}, id);
}

std::expected<void, Error> ExternalPlaybackRepository::update(const QString &assignments, const QVariantList &values,
                                                              qint64 id)
{
    auto query = m_database.prepare(u"UPDATE external_playback_state SET %1 WHERE id = ?"_s.arg(assignments));
    if (!query) {
        return std::unexpected(query.error());
    }
    for (const QVariant &value : values) {
        query->addBindValue(value);
    }
    query->addBindValue(id);
    return Database::exec(*query);
}
