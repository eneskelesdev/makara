// SPDX-License-Identifier: GPL-3.0-or-later
// Database (ADR-003): file creation, pragmas, schema v1, migration order / atomicity / idempotence, error mapping,
// nested transactions, owner-thread rule and crash durability of committed writes (NFR-09).
#include "Clock.h"
#include "Database.h"
#include "FolderRepository.h"
#include "LogCapture.h"
#include "MediaFileRepository.h"
#include "PlaybackStateRepository.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QSet>
#include <QTemporaryDir>
#include <QThread>
#include <QtTest>

#include <cstdlib>

using namespace Qt::StringLiterals;

namespace {

constexpr double kCrashPosition = 1234.5;

QString describe(const Error &error)
{
    return QString::fromLatin1(errorCodeName(error.code)) + u": "_s + error.detail;
}

#define REQUIRE_OK(expr)                                                                                               \
    do {                                                                                                               \
        const auto &result_ = (expr);                                                                                  \
        QVERIFY2(result_.has_value(), result_ ? "" : qPrintable(describe(result_.error())));                           \
    } while (false)

QVariant scalar(Database &db, const QString &sql)
{
    auto query = db.execute(sql);
    if (!query || !query->next()) {
        return {};
    }
    return query->value(0);
}

// Newest built-in schema version (0006_external_playback.sql since T-044).
constexpr int kLatestVersion = 6;

// Copies the built-in v1 migration into `dir` (tests then add 0002_test.sql / 0002_broken.sql from the fixtures, which
// exercise the migration mechanism on top of schema v1).
bool makeMigrationsDir(const QString &dir)
{
    if (!QDir().mkpath(dir)) {
        return false;
    }
    const QString name = u"0001_initial.sql"_s;
    return QFile::copy(QDir(u":/migrations"_s).filePath(name), QDir(dir).filePath(name));
}

// Child process (--write-and-die <db>): commits a playback position and dies without closing the connection.
int writeAndDie(const QString &path)
{
    auto db = Database::open(path);
    if (!db) {
        return 10;
    }
    const ManualClock clock;
    FolderRepository folders(**db, clock);
    MediaFileRepository files(**db, clock);
    PlaybackStateRepository playback(**db, clock);
    auto folder = folders.add(NewFolder{
        .identityMode = FolderIdentityMode::Path, .volumeUuid = {}, .relPath = u"/arsiv"_s, .absPath = u"/arsiv"_s});
    if (!folder) {
        return 11;
    }
    auto ids = files.upsertBatch(folder->id, {ScannedFile{.relPath = u"Film.mkv"_s}});
    if (!ids || ids->size() != 1) {
        return 12;
    }
    if (!playback.savePosition(ids->first(), kCrashPosition, 5400.0)) {
        return 13;
    }
    std::fflush(stdout);
    std::_Exit(0); // no destructors, no close(), no checkpoint
}

} // namespace

class TestDatabase : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_dir;

    QString dbPath(const QString &name) const { return m_dir.filePath(name); }

