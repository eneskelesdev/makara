// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "Error.h"

#include <QList>
#include <QString>
#include <QVariantList>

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

    // Column values of parsed_kind / unmatched_reason.
    [[nodiscard]] static ParsedKind kindFromName(const QString &name);
    [[nodiscard]] static UnmatchedReason reasonFromName(const QString &name);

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
    // Files of the folder marked missing (US-030), by rel_path.
    [[nodiscard]] std::expected<QList<MediaFileRecord>, Error> listMissing(qint64 folderId) const;
    [[nodiscard]] std::expected<int, Error> countMissing(qint64 folderId) const;
    // Deletes the rows with their playback state and subtitle rows (cascade); one transaction.
    [[nodiscard]] std::expected<void, Error> remove(const QList<qint64> &fileIds);
    // NotFound if there is no such file. Writes manual_match = match.manual, so it overwrites a manual match: only for
    // a match made by hand (T-030), which also makes an extra a library item. Automatic matching uses setAutoMatch().
    [[nodiscard]] std::expected<void, Error> setMatch(qint64 fileId, const MatchUpdate &match);
    // Automatic match result (T-015): like setMatch() with manual = false, but only if the row is not a manual match
    // (`WHERE manual_match = 0`; match.manual is ignored). Returns whether a row was changed (false: no such file, or
    // it was fixed by hand meanwhile).
    [[nodiscard]] std::expected<bool, Error> setAutoMatch(qint64 fileId, const MatchUpdate &match);
    // Rows waiting for automatic matching: match_state = 'pending', manual_match = 0, is_extra = 0 (any presence), by
    // id.
    [[nodiscard]] std::expected<QList<MediaFileRecord>, Error> listPending() const;

    // Episode files of one series group (US-020: same parsed series name and series root folder), by rel_path.
    [[nodiscard]] std::expected<QList<MediaFileRecord>, Error> listByGroup(qint64 folderId,
                                                                           const QString &seriesGroupKey) const;
    // Files matched to the movie / to an episode of the series, by id.
    [[nodiscard]] std::expected<QList<MediaFileRecord>, Error> listByMovie(qint64 movieId) const;
    [[nodiscard]] std::expected<QList<MediaFileRecord>, Error> listBySeries(qint64 seriesId) const;
    [[nodiscard]] std::expected<QList<MediaFileRecord>, Error> listByFolder(qint64 folderId) const; // by rel_path
    // Number of rows of the folder (present and missing).
    [[nodiscard]] std::expected<int, Error> countByFolder(qint64 folderId) const;
    [[nodiscard]] std::expected<std::optional<MediaFileRecord>, Error> find(qint64 fileId) const;
    [[nodiscard]] std::expected<std::optional<MediaFileRecord>, Error> findByPath(qint64 folderId,
                                                                                  const QString &relPath) const;

private:
    // Rows of `SELECT ... FROM media_files <where>` with `values` bound in order.
    [[nodiscard]] std::expected<QList<MediaFileRecord>, Error> list(const QString &where,
                                                                    const QVariantList &values) const;

    Database &m_database;
    const Clock &m_clock;
};
