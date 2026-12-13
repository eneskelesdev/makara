// SPDX-License-Identifier: GPL-3.0-or-later
#include "FolderRepository.h"

#include "Clock.h"
#include "Database.h"
#include "SqlValues.h"

#include <QSqlQuery>
#include <QVariant>

using namespace Qt::StringLiterals;

namespace {

const QString kSelectColumns = u"SELECT id, identity_mode, volume_uuid, rel_path, last_abs_path, previous_abs_path, "
                               u"added_at, last_scan_at, parser_version FROM library_folders "_s;

QString modeName(FolderIdentityMode mode)
{
    return mode == FolderIdentityMode::Uuid ? u"uuid"_s : u"path"_s;
}

FolderRecord readFolder(const QSqlQuery &query)
{
    return FolderRecord{
        .id = query.value(0).toLongLong(),
        .identityMode = query.value(1).toString() == u"uuid"_s ? FolderIdentityMode::Uuid : FolderIdentityMode::Path,
        .volumeUuid = SqlValues::text(query.value(2)),
        .relPath = query.value(3).toString(),
        .lastAbsPath = query.value(4).toString(),
        .previousAbsPath = SqlValues::text(query.value(5)),
        .addedAt = query.value(6).toLongLong(),
        .lastScanAt = SqlValues::optionalInt64(query.value(7)),
        .parserVersion = query.value(8).toInt(),
    };
}

Error notFound(qint64 id)
{
    return Error{.code = ErrorCode::NotFound, .detail = u"no library folder with id "_s + QString::number(id)};
}

} // namespace

FolderRepository::FolderRepository(Database &database, const Clock &clock)
    : m_database(database)
    , m_clock(clock)
{}

std::expected<FolderRecord, Error> FolderRepository::add(const NewFolder &folder)
{
    if (folder.relPath.isEmpty() || folder.absPath.isEmpty() ||
        (folder.identityMode == FolderIdentityMode::Uuid) == folder.volumeUuid.isEmpty()) {
        return std::unexpected(Error{.code = ErrorCode::InvalidArgument,
                                     .detail = u"folder needs relPath, absPath and a uuid exactly in uuid mode"_s});
    }
    auto query = m_database.prepare(u"INSERT INTO library_folders (identity_mode, volume_uuid, rel_path, "
                                    u"last_abs_path, added_at) VALUES (?, ?, ?, ?, ?)"_s);
    if (!query) {
        return std::unexpected(query.error());
    }
    const qint64 now = m_clock.nowSecs();
    query->addBindValue(modeName(folder.identityMode));
    query->addBindValue(SqlValues::bindText(folder.volumeUuid));
    query->addBindValue(folder.relPath);
    query->addBindValue(folder.absPath);
    query->addBindValue(now);
    if (auto done = Database::exec(*query); !done) {
        return std::unexpected(done.error());
    }
    return FolderRecord{
        .id = query->lastInsertId().toLongLong(),
        .identityMode = folder.identityMode,
        .volumeUuid = folder.volumeUuid.isEmpty() ? QString() : folder.volumeUuid,
        .relPath = folder.relPath,
        .lastAbsPath = folder.absPath,
        .previousAbsPath = {},
        .addedAt = now,
        .lastScanAt = std::nullopt,
        .parserVersion = 0,
    };
}

std::expected<QList<FolderRecord>, Error> FolderRepository::list() const
{
    auto query = m_database.prepare(kSelectColumns + u"ORDER BY id"_s);
    if (!query) {
        return std::unexpected(query.error());
    }
    if (auto done = Database::exec(*query); !done) {
        return std::unexpected(done.error());
    }
    QList<FolderRecord> folders;
    while (query->next()) {
        folders.append(readFolder(*query));
    }
    return folders;
}

std::expected<std::optional<FolderRecord>, Error> FolderRepository::find(qint64 id) const
{
    auto query = m_database.prepare(kSelectColumns + u"WHERE id = ?"_s);
    if (!query) {
        return std::unexpected(query.error());
    }
    query->addBindValue(id);
    if (auto done = Database::exec(*query); !done) {
        return std::unexpected(done.error());
    }
    if (!query->next()) {
        return std::optional<FolderRecord>();
    }
    return readFolder(*query);
}

std::expected<std::optional<FolderRecord>, Error>
FolderRepository::findByIdentity(FolderIdentityMode mode, const QString &volumeUuid, const QString &relPath) const
{
    // `IS` compares NULL volume_uuid (path mode) as equal.
    auto query =
        m_database.prepare(kSelectColumns + u"WHERE identity_mode = ? AND volume_uuid IS ? AND rel_path = ?"_s);
    if (!query) {
        return std::unexpected(query.error());
    }
    query->addBindValue(modeName(mode));
    query->addBindValue(SqlValues::bindText(volumeUuid));
    query->addBindValue(relPath);
    if (auto done = Database::exec(*query); !done) {
        return std::unexpected(done.error());
    }
    if (!query->next()) {
        return std::optional<FolderRecord>();
    }
    return readFolder(*query);
}