private slots:
    void initTestCase() { QVERIFY(m_dir.isValid()); }

    void openCreatesFileAndSetsPragmas()
    {
        const QString path = dbPath(u"nested/dir/library.sqlite"_s);
        QVERIFY(!QFileInfo::exists(path));
        auto db = Database::open(path);
        REQUIRE_OK(db);
        QVERIFY(QFileInfo::exists(path));
        QVERIFY((*db)->isOpen());
        QCOMPARE((*db)->path(), path);
        QCOMPARE(scalar(**db, u"PRAGMA journal_mode"_s).toString(), u"wal"_s);
        QCOMPARE(scalar(**db, u"PRAGMA synchronous"_s).toInt(), 1); // NORMAL
        QCOMPARE(scalar(**db, u"PRAGMA foreign_keys"_s).toInt(), 1);
        QCOMPARE(scalar(**db, u"PRAGMA user_version"_s).toInt(), kLatestVersion);
        QCOMPARE((*db)->schemaVersion(), kLatestVersion);
        QCOMPARE(Database::latestVersion(u":/migrations"_s).value_or(-1), kLatestVersion);
    }

    void inMemoryDatabase()
    {
        auto db = Database::open(u":memory:"_s);
        REQUIRE_OK(db);
        QCOMPARE((*db)->schemaVersion(), kLatestVersion);
        QCOMPARE(scalar(**db, u"PRAGMA foreign_keys"_s).toInt(), 1);
    }

    void schemaV1HasExpectedTablesAndIndexes()
    {
        auto db = Database::open(dbPath(u"schema.sqlite"_s));
        REQUIRE_OK(db);
        auto query = (*db)->execute(
            u"SELECT type, name FROM sqlite_master WHERE name NOT LIKE 'sqlite_%' ORDER BY type, name"_s);
        REQUIRE_OK(query);
        QSet<QString> tables;
        QSet<QString> indexes;
        while (query->next()) {
            (query->value(0).toString() == u"table"_s ? tables : indexes).insert(query->value(1).toString());
        }
        const QSet<QString> expectedTables{
            u"volumes"_s,
            u"library_folders"_s,
            u"media_files"_s,
            u"movies"_s,
            u"series"_s,
            u"episodes"_s,
            u"genres"_s,
            u"movie_genres"_s,
            u"series_genres"_s,
            u"playback_state"_s,
            u"series_continue_hidden"_s,
            u"external_subtitles"_s,
            // v6 (T-044)
            u"external_playback_state"_s,
            u"external_playback_subtitles"_s,
        };
        const QSet<QString> expectedIndexes{
            u"idx_files_added"_s,
            u"idx_files_movie"_s,
            u"idx_files_episode"_s,
            u"idx_folders_path"_s,
            u"idx_subtitles_file"_s,
            // v4 (T-017): pending files joining a matched item (LibraryQueries).
            u"idx_files_parsed_movie"_s,
            u"idx_files_series_group"_s,
            u"idx_external_playback_subtitles_file"_s,
        };
        QCOMPARE(tables, expectedTables);
        QCOMPARE(indexes, expectedIndexes);

        // UNIQUE constraints exist as automatic indexes: (folder_id, rel_path), tmdb ids, (series, season, episode).
        QVERIFY(scalar(**db, u"SELECT count(*) FROM pragma_index_list('media_files') WHERE \"unique\" = 1"_s).toInt() >=
                1);
        QVERIFY(scalar(**db, u"SELECT count(*) FROM pragma_index_list('movies') WHERE \"unique\" = 1"_s).toInt() >= 1);
        QVERIFY(scalar(**db, u"SELECT count(*) FROM pragma_index_list('episodes') WHERE \"unique\" = 1"_s).toInt() >=
                1);
        // Every foreign key with ON DELETE CASCADE that the folder removal relies on.
        QCOMPARE(scalar(**db, u"SELECT on_delete FROM pragma_foreign_key_list('media_files') WHERE \"table\" = "
                              u"'library_folders'"_s)
                     .toString(),
                 u"CASCADE"_s);
        QCOMPARE(scalar(**db, u"SELECT on_delete FROM pragma_foreign_key_list('playback_state')"_s).toString(),
                 u"CASCADE"_s);
        QCOMPARE(scalar(**db, u"SELECT on_delete FROM pragma_foreign_key_list('external_subtitles')"_s).toString(),
                 u"CASCADE"_s);
        QCOMPARE(scalar(**db, u"SELECT on_delete FROM pragma_foreign_key_list('media_files') WHERE \"table\" = "
                              u"'movies'"_s)
                     .toString(),
                 u"SET NULL"_s);
    }

    void checkConstraintsAreEnforced()
    {
        auto db = Database::open(dbPath(u"checks.sqlite"_s));
        REQUIRE_OK(db);
        auto bad = (*db)->execute(u"INSERT INTO library_folders (identity_mode, rel_path, last_abs_path, added_at) "
                                  u"VALUES ('disk', '/a', '/a', 0)"_s);
        QVERIFY(!bad);
        QCOMPARE(bad.error().code, ErrorCode::ConstraintViolation);
        // uuid mode without a uuid
        auto noUuid = (*db)->execute(u"INSERT INTO library_folders (identity_mode, rel_path, last_abs_path, added_at) "
                                     u"VALUES ('uuid', '/a', '/a', 0)"_s);
        QVERIFY(!noUuid);
        QCOMPARE(noUuid.error().code, ErrorCode::ConstraintViolation);
        // foreign keys are on: a media file needs its folder
        auto orphan = (*db)->execute(u"INSERT INTO media_files (folder_id, rel_path, added_at, parsed_kind, "
                                     u"match_state) VALUES (999, 'x.mkv', 0, 'movie', 'pending')"_s);
        QVERIFY(!orphan);
        QCOMPARE(orphan.error().code, ErrorCode::ConstraintViolation);
    }

    void reopeningDoesNotReapplyMigrations()
    {
        const QString path = dbPath(u"reopen.sqlite"_s);
        {
            const LogCapture log;
            auto db = Database::open(path);
            REQUIRE_OK(db);
            QCOMPARE(log.count(u"applied migration"_s), kLatestVersion);
        }
        const LogCapture log;
        auto db = Database::open(path);
        REQUIRE_OK(db);
        QCOMPARE((*db)->schemaVersion(), kLatestVersion);
        QCOMPARE(log.count(u"applied migration"_s), 0);
    }

    void migratesV1ToV2KeepingData()
    {
        const QString migrations = m_dir.filePath(u"migrations-v2"_s);
        const QString path = dbPath(u"upgrade.sqlite"_s);
        {
            QVERIFY(makeMigrationsDir(migrations));
            auto db = Database::open(path, Database::Options{.migrationsDir = migrations});
            REQUIRE_OK(db);
            QCOMPARE((*db)->schemaVersion(), 1);
            const ManualClock clock;
            FolderRepository folders(**db, clock);
            REQUIRE_OK(folders.add(NewFolder{.identityMode = FolderIdentityMode::Uuid,
                                             .volumeUuid = u"1234-ABCD"_s,
                                             .relPath = u"/Filmler"_s,
                                             .absPath = u"/media/enes/Arsiv/Filmler"_s}));
        }
        QVERIFY(QFile::copy(QStringLiteral(MAKARA_TEST_MIGRATIONS_DIR "/0002_test.sql"),
                            QDir(migrations).filePath(u"0002_test.sql"_s)));
        QCOMPARE(Database::latestVersion(migrations).value_or(-1), 2);
        for (int run = 0; run < 2; ++run) {
            auto db = Database::open(path, Database::Options{.migrationsDir = migrations});
            REQUIRE_OK(db);
            QCOMPARE((*db)->schemaVersion(), 2);
            QCOMPARE(scalar(**db, u"PRAGMA user_version"_s).toInt(), 2);
            // v1 data survived and was transformed by v2 (a ';' inside a literal is not a statement separator).
            QCOMPARE(scalar(**db, u"SELECT rel_path FROM library_folders"_s).toString(), u"/Filmler"_s);
            QCOMPARE(scalar(**db, u"SELECT test_note FROM library_folders"_s).toString(), u"migrated; v2"_s);
            // Applied exactly once, also after reopening.
            QCOMPARE(scalar(**db, u"SELECT count(*) FROM test_v2_runs"_s).toInt(), 1);
        }
    }

    // T-051: the shipped v2 -> v3 migration (0003_parser_version.sql) keeps folders, files and playback state; the new
    // library_folders.parser_version column is 0 for existing folders.
    void migratesV2ToV3KeepingData()
    {
        const QString migrations = m_dir.filePath(u"migrations-shipped-v2"_s);
        const QString path = dbPath(u"upgrade-v3.sqlite"_s);
        {
            QVERIFY(makeMigrationsDir(migrations));
            QVERIFY(QFile::copy(u":/migrations/0002_scan.sql"_s, QDir(migrations).filePath(u"0002_scan.sql"_s)));
            auto db = Database::open(path, Database::Options{.migrationsDir = migrations});
            REQUIRE_OK(db);
            QCOMPARE((*db)->schemaVersion(), 2);
            const QStringList inserts{
                u"INSERT INTO library_folders (id, identity_mode, rel_path, last_abs_path, added_at, last_scan_at) "
                u"VALUES (1, 'path', '/arsiv/Filmler', '/arsiv/Filmler', 10, 20)"_s,
                u"INSERT INTO movies (id, tmdb_id, title, year, meta_language) VALUES (5, 1, 'Ultra', 2008, 'tr')"_s,
                u"INSERT INTO media_files (id, folder_id, rel_path, size_bytes, mtime, added_at, parsed_kind, "
                u"parsed_title, match_state, movie_id) VALUES (1, 1, 'Ultra 4K (2019)/Ultra 4K (2019).mkv', 10, 11, "
                u"30, 'movie', 'Ultra', 'matched', 5)"_s,
                u"INSERT INTO playback_state (file_id, position_s, duration_s, watched) VALUES (1, 60.5, 5400, 0)"_s,
            };
            for (const QString &sql : inserts) {
                REQUIRE_OK((*db)->execute(sql));
            }
        }
        auto db = Database::open(path);
        REQUIRE_OK(db);
        QCOMPARE((*db)->schemaVersion(), kLatestVersion);
        QCOMPARE(scalar(**db, u"SELECT count(*) FROM library_folders"_s).toInt(), 1);
        QCOMPARE(scalar(**db, u"SELECT parser_version FROM library_folders"_s).toInt(), 0);
        QCOMPARE(scalar(**db, u"SELECT last_scan_at FROM library_folders"_s).toInt(), 20);
        QCOMPARE(scalar(**db, u"SELECT count(*) FROM media_files"_s).toInt(), 1);
        QCOMPARE(
            scalar(**db, u"SELECT match_state || '|' || movie_id || '|' || parsed_title FROM media_files"_s).toString(),
            u"matched|5|Ultra"_s);
        QCOMPARE(scalar(**db, u"SELECT position_s FROM playback_state WHERE file_id = 1"_s).toDouble(), 60.5);
        QCOMPARE(scalar(**db, u"PRAGMA foreign_key_check"_s), QVariant());
        const ManualClock clock;
        auto folder = FolderRepository(**db, clock).find(1);
        REQUIRE_OK(folder);
        QVERIFY(folder->has_value());
        QCOMPARE((*folder)->parserVersion, 0);
        QCOMPARE((*folder)->lastScanAt, std::optional<qint64>(20));
    }

    // T-017: the shipped v3 -> v4 migration (0004_browse_indexes.sql) only adds the browse indexes; rows stay.
    void migratesV3ToV4KeepingData()
    {
        const QString migrations = m_dir.filePath(u"migrations-shipped-v3"_s);
        const QString path = dbPath(u"upgrade-v4.sqlite"_s);
        {
            QVERIFY(makeMigrationsDir(migrations));
            for (const QString &name : {u"0002_scan.sql"_s, u"0003_parser_version.sql"_s}) {
                QVERIFY(QFile::copy(u":/migrations/"_s + name, QDir(migrations).filePath(name)));
            }
            auto db = Database::open(path, Database::Options{.migrationsDir = migrations});
            REQUIRE_OK(db);
            QCOMPARE((*db)->schemaVersion(), 3);
            const QStringList inserts{
                u"INSERT INTO library_folders (id, identity_mode, rel_path, last_abs_path, added_at, parser_version) "
                u"VALUES (1, 'path', '/arsiv/Diziler', '/arsiv/Diziler', 10, 2)"_s,
                u"INSERT INTO media_files (id, folder_id, rel_path, added_at, parsed_kind, parsed_title, "
                u"series_group_key, match_state) VALUES (1, 1, 'Show/S01E01.mkv', 30, 'episode', 'Show', 'show|/S', "
                u"'pending')"_s,
            };
            for (const QString &sql : inserts) {
                REQUIRE_OK((*db)->execute(sql));
            }
        }
        auto db = Database::open(path);
        REQUIRE_OK(db);
        QCOMPARE((*db)->schemaVersion(), kLatestVersion);
        QCOMPARE(scalar(**db, u"SELECT parser_version FROM library_folders"_s).toInt(), 2);
        QCOMPARE(scalar(**db, u"SELECT series_group_key FROM media_files WHERE id = 1"_s).toString(), u"show|/S"_s);
        QCOMPARE(scalar(**db, u"SELECT count(*) FROM sqlite_master WHERE type = 'index' AND name IN "
                              u"('idx_files_parsed_movie', 'idx_files_series_group')"_s)
                     .toInt(),
                 2);
        // The pending look-up by group key uses its index.
        auto plan = (*db)->execute(u"EXPLAIN QUERY PLAN SELECT id FROM media_files WHERE series_group_key = 'x'"_s);
        REQUIRE_OK(plan);
        QVERIFY(plan->next());
        QVERIFY2(plan->value(3).toString().contains(u"idx_files_series_group"_s),
                 qPrintable(plan->value(3).toString()));
        QCOMPARE(scalar(**db, u"PRAGMA foreign_key_check"_s), QVariant());
    }

    // T-053: 0005_rematch_unmatched.sql gives files TMDB matching gave up on another try, and only those.
    void migratesV4ToV5RetryingUnmatched()
    {
        const QString migrations = m_dir.filePath(u"migrations-shipped-v4"_s);
        const QString path = dbPath(u"upgrade-v5.sqlite"_s);
        {
            QVERIFY(makeMigrationsDir(migrations));
            for (const QString &name :
                 {u"0002_scan.sql"_s, u"0003_parser_version.sql"_s, u"0004_browse_indexes.sql"_s}) {
                QVERIFY(QFile::copy(u":/migrations/"_s + name, QDir(migrations).filePath(name)));
            }
            auto db = Database::open(path, Database::Options{.migrationsDir = migrations});
            REQUIRE_OK(db);
            QCOMPARE((*db)->schemaVersion(), 4);
            REQUIRE_OK((*db)->execute(u"INSERT INTO library_folders (id, identity_mode, rel_path, last_abs_path, "
                                      u"added_at) VALUES (1, 'path', '/a', '/a', 10)"_s));
            REQUIRE_OK(
                (*db)->execute(u"INSERT INTO media_files (id, folder_id, rel_path, added_at, parsed_kind, match_state, "
                               u"unmatched_reason, manual_match, is_extra) VALUES "
                               u"(1, 1, '1', 1, 'movie', 'unmatched', 'no_result', 0, 0), "
                               u"(2, 1, '2', 1, 'episode', 'unmatched', 'ambiguous', 0, 0), "
                               u"(3, 1, '3', 1, 'unknown', 'unmatched', 'parse_failed', 0, 0), "
                               u"(4, 1, '4', 1, 'movie', 'unmatched', 'no_result', 1, 0), "
                               u"(5, 1, '5', 1, 'movie', 'matched', NULL, 0, 0)"_s));
        }
        auto db = Database::open(path);
        REQUIRE_OK(db);
        QCOMPARE((*db)->schemaVersion(), kLatestVersion);
        QCOMPARE(scalar(**db, u"SELECT group_concat(id) FROM media_files WHERE match_state = 'pending' AND "
                              u"unmatched_reason IS NULL"_s)
                     .toString(),
                 u"1,2"_s);
        QCOMPARE(scalar(**db, u"SELECT count(*) FROM media_files WHERE match_state = 'unmatched'"_s).toInt(), 2);
    }

    void failedMigrationLeavesPreviousVersion()
    {
        const QString migrations = m_dir.filePath(u"migrations-broken"_s);
        const QString path = dbPath(u"broken.sqlite"_s);
        QVERIFY(makeMigrationsDir(migrations));
        {
            auto db = Database::open(path, Database::Options{.migrationsDir = migrations});
            REQUIRE_OK(db);
            REQUIRE_OK((*db)->execute(u"INSERT INTO library_folders (identity_mode, rel_path, last_abs_path, "
                                      u"added_at) VALUES ('path', '/keep', '/keep', 1)"_s));
        }
        QVERIFY(QFile::copy(QStringLiteral(MAKARA_TEST_MIGRATIONS_DIR "/0002_broken.sql"),
                            QDir(migrations).filePath(u"0002_broken.sql"_s)));
        {
            const LogCapture log;
            auto db = Database::open(path, Database::Options{.migrationsDir = migrations});
            QVERIFY(!db);
            QCOMPARE(db.error().code, ErrorCode::DatabaseMigrationFailed);
            QVERIFY2(db.error().detail.contains(u"0002_broken.sql"_s), qPrintable(db.error().detail));
            QVERIFY(log.contains(u"database migration failed"_s, QtWarningMsg));
        }
        // Back to the shipped migrations: still v1, nothing of the broken script remains.
        QVERIFY(QFile::remove(QDir(migrations).filePath(u"0002_broken.sql"_s)));
        auto db = Database::open(path, Database::Options{.migrationsDir = migrations});
        REQUIRE_OK(db);
        QCOMPARE((*db)->schemaVersion(), 1);
        QCOMPARE(scalar(**db, u"SELECT count(*) FROM sqlite_master WHERE name = 'test_half_done'"_s).toInt(), 0);
        QCOMPARE(scalar(**db, u"SELECT rel_path FROM library_folders"_s).toString(), u"/keep"_s);
    }

    void newerSchemaIsRefused()
    {
        const QString path = dbPath(u"future.sqlite"_s);
        {
            auto db = Database::open(path);
            REQUIRE_OK(db);
            REQUIRE_OK((*db)->execute(u"PRAGMA user_version = 7"_s));
        }
        auto db = Database::open(path);
        QVERIFY(!db);
        QCOMPARE(db.error().code, ErrorCode::DatabaseSchemaTooNew);
    }

    void malformedMigrationDirectoriesAreRejected_data()
    {
        QTest::addColumn<QStringList>("names");
        QTest::newRow("gap") << QStringList{u"0001_a.sql"_s, u"0003_c.sql"_s};
        QTest::newRow("duplicate version") << QStringList{u"0001_a.sql"_s, u"0001_b.sql"_s};
        QTest::newRow("bad name") << QStringList{u"0001_a.sql"_s, u"2_b.sql"_s};
        QTest::newRow("starts at 2") << QStringList{u"0002_a.sql"_s};
    }

    void malformedMigrationDirectoriesAreRejected()
    {
        QFETCH(QStringList, names);
        const QString dir = m_dir.filePath(u"malformed-"_s + QString::fromLatin1(QTest::currentDataTag()));
        QVERIFY(QDir().mkpath(dir));
        for (const QString &name : names) {
            QFile file(QDir(dir).filePath(name));
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write("CREATE TABLE t_" + name.left(4).toLatin1() + " (x);");
        }
        QVERIFY(!Database::latestVersion(dir).has_value());
        auto db = Database::open(m_dir.filePath(u"malformed.sqlite"_s), Database::Options{.migrationsDir = dir});
        QVERIFY(!db);
        QCOMPARE(db.error().code, ErrorCode::DatabaseMigrationFailed);
    }

    void notADatabaseFails()
    {
        const QString path = dbPath(u"garbage.sqlite"_s);
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(QByteArray(4096, 'x'));
        file.close();
        const LogCapture log;
        auto db = Database::open(path);
        QVERIFY(!db);
        QCOMPARE(db.error().code, ErrorCode::DatabaseOpenFailed);
    }

    void emptyPathIsInvalid()
    {
        auto db = Database::open(QString());
        QVERIFY(!db);
        QCOMPARE(db.error().code, ErrorCode::InvalidArgument);
    }

    void transactionCommitsOrRollsBack()
    {
        auto opened = Database::open(dbPath(u"tx.sqlite"_s));
        REQUIRE_OK(opened);
        Database &db = **opened;
        const auto insert = [&db](const QString &genre) {
            auto query =
                db.prepare(u"INSERT INTO genres (tmdb_id, name) VALUES ((SELECT count(*) + 1 FROM genres), ?)"_s);
            if (!query) {
                return std::expected<void, Error>(std::unexpected(query.error()));
            }
            query->addBindValue(genre);
            return Database::exec(*query);
        };
        // Failure: everything rolled back.
        auto failed = db.transaction([&]() -> std::expected<void, Error> {
            if (auto done = insert(u"Drama"_s); !done) {
                return done;
            }
            return std::unexpected(Error{.code = ErrorCode::Unknown, .detail = u"abort"_s});
        });
        QVERIFY(!failed);
        QCOMPARE(failed.error().detail, u"abort"_s);
        QCOMPARE(scalar(db, u"SELECT count(*) FROM genres"_s).toInt(), 0);

        // Nested: the inner failure only undoes the inner work.
        auto outer = db.transaction([&]() -> std::expected<void, Error> {
            if (auto done = insert(u"Komedi"_s); !done) {
                return done;
            }
            auto inner = db.transaction([&]() -> std::expected<void, Error> {
                if (auto done = insert(u"Korku"_s); !done) {
                    return done;
                }
                return std::unexpected(Error{.code = ErrorCode::Unknown, .detail = u"inner"_s});
            });
            if (inner) {
                return std::unexpected(Error{.code = ErrorCode::Unknown, .detail = u"inner should fail"_s});
            }
            return insert(u"Aile"_s);
        });
        REQUIRE_OK(outer);
        auto names = db.execute(u"SELECT name FROM genres ORDER BY tmdb_id"_s);
        REQUIRE_OK(names);
        QStringList stored;
        while (names->next()) {
            stored.append(names->value(0).toString());
        }
        QCOMPARE(stored, QStringList({u"Komedi"_s, u"Aile"_s}));
    }

    void closedDatabaseFailsGracefully()
    {
        auto db = Database::open(dbPath(u"closed.sqlite"_s));
        REQUIRE_OK(db);
        (*db)->close();
        (*db)->close(); // idempotent
        QVERIFY(!(*db)->isOpen());
        const ManualClock clock;
        FolderRepository folders(**db, clock);
        auto listed = folders.list();
        QVERIFY(!listed);
        QCOMPARE(listed.error().code, ErrorCode::DatabaseQueryFailed);
    }

    void foreignThreadIsRefused()
    {
        auto db = Database::open(dbPath(u"thread.sqlite"_s));
        REQUIRE_OK(db);
        const LogCapture log;
        std::optional<ErrorCode> code;
        QThread *thread = QThread::create([&] {
            auto query = (*db)->prepare(u"SELECT 1"_s);
            code = query ? ErrorCode::Unknown : query.error().code;
        });
        thread->start();
        QVERIFY(thread->wait(5000));
        delete thread;
        QCOMPARE(code, std::optional<ErrorCode>(ErrorCode::DatabaseQueryFailed));
        QVERIFY(log.contains(u"foreign thread"_s) || log.contains(u"thread other than its owner"_s));
    }

    // NFR-09: a committed playback position survives a process that dies without closing the database.
    void committedWritesSurviveACrash()
    {
        const QString path = dbPath(u"crash.sqlite"_s);
        QProcess child;
        child.setProcessChannelMode(QProcess::ForwardedChannels);
        child.start(QCoreApplication::applicationFilePath(), {u"--write-and-die"_s, path});
        QVERIFY(child.waitForFinished(30000));
        QCOMPARE(child.exitStatus(), QProcess::NormalExit);
        QCOMPARE(child.exitCode(), 0);
        // The write sits in the WAL (no checkpoint at close happened).
        QVERIFY(QFileInfo(path + u"-wal"_s).size() > 0);

        auto db = Database::open(path);
        REQUIRE_OK(db);
        const ManualClock clock;
        PlaybackStateRepository playback(**db, clock);
        auto fileId = scalar(**db, u"SELECT id FROM media_files WHERE rel_path = 'Film.mkv'"_s);
        QVERIFY(fileId.isValid());
        auto state = playback.get(fileId.toLongLong());
        REQUIRE_OK(state);
        QVERIFY(state->has_value());
        QCOMPARE((*state)->positionS, std::optional<double>(kCrashPosition));
    }
};

int main(int argc, char *argv[])
{
    if (argc == 3 && qstrcmp(argv[1], "--write-and-die") == 0) {
        const QCoreApplication app(argc, argv);
        return writeAndDie(QString::fromLocal8Bit(argv[2]));
    }
    QCoreApplication app(argc, argv);
    TestDatabase test;
    QTEST_SET_MAIN_SOURCE_PATH
    return QTest::qExec(&test, argc, argv);
}

#include "tst_database.moc"
