// SPDX-License-Identifier: GPL-3.0-or-later
// QA (T-006): independent acceptance checks for the database layer.
//  - failed migrations roll back completely (first migration, middle of a chain, constraint failure) and are retried
//    exactly once after the fix; a failed open releases its connection,
//  - DatabaseSchemaTooNew leaves the file untouched,
//  - schema v1 columns match docs/04-architecture.md "Veri modeli",
//  - ON DELETE CASCADE / SET NULL at SQL level (not only through the repository), also after reopening,
//  - uncommitted writes do not survive a crash (the committed case is in tst_database),
//  - NFR-08: the database and all its side files live in AppPaths::dataDir(), a library folder is never written,
//  - a direct run (no CTest) that opens the default database never touches HOME.
#include "Clock.h"
#include "Database.h"
#include "FolderRepository.h"
#include "LogCapture.h"
#include "MediaFileRepository.h"
#include "MetadataRepository.h"
#include "PlaybackStateRepository.h"
#include "SubtitleRepository.h"
#include "TempDataDir.h"
#include "platform/AppPaths.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QProcessEnvironment>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QTimeZone>
#include <QtTest>

#include <cstdio>
#include <cstdlib>

using namespace Qt::StringLiterals;

namespace {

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

// Reads a value with a plain connection, independent of Database (no migrations, no pragmas).
QVariant rawScalar(const QString &path, const QString &sql)
{
    const QString name = u"qa-raw"_s;
    QVariant value;
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(u"QSQLITE"_s, name);
        db.setDatabaseName(path);
        if (db.open()) {
            QSqlQuery query(db);
            if (query.exec(sql) && query.next()) {
                value = query.value(0);
            }
        }
        db.close();
    }
    QSqlDatabase::removeDatabase(name);
    return value;
}

bool writeFile(const QString &path, const QByteArray &content)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly | QIODevice::Truncate) && file.write(content) == content.size();
}

// Newest built-in schema version (0006_external_playback.sql since T-044).
constexpr int kLatest = 6;

// Copies the built-in v1 migration (the fixtures' 0002_test.sql builds on schema v1; the shipped 0002 is T-012's).
bool copyBuiltInMigrations(const QString &dir)
{
    if (!QDir().mkpath(dir)) {
        return false;
    }
    const QString name = u"0001_initial.sql"_s;
    return QFile::copy(QDir(u":/migrations"_s).filePath(name), QDir(dir).filePath(name));
}

// Path, size and mtime of everything below `dir` (the library folder must look exactly the same afterwards).
QStringList snapshot(const QString &dir)
{
    QStringList entries;
    QDirIterator it(dir, QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot,
                    QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QFileInfo info(it.next());
        entries.append(QStringLiteral("%1|%2|%3")
                           .arg(info.filePath())
                           .arg(info.isDir() ? -1 : info.size())
                           .arg(info.lastModified(QTimeZone::UTC).toMSecsSinceEpoch()));
    }
    entries.sort();
    return entries;
}

QStringList filesBelow(const QString &dir)
{
    QStringList files;
    QDirIterator it(dir, QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        files.append(it.next());
    }
    return files;
}

ScannedFile movieFile(const QString &relPath)
{
    return ScannedFile{.relPath = relPath,
                       .sizeBytes = 1000,
                       .mtime = 10,
                       .parsedKind = ParsedKind::Movie,
                       .parsedTitle = u"Film"_s,
                       .parsedYear = 2000,
                       .parsedSeason = std::nullopt,
                       .parsedEpisode = std::nullopt,
                       .seriesGroupKey = {}};
}

// Child (--uncommitted-and-die <db>): starts a transaction, writes a position and dies inside it.
int uncommittedAndDie(const QString &path)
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
    auto ids = files.upsertBatch(folder->id, {movieFile(u"Film.mkv"_s)});
    if (!ids || ids->size() != 1) {
        return 12;
    }
    const qint64 fileId = ids->first();
    (void)(*db)->transaction([&]() -> std::expected<void, Error> {
        if (!playback.savePosition(fileId, 99.0, 5400.0)) {
            std::_Exit(13);
        }
        std::fflush(stdout);
        std::_Exit(0); // dies before COMMIT
    });
    return 14;
}

