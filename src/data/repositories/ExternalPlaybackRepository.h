// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "Error.h"
#include "repositories/PlaybackStateRepository.h"

#include <QString>
#include <QVariantList>

#include <expected>
#include <optional>

class Clock;
class Database;

// Playback memory of video files that are not in the library (external_playback_state, US-032), keyed by their absolute
// path. The same writes as PlaybackStateRepository, without watched marks: finish() only forgets the position.
//
// The player knows every file by one number (PlayerController::fileId): a library file by its media_files.id, an
// external one by -id of its row here (playerFileId), 0 if nothing is remembered. Main thread only.
class ExternalPlaybackRepository
{
public:
    ExternalPlaybackRepository(Database &database, const Clock &clock);

    [[nodiscard]] static qint64 playerFileId(qint64 id) { return -id; }
    [[nodiscard]] static bool isExternal(qint64 playerFileId) { return playerFileId < 0; }

    // The row of the file at this path, created if it has none.
    [[nodiscard]] std::expected<qint64, Error> idFor(const QString &path);
    // `fileId` of the result is `id`. nullopt: no such row.
    [[nodiscard]] std::expected<std::optional<PlaybackState>, Error> get(qint64 id) const;
    [[nodiscard]] std::expected<void, Error> savePosition(qint64 id, double positionS, std::optional<double> durationS);
    [[nodiscard]] std::expected<void, Error> finish(qint64 id, double durationS);
    [[nodiscard]] std::expected<void, Error> setTracks(qint64 id, const QString &audioTrack,
                                                       const QString &subtitleTrack);
    [[nodiscard]] std::expected<void, Error> setSubDelay(qint64 id, int subDelayMs);

private:
    [[nodiscard]] std::expected<void, Error> update(const QString &assignments, const QVariantList &values, qint64 id);

    Database &m_database;
    const Clock &m_clock;
};