std::expected<void, Error> FolderRepository::remove(qint64 id)
{
    auto query = m_database.prepare(u"DELETE FROM library_folders WHERE id = ?"_s);
    if (!query) {
        return std::unexpected(query.error());
    }
    query->addBindValue(id);
    if (auto done = Database::exec(*query); !done) {
        return std::unexpected(done.error());
    }
    if (query->numRowsAffected() == 0) {
        return std::unexpected(notFound(id));
    }
    return {};
}

std::expected<bool, Error> FolderRepository::updatePath(qint64 id, const QString &absPath)
{
    if (absPath.isEmpty()) {
        return std::unexpected(Error{.code = ErrorCode::InvalidArgument, .detail = u"empty folder path"_s});
    }
    auto current = find(id);
    if (!current) {
        return std::unexpected(current.error());
    }
    if (!current->has_value()) {
        return std::unexpected(notFound(id));
    }
    if ((*current)->lastAbsPath == absPath) {
        return false;
    }
    auto query = m_database.prepare(
        u"UPDATE library_folders SET previous_abs_path = last_abs_path, last_abs_path = ? WHERE id = ?"_s);
    if (!query) {
        return std::unexpected(query.error());
    }
    query->addBindValue(absPath);
    query->addBindValue(id);
    if (auto done = Database::exec(*query); !done) {
        return std::unexpected(done.error());
    }
    return true;
}

std::expected<void, Error> FolderRepository::setPreviousPath(qint64 id, const QString &previousAbsPath)
{
    return updateOne(u"UPDATE library_folders SET previous_abs_path = ? WHERE id = ?"_s, id,
                     SqlValues::bindText(previousAbsPath));
}

std::expected<void, Error> FolderRepository::markScanned(qint64 id, int parserVersion)
{
    auto query = m_database.prepare(u"UPDATE library_folders SET last_scan_at = ?, parser_version = ? WHERE id = ?"_s);
    if (!query) {
        return std::unexpected(query.error());
    }
    query->addBindValue(m_clock.nowSecs());
    query->addBindValue(parserVersion);
    query->addBindValue(id);
    if (auto done = Database::exec(*query); !done) {
        return std::unexpected(done.error());
    }
    if (query->numRowsAffected() == 0) {
        return std::unexpected(notFound(id));
    }
    return {};
}

std::expected<void, Error> FolderRepository::upsertVolume(const QString &uuid, const QString &label,
                                                          const QString &mountPoint)
{
    if (uuid.isEmpty()) {
        return std::unexpected(Error{.code = ErrorCode::InvalidArgument, .detail = u"empty volume uuid"_s});
    }
    auto query = m_database.prepare(
        u"INSERT INTO volumes (uuid, label, last_mount_point, last_seen_at) VALUES (?, ?, ?, ?) "
        u"ON CONFLICT (uuid) DO UPDATE SET label = excluded.label, last_mount_point = excluded.last_mount_point, "
        u"last_seen_at = excluded.last_seen_at"_s);
    if (!query) {
        return std::unexpected(query.error());
    }
    query->addBindValue(uuid);
    query->addBindValue(SqlValues::bindText(label));
    query->addBindValue(SqlValues::bindText(mountPoint));
    query->addBindValue(m_clock.nowSecs());
    return Database::exec(*query);
}

std::expected<std::optional<VolumeRecord>, Error> FolderRepository::volume(const QString &uuid) const
{
    auto query =
        m_database.prepare(u"SELECT uuid, label, last_mount_point, last_seen_at FROM volumes WHERE uuid = ?"_s);
    if (!query) {
        return std::unexpected(query.error());
    }
    query->addBindValue(uuid);
    if (auto done = Database::exec(*query); !done) {
        return std::unexpected(done.error());
    }
    if (!query->next()) {
        return std::optional<VolumeRecord>();
    }
    return VolumeRecord{
        .uuid = query->value(0).toString(),
        .label = SqlValues::text(query->value(1)),
        .lastMountPoint = SqlValues::text(query->value(2)),
        .lastSeenAt = SqlValues::optionalInt64(query->value(3)),
    };
}

std::expected<void, Error> FolderRepository::updateOne(const QString &sql, qint64 id, const QVariant &value)
{
    auto query = m_database.prepare(sql);
    if (!query) {
        return std::unexpected(query.error());
    }
    query->addBindValue(value);
    query->addBindValue(id);
    if (auto done = Database::exec(*query); !done) {
        return std::unexpected(done.error());
    }
    if (query->numRowsAffected() == 0) {
        return std::unexpected(notFound(id));
    }
    return {};
}