// Child (--open-default-db): what a directly started test that uses the default profile does.
int openDefaultDatabase()
{
    if (!AppPaths::ensureDataDirs()) {
        return 20;
    }
    auto db = Database::open(AppPaths::databaseFile());
    if (!db) {
        return 21;
    }
    const ManualClock clock;
    FolderRepository folders(**db, clock);
    if (!folders.add(NewFolder{.identityMode = FolderIdentityMode::Path,
                               .volumeUuid = {},
                               .relPath = u"/arsiv"_s,
                               .absPath = u"/arsiv"_s})) {
        return 22;
    }
    std::printf("DB=%s\n", qPrintable(AppPaths::databaseFile()));
    std::fflush(stdout);
    return 0;
}

} // namespace

class TestDatabaseQa : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_dir;
    int m_counter = 0;

    QString freshPath() { return m_dir.filePath(QStringLiteral("qa-%1.sqlite").arg(++m_counter)); }

private slots:
    void initTestCase() { QVERIFY(m_dir.isValid()); }

    // ------------------------------------------------------------------------------------------- migrations
    // A broken first migration leaves a version-0 database without any table.
    void firstMigrationFailureLeavesEmptyDatabase()
    {
        const QString migrations = m_dir.filePath(u"m-first-broken"_s);
        QVERIFY(QDir().mkpath(migrations));
        QVERIFY(writeFile(QDir(migrations).filePath(u"0001_initial.sql"_s),
                          "CREATE TABLE a (x INTEGER);\nINSERT INTO a VALUES (1);\nCREATE TABLE a (y INTEGER);\n"));
        const QString path = freshPath();
        const QStringList connectionsBefore = QSqlDatabase::connectionNames();
        {
            const LogCapture log;
            auto db = Database::open(path, Database::Options{.migrationsDir = migrations});
            QVERIFY(!db);
            QCOMPARE(db.error().code, ErrorCode::DatabaseMigrationFailed);
            QVERIFY2(db.error().detail.contains(u"0001_initial.sql"_s), qPrintable(db.error().detail));
        }
        // The failed open released its connection.
        QCOMPARE(QSqlDatabase::connectionNames(), connectionsBefore);
        QCOMPARE(rawScalar(path, u"PRAGMA user_version"_s).toInt(), 0);
        QCOMPARE(rawScalar(path, u"SELECT count(*) FROM sqlite_master"_s).toInt(), 0);
    }

    // 0001 + 0002 succeed, 0003 fails on a constraint half way: the database ends at v2 with v1 data and v2 changes
    // intact, nothing of v3. After the fix 0003 is applied and 0002 is not re-run.
    void failureInTheMiddleOfAChainKeepsEarlierVersions()
    {
        const QString migrations = m_dir.filePath(u"m-chain"_s);
        QVERIFY(copyBuiltInMigrations(migrations));
        QVERIFY(QFile::copy(QStringLiteral(MAKARA_TEST_MIGRATIONS_DIR "/0002_test.sql"),
                            QDir(migrations).filePath(u"0002_test.sql"_s)));
        const QString broken = QDir(migrations).filePath(u"0003_qa.sql"_s);
        QVERIFY(writeFile(broken, "-- SPDX-License-Identifier: GPL-3.0-or-later\n"
                                  "CREATE TABLE qa_v3 (x INTEGER);\n"
                                  "UPDATE library_folders SET test_note = 'touched by v3';\n"
                                  "INSERT INTO library_folders (identity_mode, rel_path, last_abs_path, added_at) "
                                  "VALUES ('path', '/dup', '/dup', 1);\n"
                                  "INSERT INTO library_folders (identity_mode, rel_path, last_abs_path, added_at) "
                                  "VALUES ('path', '/dup', '/dup', 2);\n"));
        const QString path = freshPath();
        {
            // v1 data first (only the shipped v1 migration).
            const QString v1 = m_dir.filePath(u"m-chain-v1"_s);
            QVERIFY(copyBuiltInMigrations(v1));
            auto db = Database::open(path, Database::Options{.migrationsDir = v1});
            REQUIRE_OK(db);
            REQUIRE_OK((*db)->execute(u"INSERT INTO library_folders (identity_mode, rel_path, last_abs_path, "
                                      u"added_at) VALUES ('path', '/Filmler', '/Filmler', 1)"_s));
        }
        {
            const LogCapture log;
            auto db = Database::open(path, Database::Options{.migrationsDir = migrations});
            QVERIFY(!db);
            QCOMPARE(db.error().code, ErrorCode::DatabaseMigrationFailed);
            QVERIFY2(db.error().detail.contains(u"0003_qa.sql"_s), qPrintable(db.error().detail));
        }
        QCOMPARE(rawScalar(path, u"PRAGMA user_version"_s).toInt(), 2);
        QCOMPARE(rawScalar(path, u"SELECT count(*) FROM sqlite_master WHERE name = 'qa_v3'"_s).toInt(), 0);
        QCOMPARE(rawScalar(path, u"SELECT count(*) FROM library_folders"_s).toInt(), 1);
        QCOMPARE(rawScalar(path, u"SELECT test_note FROM library_folders"_s).toString(), u"migrated; v2"_s);
        QCOMPARE(rawScalar(path, u"SELECT count(*) FROM test_v2_runs"_s).toInt(), 1);

        // Fixed 0003: applied once, 0002 not repeated.
        QVERIFY(writeFile(broken, "-- SPDX-License-Identifier: GPL-3.0-or-later\nCREATE TABLE qa_v3 (x INTEGER);\n"
                                  "INSERT INTO qa_v3 VALUES (3);\n"));
        for (int round = 0; round < 2; ++round) {
            auto db = Database::open(path, Database::Options{.migrationsDir = migrations});
            REQUIRE_OK(db);
            QCOMPARE((*db)->schemaVersion(), 3);
            QCOMPARE(scalar(**db, u"SELECT count(*) FROM test_v2_runs"_s).toInt(), 1);
            QCOMPARE(scalar(**db, u"SELECT count(*) FROM qa_v3"_s).toInt(), 1);
            QCOMPARE(scalar(**db, u"SELECT count(*) FROM library_folders"_s).toInt(), 1);
            // Foreign keys stay on after migrations ran.
            QCOMPARE(scalar(**db, u"PRAGMA foreign_keys"_s).toInt(), 1);
        }
    }

    // A database written by a newer build is refused and left exactly as it was.
    void schemaTooNewLeavesFileUntouched()
    {
        const QString path = freshPath();
        {
            auto db = Database::open(path);
            REQUIRE_OK(db);
            REQUIRE_OK((*db)->execute(u"INSERT INTO library_folders (identity_mode, rel_path, last_abs_path, "
                                      u"added_at) VALUES ('path', '/x', '/x', 1)"_s));
            REQUIRE_OK((*db)->execute(QStringLiteral("PRAGMA user_version = %1").arg(kLatest + 1)));
        }
        const QStringList connectionsBefore = QSqlDatabase::connectionNames();
        for (int round = 0; round < 2; ++round) {
            const LogCapture log;
            auto db = Database::open(path);
            QVERIFY(!db);
            QCOMPARE(db.error().code, ErrorCode::DatabaseSchemaTooNew);
            QVERIFY2(db.error().detail.contains(QString::number(kLatest + 1)) &&
                         db.error().detail.contains(QString::number(kLatest)),
                     qPrintable(db.error().detail));
            QCOMPARE(log.count(u"applied migration"_s), 0);
        }
        QCOMPARE(QSqlDatabase::connectionNames(), connectionsBefore);
        QCOMPARE(rawScalar(path, u"PRAGMA user_version"_s).toInt(), kLatest + 1);
        QCOMPARE(rawScalar(path, u"SELECT rel_path FROM library_folders"_s).toString(), u"/x"_s);
        // Boundary: exactly the latest version opens.
        QCOMPARE(rawScalar(path, QStringLiteral("PRAGMA user_version = %1").arg(kLatest)), QVariant());
        auto db = Database::open(path);
        REQUIRE_OK(db);
        QCOMPARE((*db)->schemaVersion(), kLatest);
    }

    // ------------------------------------------------------------------------------------------- schema
    void schemaColumnsMatchArchitectureDocument_data()
    {
        QTest::addColumn<QString>("table");
        QTest::addColumn<QStringList>("columns");
        QTest::newRow("volumes") << u"volumes"_s
                                 << QStringList{u"uuid"_s, u"label"_s, u"last_mount_point"_s, u"last_seen_at"_s};
        QTest::newRow("library_folders") << u"library_folders"_s
                                         << QStringList{u"id"_s,       u"identity_mode"_s, u"volume_uuid"_s,
                                                        u"rel_path"_s, u"last_abs_path"_s, u"previous_abs_path"_s,
                                                        u"added_at"_s, u"last_scan_at"_s,  u"parser_version"_s};
        QTest::newRow("media_files") << u"media_files"_s
                                     << QStringList{u"id"_s,
                                                    u"folder_id"_s,
                                                    u"rel_path"_s,
                                                    u"size_bytes"_s,
                                                    u"mtime"_s,
                                                    u"added_at"_s,
                                                    u"presence"_s,
                                                    u"parsed_kind"_s,
                                                    u"parsed_title"_s,
                                                    u"parsed_year"_s,
                                                    u"parsed_season"_s,
                                                    u"parsed_episode"_s,
                                                    u"series_group_key"_s,
                                                    u"match_state"_s,
                                                    u"unmatched_reason"_s,
                                                    u"manual_match"_s,
                                                    u"movie_id"_s,
                                                    u"episode_id"_s,
                                                    u"parsed_season_assumed"_s,
                                                    u"is_extra"_s};
        QTest::newRow("movies") << u"movies"_s
                                << QStringList{
                                       u"id"_s,          u"tmdb_id"_s,       u"title"_s,         u"original_title"_s,
                                       u"year"_s,        u"overview"_s,      u"runtime_min"_s,   u"rating"_s,
                                       u"poster_file"_s, u"backdrop_file"_s, u"meta_language"_s, u"updated_at"_s};
        QTest::newRow("series") << u"series"_s << QStringList{u"id"_s,
                                                              u"tmdb_id"_s,
                                                              u"title"_s,
                                                              u"original_title"_s,
                                                              u"first_air_year"_s,
                                                              u"last_air_year"_s,
                                                              u"overview"_s,
                                                              u"poster_file"_s,
                                                              u"backdrop_file"_s,
                                                              u"meta_language"_s,
                                                              u"updated_at"_s};
        QTest::newRow("episodes") << u"episodes"_s
                                  << QStringList{u"id"_s,    u"series_id"_s, u"season"_s,      u"episode"_s,
                                                 u"title"_s, u"overview"_s,  u"runtime_min"_s, u"still_file"_s};
        QTest::newRow("genres") << u"genres"_s << QStringList{u"tmdb_id"_s, u"name"_s};
        QTest::newRow("movie_genres") << u"movie_genres"_s << QStringList{u"movie_id"_s, u"genre_id"_s};
        QTest::newRow("series_genres") << u"series_genres"_s << QStringList{u"series_id"_s, u"genre_id"_s};
        QTest::newRow("playback_state") << u"playback_state"_s
                                        << QStringList{u"file_id"_s,      u"position_s"_s,
                                                       u"duration_s"_s,   u"watched"_s,
                                                       u"watched_at"_s,   u"last_played_at"_s,
                                                       u"audio_track"_s,  u"subtitle_track"_s,
                                                       u"sub_delay_ms"_s, u"hidden_from_continue"_s};
        QTest::newRow("series_continue_hidden")
            << u"series_continue_hidden"_s << QStringList{u"series_id"_s, u"hidden_at"_s};
        QTest::newRow("external_subtitles")
            << u"external_subtitles"_s
            << QStringList{u"id"_s,       u"file_id"_s, u"stored_path"_s,      u"display_name"_s,
                           u"language"_s, u"source"_s,  u"provider_file_id"_s, u"added_at"_s};
    }

    void schemaColumnsMatchArchitectureDocument()
    {
        QFETCH(QString, table);
        QFETCH(QStringList, columns);
        auto db = Database::open(u":memory:"_s);
        REQUIRE_OK(db);
        auto query = (*db)->prepare(u"SELECT name FROM pragma_table_info(?) ORDER BY cid"_s);
        REQUIRE_OK(query);
        query->addBindValue(table);
        REQUIRE_OK(Database::exec(*query));
        QStringList actual;
        while (query->next()) {
            actual.append(query->value(0).toString());
        }
        QCOMPARE(actual, columns);
    }

    // ------------------------------------------------------------------------------------------- foreign keys
    // Cascades at SQL level, on a reopened connection (foreign_keys is per connection), with a uuid-mode folder.
    void cascadesWorkAtSqlLevelAfterReopen()
    {
        const QString path = freshPath();
        qint64 removedFolder = 0;
        qint64 keptFolder = 0;
        qint64 removedFile = 0;
        qint64 keptFile = 0;
        qint64 movieId = 0;
        qint64 seriesId = 0;
        {
            auto db = Database::open(path);
            REQUIRE_OK(db);
            const ManualClock clock(1'700'000'000);
            FolderRepository folders(**db, clock);
            MediaFileRepository files(**db, clock);
            MetadataRepository metadata(**db, clock);
            PlaybackStateRepository playback(**db, clock);
            SubtitleRepository subtitles(**db, clock);
            REQUIRE_OK(folders.upsertVolume(u"UUID-A"_s, u"Arsiv"_s, u"/media/arsiv"_s));
            auto a = folders.add(NewFolder{.identityMode = FolderIdentityMode::Uuid,
                                           .volumeUuid = u"UUID-A"_s,
                                           .relPath = u"/Filmler"_s,
                                           .absPath = u"/media/arsiv/Filmler"_s});
            // Same relative path on another disk: a different folder.
            auto b = folders.add(NewFolder{.identityMode = FolderIdentityMode::Uuid,
                                           .volumeUuid = u"UUID-B"_s,
                                           .relPath = u"/Filmler"_s,
                                           .absPath = u"/media/yedek/Filmler"_s});
            REQUIRE_OK(a);
            REQUIRE_OK(b);
            removedFolder = a->id;
            keptFolder = b->id;
            auto f1 = files.upsertBatch(removedFolder, {movieFile(u"Film.mkv"_s)});
            auto f2 = files.upsertBatch(keptFolder, {movieFile(u"Film.mkv"_s)});
            REQUIRE_OK(f1);
            REQUIRE_OK(f2);
            removedFile = f1->first();
            keptFile = f2->first();
            for (const qint64 file : {removedFile, keptFile}) {
                REQUIRE_OK(playback.savePosition(file, 10.0, 100.0));
                REQUIRE_OK(subtitles.add(NewSubtitle{.fileId = file, .storedPath = u"subtitles/a.srt"_s}));
                REQUIRE_OK(subtitles.add(NewSubtitle{.fileId = file, .storedPath = u"subtitles/b.srt"_s}));
            }
            auto movie = metadata.upsertMovie(MovieRecord{.tmdbId = 7, .metaLanguage = u"tr-TR"_s});
            auto series = metadata.upsertSeries(SeriesRecord{.tmdbId = 8, .metaLanguage = u"tr-TR"_s});
            REQUIRE_OK(movie);
            REQUIRE_OK(series);
            movieId = *movie;
            seriesId = *series;
            auto episode = metadata.upsertEpisode(EpisodeRecord{.seriesId = seriesId, .season = 1, .episode = 1});
            REQUIRE_OK(episode);
            REQUIRE_OK(files.setMatch(keptFile, MatchUpdate{.state = MatchState::Matched, .movieId = movieId}));
            auto e = files.upsertBatch(keptFolder, {ScannedFile{.relPath = u"Dizi/S01E01.mkv"_s,
                                                                .sizeBytes = 1,
                                                                .mtime = 1,
                                                                .parsedKind = ParsedKind::Episode,
                                                                .parsedTitle = u"Dizi"_s,
                                                                .parsedYear = std::nullopt,
                                                                .parsedSeason = 1,
                                                                .parsedEpisode = 1,
                                                                .seriesGroupKey = u"dizi"_s}});
            REQUIRE_OK(e);
            REQUIRE_OK(files.setMatch(e->first(), MatchUpdate{.state = MatchState::Matched, .episodeId = *episode}));
            REQUIRE_OK(playback.setSeriesHiddenFromContinue(seriesId, true));
        }

        auto db = Database::open(path);
        REQUIRE_OK(db);
        // Plain SQL delete, not FolderRepository::remove().
        auto del = (*db)->prepare(u"DELETE FROM library_folders WHERE id = ?"_s);
        REQUIRE_OK(del);
        del->addBindValue(removedFolder);
        REQUIRE_OK(Database::exec(*del));

        const auto countWhere = [&](const QString &sql, qint64 id) {
            auto query = (*db)->prepare(sql);
            if (!query) {
                return -1LL;
            }
            query->addBindValue(id);
            if (!Database::exec(*query) || !query->next()) {
                return -1LL;
            }
            return query->value(0).toLongLong();
        };
        QCOMPARE(countWhere(u"SELECT count(*) FROM media_files WHERE folder_id = ?"_s, removedFolder), 0LL);
        QCOMPARE(countWhere(u"SELECT count(*) FROM playback_state WHERE file_id = ?"_s, removedFile), 0LL);
        QCOMPARE(countWhere(u"SELECT count(*) FROM external_subtitles WHERE file_id = ?"_s, removedFile), 0LL);
        QCOMPARE(countWhere(u"SELECT count(*) FROM media_files WHERE folder_id = ?"_s, keptFolder), 2LL);
        QCOMPARE(countWhere(u"SELECT count(*) FROM playback_state WHERE file_id = ?"_s, keptFile), 1LL);
        QCOMPARE(countWhere(u"SELECT count(*) FROM external_subtitles WHERE file_id = ?"_s, keptFile), 2LL);
        // The volume row is disk information, not folder data: it stays.
        QCOMPARE(scalar(**db, u"SELECT count(*) FROM volumes"_s).toInt(), 1);

        // Deleting metadata keeps the files but unlinks them (SET NULL); the series cascade reaches its episodes and
        // the "hidden from continue" row.
        auto delMovie = (*db)->prepare(u"DELETE FROM movies WHERE id = ?"_s);
        REQUIRE_OK(delMovie);
        delMovie->addBindValue(movieId);
        REQUIRE_OK(Database::exec(*delMovie));
        auto delSeries = (*db)->prepare(u"DELETE FROM series WHERE id = ?"_s);
        REQUIRE_OK(delSeries);
        delSeries->addBindValue(seriesId);
        REQUIRE_OK(Database::exec(*delSeries));
        QCOMPARE(countWhere(u"SELECT count(*) FROM media_files WHERE folder_id = ?"_s, keptFolder), 2LL);
        QCOMPARE(scalar(**db, u"SELECT count(*) FROM media_files WHERE movie_id IS NOT NULL OR episode_id IS NOT "
                              u"NULL"_s)
                     .toInt(),
                 0);
        QCOMPARE(scalar(**db, u"SELECT count(*) FROM episodes"_s).toInt(), 0);
        QCOMPARE(scalar(**db, u"SELECT count(*) FROM series_continue_hidden"_s).toInt(), 0);
        QCOMPARE(scalar(**db, u"PRAGMA foreign_key_check"_s), QVariant());
    }

    // Repository edge cases around the cascade: removing an unknown folder, writing files of a removed folder.
    void folderRemovalEdgeCases()
    {
        auto db = Database::open(freshPath());
        REQUIRE_OK(db);
        const ManualClock clock;
        FolderRepository folders(**db, clock);
        MediaFileRepository files(**db, clock);
        auto folder = folders.add(NewFolder{.identityMode = FolderIdentityMode::Path,
                                            .volumeUuid = {},
                                            .relPath = u"/arsiv"_s,
                                            .absPath = u"/arsiv"_s});
        REQUIRE_OK(folder);
        QCOMPARE(folders.remove(folder->id + 100).error().code, ErrorCode::NotFound);
        REQUIRE_OK(folders.remove(folder->id));
        QCOMPARE(folders.remove(folder->id).error().code, ErrorCode::NotFound);
        // A scan that finishes after the folder was removed cannot resurrect its files.
        auto late = files.upsertBatch(folder->id, {movieFile(u"a.mkv"_s), movieFile(u"b.mkv"_s)});
        QVERIFY(!late);
        QCOMPARE(late.error().code, ErrorCode::ConstraintViolation);
        QCOMPARE(scalar(**db, u"SELECT count(*) FROM media_files"_s).toInt(), 0);
        // Empty batch: nothing to do, no error.
        auto other = folders.add(NewFolder{.identityMode = FolderIdentityMode::Path,
                                           .volumeUuid = {},
                                           .relPath = u"/diger"_s,
                                           .absPath = u"/diger"_s});
        REQUIRE_OK(other);
        auto empty = files.upsertBatch(other->id, {});
        REQUIRE_OK(empty);
        QVERIFY(empty->isEmpty());
    }

    // ------------------------------------------------------------------------------------------- crash
    // NFR-09 counterpart: a write inside a transaction that never committed is gone after a crash; the database opens.
    void uncommittedWriteIsLostCleanlyAfterCrash()
    {
        const QString path = freshPath();
        QProcess child;
        child.setProcessChannelMode(QProcess::ForwardedChannels);
        child.start(QCoreApplication::applicationFilePath(), {u"--uncommitted-and-die"_s, path});
        QVERIFY(child.waitForFinished(30000));
        QCOMPARE(child.exitStatus(), QProcess::NormalExit);
        QCOMPARE(child.exitCode(), 0);

        auto db = Database::open(path);
        REQUIRE_OK(db);
        QCOMPARE(scalar(**db, u"SELECT count(*) FROM media_files"_s).toInt(), 1); // committed before the transaction
        QCOMPARE(scalar(**db, u"SELECT count(*) FROM playback_state"_s).toInt(), 0);
        QCOMPARE(scalar(**db, u"PRAGMA integrity_check"_s).toString(), u"ok"_s);
        // And it is writable again (no stale lock).
        REQUIRE_OK((*db)->execute(u"UPDATE media_files SET mtime = 1"_s));
    }

    // ------------------------------------------------------------------------------------------- NFR-08
    // The database (and its -wal/-shm files) is created in AppPaths::dataDir(); repository work on a library folder
    // never creates, changes or removes anything inside that folder.
    void databaseLivesInDataDirAndNeverWritesTheLibrary()
    {
        const TempDataDir profile;
        QVERIFY(profile.isValid());
        QTemporaryDir library;
        QVERIFY(library.isValid());
        QVERIFY(QDir().mkpath(library.filePath(u"Diziler/Dizi"_s)));
        QVERIFY(writeFile(library.filePath(u"Film (2000).mkv"_s), "not really a video"));
        QVERIFY(writeFile(library.filePath(u"Diziler/Dizi/Dizi.S01E01.mkv"_s), "episode"));
        QVERIFY(writeFile(library.filePath(u"Film (2000).srt"_s), "1\n00:00:01,000 --> 00:00:02,000\nx\n"));
        const QStringList before = snapshot(library.path());

        REQUIRE_OK(AppPaths::ensureDataDirs());
        const QString dbFile = AppPaths::databaseFile();
        QVERIFY2(dbFile.startsWith(QDir::cleanPath(profile.dataPath()) + u'/'), qPrintable(dbFile));
        {
            auto db = Database::open(dbFile);
            REQUIRE_OK(db);
            const ManualClock clock(1'700'000'000);
            FolderRepository folders(**db, clock);
            MediaFileRepository files(**db, clock);
            MetadataRepository metadata(**db, clock);
            PlaybackStateRepository playback(**db, clock);
            SubtitleRepository subtitles(**db, clock);
            auto folder = folders.add(NewFolder{.identityMode = FolderIdentityMode::Path,
                                                .volumeUuid = {},
                                                .relPath = library.path(),
                                                .absPath = library.path()});
            REQUIRE_OK(folder);
            auto ids = files.upsertBatch(
                folder->id, {movieFile(u"Film (2000).mkv"_s), movieFile(u"Diziler/Dizi/Dizi.S01E01.mkv"_s)});
            REQUIRE_OK(ids);
            REQUIRE_OK(files.setPresence({ids->at(1)}, FilePresence::Missing));
            REQUIRE_OK(playback.savePosition(ids->at(0), 42.0, 100.0));
            REQUIRE_OK(playback.setWatched(ids->at(0), true));
            REQUIRE_OK(playback.setSubDelay(ids->at(0), 250));
            REQUIRE_OK(subtitles.add(NewSubtitle{
                .fileId = ids->at(0),
                .storedPath = QDir(AppPaths::subtitlesDir()).filePath(QString::number(ids->at(0)) + u"/x.srt"_s)}));
            REQUIRE_OK(folders.markScanned(folder->id, 1));
            REQUIRE_OK(
                folders.updatePath(folder->id, library.path() + u"/../"_s + QFileInfo(library.path()).fileName()));
            REQUIRE_OK(folders.remove(folder->id));
            REQUIRE_OK(metadata.pruneOrphans());
        }
        QCOMPARE(snapshot(library.path()), before);
        QVERIFY(QFileInfo::exists(dbFile));
        // Every file the database layer produced is below the data directory.
        for (const QString &file : filesBelow(profile.path())) {
            QVERIFY2(file.startsWith(QDir::cleanPath(profile.dataPath())) ||
                         file.startsWith(QDir::cleanPath(profile.configPath())),
                     qPrintable(file));
        }
    }

    // ------------------------------------------------------------------------------------------- direct run
    // Started like ./build/dev/tests/tst_database_qa (no CTest, no MAKARA_*/XDG_* variables, fake HOME): opening the
    // default database lands in the self-made sandbox below TMPDIR, HOME stays empty and the sandbox is removed.
    void directRunOpeningDefaultDatabaseNeverTouchesHome()
    {
        QTemporaryDir root;
        QVERIFY(root.isValid());
        const QString home = root.filePath(u"home"_s);
        const QString tmp = root.filePath(u"tmp"_s);
        QVERIFY(QDir().mkpath(home));
        QVERIFY(QDir().mkpath(tmp));
        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        for (const QString &name : env.keys()) {
            if (name.startsWith(u"MAKARA_"_s) || name.startsWith(u"XDG_"_s)) {
                env.remove(name);
            }
        }
        env.insert(u"HOME"_s, home);
        env.insert(u"TMPDIR"_s, tmp);
        QProcess child;
        child.setProcessEnvironment(env);
        child.start(QCoreApplication::applicationFilePath(), {u"--open-default-db"_s});
        QVERIFY(child.waitForFinished(30000));
        const QString output = QString::fromLocal8Bit(child.readAllStandardOutput());
        QCOMPARE(child.exitStatus(), QProcess::NormalExit);
        QVERIFY2(child.exitCode() == 0, qPrintable(output + QString::fromLocal8Bit(child.readAllStandardError())));
        const QString dbLine = output.section(u"DB="_s, 1).trimmed();
        QVERIFY2(dbLine.startsWith(tmp + u"/makara-"_s), qPrintable(dbLine));
        QVERIFY2(dbLine.endsWith(u"/data/library.sqlite"_s), qPrintable(dbLine));
        QVERIFY2(filesBelow(home).isEmpty(), qPrintable(filesBelow(home).join(u'\n')));
        QVERIFY2(filesBelow(tmp).isEmpty(), qPrintable(filesBelow(tmp).join(u'\n')));
    }
};

int main(int argc, char *argv[])
{
    if (argc == 3 && qstrcmp(argv[1], "--uncommitted-and-die") == 0) {
        const QCoreApplication app(argc, argv);
        return uncommittedAndDie(QString::fromLocal8Bit(argv[2]));
    }
    if (argc == 2 && qstrcmp(argv[1], "--open-default-db") == 0) {
        const QCoreApplication app(argc, argv);
        QCoreApplication::setApplicationName(u"makara"_s);
        return openDefaultDatabase();
    }
    QCoreApplication app(argc, argv);
    TestDatabaseQa test;
    QTEST_SET_MAIN_SOURCE_PATH
    return QTest::qExec(&test, argc, argv);
}

#include "tst_database_qa.moc"
