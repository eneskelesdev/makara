// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "Error.h"

#include <QList>
#include <QString>

#include <expected>
#include <optional>

class Clock;
class Database;

enum class FilePresence { Present, Missing }; // US-030
enum class ParsedKind { Movie, Episode, Unknown };
enum class MatchState { Pending, Matched, Unmatched };
enum class UnmatchedReason { None, ParseFailed, NoResult, Ambiguous };

struct MediaFileRecord
{
    qint64 id = 0;
    qint64 folderId = 0;
    QString relPath;
    std::optional<qint64> sizeBytes;
    std::optional<qint64> mtime;
    qint64 addedAt = 0;
    FilePresence presence = FilePresence::Present;
    ParsedKind parsedKind = ParsedKind::Unknown;
    QString parsedTitle;
    std::optional<int> parsedYear;
    std::optional<int> parsedSeason;
    std::optional<int> parsedEpisode;
    QString seriesGroupKey;
    bool parsedSeasonAssumed = false; // episodes: season 1 was assumed (ParsedMedia::seasonAssumed)
    bool isExtra = false;             // bonus material (trailer, ...): unmatched, never matched automatically
    MatchState matchState = MatchState::Pending;
    UnmatchedReason unmatchedReason = UnmatchedReason::None;
    bool manualMatch = false;
    std::optional<qint64> movieId;
    std::optional<qint64> episodeId;

    friend bool operator==(const MediaFileRecord &, const MediaFileRecord &) = default;
};

// One file found by a scan (value type produced on a worker thread, written on the main thread).
struct ScannedFile
{
    QString relPath;
    std::optional<qint64> sizeBytes;
    std::optional<qint64> mtime;
    ParsedKind parsedKind = ParsedKind::Unknown;
    QString parsedTitle;
    std::optional<int> parsedYear;
    std::optional<int> parsedSeason;
    std::optional<int> parsedEpisode;
    QString seriesGroupKey;
    bool parsedSeasonAssumed = false;
    bool isExtra = false;
};

struct MatchUpdate
{
    MatchState state = MatchState::Pending;
    UnmatchedReason reason = UnmatchedReason::None; // only meaningful for Unmatched
    std::optional<qint64> movieId;
    std::optional<qint64> episodeId;
    bool manual = false;
};

// media_files, keyed by (folder_id, rel_path). Main thread only.
class MediaFileRepository
{
public:
    MediaFileRepository(Database &database, const Clock &clock);

    // Inserts or updates all files of one folder in a single transaction (all or nothing). New rows get added_at = now
    // and their initial match state from the parse: ParsedKind::Unknown (also every extra) -> unmatched /
    // parse_failed, otherwise pending. Existing rows keep id, added_at and match; size, mtime and the parsed fields
    // are updated and presence becomes present. If the parsed fields (kind, title, year, season, episode, series group
    // key, season-assumed, extra) changed and the match was not made by hand, the match is reset to that initial state
    // (movie/episode cleared). Returns the row ids in input order.
    [[nodiscard]] std::expected<QList<qint64>, Error> upsertBatch(qint64 folderId, const QList<ScannedFile> &files);

    // Sets presence of the given rows (one transaction). Callers decide when a file may be marked missing: only for
    // folders that are Online (US-021, US-030, US-033).
    [[nodiscard]] std::expected<void, Error> setPresence(const QList<qint64> &fileIds, FilePresence presence);
    // NotFound if there is no such file.
    [[nodiscard]] std::expected<void, Error> setMatch(qint64 fileId, const MatchUpdate &match);

    [[nodiscard]] std::expected<QList<MediaFileRecord>, Error> listByFolder(qint64 folderId) const; // by rel_path
    // Number of rows of the folder (present and missing).
    [[nodiscard]] std::expected<int, Error> countByFolder(qint64 folderId) const;
    [[nodiscard]] std::expected<std::optional<MediaFileRecord>, Error> find(qint64 fileId) const;
    [[nodiscard]] std::expected<std::optional<MediaFileRecord>, Error> findByPath(qint64 folderId,
                                                                                  const QString &relPath) const;

private:
    Database &m_database;
    const Clock &m_clock;
};
