// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "Error.h"

#include <QList>
#include <QString>
#include <QVariant>

#include <expected>
#include <optional>

class Clock;
class Database;

// How a library folder is recognised (ADR-006): by file system UUID + path inside it, or by absolute path.
enum class FolderIdentityMode { Uuid, Path };

struct FolderRecord
{
    qint64 id = 0;
    FolderIdentityMode identityMode = FolderIdentityMode::Path;
    QString volumeUuid;      // Uuid mode only
    QString relPath;         // Uuid: relative to the file system root ("/Filmler"); Path: absolute path
    QString lastAbsPath;     // last resolved full path
    QString previousAbsPath; // previous path if it changed (null otherwise)
    qint64 addedAt = 0;
    std::optional<qint64> lastScanAt;
    int parserVersion = 0; // kMediaNameParserVersion of the last completed scan (0: none, or before T-051)
};

struct NewFolder
{
    FolderIdentityMode identityMode = FolderIdentityMode::Path;
    QString volumeUuid;
    QString relPath;
    QString absPath;
};

// Last known information about a disk (volumes table; display name of offline folders).
struct VolumeRecord
{
    QString uuid;
    QString label;
    QString lastMountPoint;
    std::optional<qint64> lastSeenAt;
};

// library_folders and volumes. Removing a folder deletes its media files, playback state and external subtitle rows
// through ON DELETE CASCADE (the subtitles/<file_id>/ directories are FolderService's job); call
// MetadataRepository::pruneOrphans() afterwards. Main thread only, like Database.
class FolderRepository
{
public:
    FolderRepository(Database &database, const Clock &clock);

    // ConstraintViolation if the same folder (mode + uuid + relPath, or the same absolute path) already exists.
    [[nodiscard]] std::expected<FolderRecord, Error> add(const NewFolder &folder);
    [[nodiscard]] std::expected<QList<FolderRecord>, Error> list() const; // ordered by id
    [[nodiscard]] std::expected<std::optional<FolderRecord>, Error> find(qint64 id) const;
    [[nodiscard]] std::expected<std::optional<FolderRecord>, Error>
    findByIdentity(FolderIdentityMode mode, const QString &volumeUuid, const QString &relPath) const;
    // NotFound if there is no such folder.
    [[nodiscard]] std::expected<void, Error> remove(qint64 id);

    // Records a newly resolved path. If it differs from last_abs_path, the old one becomes previous_abs_path.
    // Returns true if the path changed.
    [[nodiscard]] std::expected<bool, Error> updatePath(qint64 id, const QString &absPath);
    // Sets (or with a null string clears) previous_abs_path, e.g. once the "moved" notice was acknowledged.
    [[nodiscard]] std::expected<void, Error> setPreviousPath(qint64 id, const QString &previousAbsPath);
    // last_scan_at = now and parser_version = `parserVersion` (the parser the completed scan used).
    [[nodiscard]] std::expected<void, Error> markScanned(qint64 id, int parserVersion);

    // Inserts or updates the disk; last_seen_at = now.
    [[nodiscard]] std::expected<void, Error> upsertVolume(const QString &uuid, const QString &label,
                                                          const QString &mountPoint);
    [[nodiscard]] std::expected<std::optional<VolumeRecord>, Error> volume(const QString &uuid) const;

private:
    [[nodiscard]] std::expected<void, Error> updateOne(const QString &sql, qint64 id, const QVariant &value);

    Database &m_database;
    const Clock &m_clock;
};
