// SPDX-License-Identifier: GPL-3.0-or-later
// T-042 (US-030, US-021, US-033): files that are gone from an Online folder are marked missing by the scan and hidden;
// nothing is marked in any other folder state, for unreadable places, broken links or a disk that goes meanwhile. A
// file that comes back gets its match and position back. FolderService::removeMissing() deletes the records for good.
#include "Clock.h"
#include "Database.h"
#include "FakeVolumeSource.h"
#include "TempDataDir.h"
#include "library/FolderService.h"
#include "library/LibraryQueries.h"
#include "library/MissingFiles.h"
#include "library/ScanService.h"
#include "platform/FileSystemProbe.h"
#include "repositories/MediaFileRepository.h"
#include "repositories/MetadataRepository.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QSignalSpy>
#include <QSqlQuery>
#include <QtTest>

#include <memory>

using namespace Qt::StringLiterals;

namespace {

const QString kArsiv = u"7C1E4B2A-93F0-4D6E-B8A1-2F5C90D13E77"_s;
constexpr int kWaitMs = 20'000;

QString describe(const Error &error)
{
    return QString::fromLatin1(errorCodeName(error.code)) + u": "_s + error.detail;
}

} // namespace

class TestMissingFiles : public QObject
{
    Q_OBJECT

private:
    QString fsPath(const QString &relative) const { return QDir::cleanPath(m_root + u"/"_s + relative); }
    QString makeDir(const QString &relative) const
    {
        QDir().mkpath(fsPath(relative));
        return QFileInfo(fsPath(relative)).canonicalFilePath();
    }
    void touch(const QString &relative, qint64 size = 5) const
    {
        QDir().mkpath(QFileInfo(fsPath(relative)).absolutePath());
        QFile file(fsPath(relative));
        QVERIFY(file.open(QIODevice::WriteOnly));
        QVERIFY(file.resize(size));
    }
    void mountArsiv(const QString &at = u"arsiv"_s, quint64 devNum = 0)
    {
        m_volumes->mount(FakeVolumeSource::volume(kArsiv, fsPath(at), u"ARSIV"_s, u"/"_s, devNum));
    }

    void build(int batchSize = 3)
    {
        m_folders = std::make_unique<FolderService>(
            *m_database, *m_volumes, m_clock, RealFileSystemProbe::instance(),
            FolderService::Options{.subtitlesDir = m_dir->dataFilePath(u"subtitles"_s)});
        m_scans = std::make_unique<ScanService>(*m_database, *m_folders, m_clock,
                                                ScanService::Options{.batchSize = batchSize});
    }

    // Adds the folder (which requests its scan) and waits for the scan to end.
    qint64 addAndScan(const QString &path)
    {
        const auto added = m_folders->addFolder(path);
        if (!added) {
            qWarning() << "addFolder failed" << path;
            return 0;
        }
        if (!waitIdle()) {
            qWarning() << "scan did not end";
            return 0;
        }
        return added->id;
    }

    bool waitIdle()
    {
        QElapsedTimer timer;
        timer.start();
        while (!m_scans->isIdle() && timer.elapsed() < kWaitMs) {
            QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        }
        return m_scans->isIdle();
    }

    std::optional<MediaFileRecord> file(qint64 folderId, const QString &relPath) const
    {
        auto found = MediaFileRepository(*m_database, m_clock).findByPath(folderId, relPath);
        return found ? *found : std::nullopt;
    }

    bool missing(qint64 folderId, const QString &relPath) const
    {
        const auto row = file(folderId, relPath);
        return row && row->presence == FilePresence::Missing;
    }

    bool rescan()
    {
        m_scans->rescanAll();
        return waitIdle();
    }

    void removeFile(const QString &relative) const { QVERIFY(QFile::remove(fsPath(relative))); }

    // Matches the file to a movie of its own and stores a position.
    qint64 matchMovie(qint64 folderId, const QString &relPath, int tmdbId)
    {
        const auto movie = MetadataRepository(*m_database, m_clock)
                               .upsertMovie(MovieRecord{.tmdbId = tmdbId, .title = relPath, .metaLanguage = u"tr"_s});
        const qint64 id = file(folderId, relPath)->id;
        (void)MediaFileRepository(*m_database, m_clock)
            .setMatch(id, MatchUpdate{.state = MatchState::Matched, .movieId = movie.value_or(0)});
        (void)m_database->execute(
            u"INSERT INTO playback_state (file_id, position_s, duration_s) VALUES (%1, 600, 6000)"_s.arg(id));
        return movie.value_or(0);
    }

    int count(const QString &table) const
    {
        auto query = m_database->execute(u"SELECT COUNT(*) FROM "_s + table);
        return query && query->next() ? query->value(0).toInt() : -1;
    }

    std::unique_ptr<TempDataDir> m_dir;
    QString m_root;
    std::unique_ptr<Database> m_database;
    std::unique_ptr<FakeVolumeSource> m_volumes;
    ManualClock m_clock;
    std::unique_ptr<FolderService> m_folders;
    std::unique_ptr<ScanService> m_scans;

private slots:
    void init()
    {
        m_dir = std::make_unique<TempDataDir>();
        QVERIFY(m_dir->isValid());
        QDir().mkpath(m_dir->path() + u"/fs"_s);
        m_root = QFileInfo(m_dir->path() + u"/fs"_s).canonicalFilePath();
        auto database = Database::open(m_dir->dataFilePath(u"library.sqlite"_s));
        QVERIFY2(database, database ? "" : qPrintable(describe(database.error())));
        m_database = std::move(*database);
        m_volumes = std::make_unique<FakeVolumeSource>();
        m_clock.set(1'700'000'000);
        build();
    }

    void cleanup()
    {
        m_scans.reset();
        m_folders.reset();
        m_volumes.reset();
        m_database.reset();
        m_dir.reset();
    }

    void goneFileIsHiddenAndComesBack()
    {
        mountArsiv();
        const QString folder = makeDir(u"arsiv/Filmler"_s);
        touch(u"arsiv/Filmler/Matrix (1999).mkv"_s);
        touch(u"arsiv/Filmler/Elle (2016).mkv"_s);
        const qint64 id = addAndScan(folder);
        const qint64 movie = matchMovie(id, u"Matrix (1999).mkv"_s, 603);
        const auto before = file(id, u"Matrix (1999).mkv"_s);
        LibraryQueries queries(*m_database);
        QCOMPARE(queries.recentlyAdded(20)->size(), 2);

        QSignalSpy changed(m_folders.get(), &FolderService::foldersChanged);
        removeFile(u"arsiv/Filmler/Matrix (1999).mkv"_s);
        QVERIFY(rescan());
        QVERIFY(missing(id, u"Matrix (1999).mkv"_s));
        QVERIFY(!missing(id, u"Elle (2016).mkv"_s));
        QCOMPARE(m_folders->missingCount(), 1);
        QVERIFY(!changed.isEmpty());
        QCOMPARE(queries.recentlyAdded(20)->size(), 1);
        QCOMPARE(queries.gridItems(ShelfItem::Kind::Movie)->size(), 1);
        QVERIFY(queries.continueWatching(20)->isEmpty());
        QCOMPARE(count(u"playback_state"_s), 1);

        touch(u"arsiv/Filmler/Matrix (1999).mkv"_s);
        QVERIFY(rescan());
        const auto back = file(id, u"Matrix (1999).mkv"_s);
        QCOMPARE(back->id, before->id);
        QCOMPARE(back->presence, FilePresence::Present);
        QCOMPARE(back->movieId, std::optional(movie));
        QCOMPARE(m_folders->missingCount(), 0);
        QCOMPARE(queries.continueWatching(20)->constFirst().positionS, 600.0);

        // Everything deleted: an empty folder on a connected disk.
        removeFile(u"arsiv/Filmler/Matrix (1999).mkv"_s);
        removeFile(u"arsiv/Filmler/Elle (2016).mkv"_s);
        QVERIFY(rescan());
        QCOMPARE(m_folders->missingCount(), 2);
    }

    void nothingIsMarkedUnlessOnline_data()
    {
        QTest::addColumn<QString>("state");
        for (const char *state : {"offline", "other disk", "folder gone", "duplicate"}) {
            QTest::newRow(state) << QString::fromLatin1(state);
        }
    }

    void nothingIsMarkedUnlessOnline()
    {
        QFETCH(QString, state);
        mountArsiv();
        const QString folder = makeDir(u"arsiv/Filmler"_s);
        touch(u"arsiv/Filmler/Matrix (1999).mkv"_s);
        const qint64 id = addAndScan(folder);
        removeFile(u"arsiv/Filmler/Matrix (1999).mkv"_s);
        if (state == u"offline"_s) {
            m_volumes->unmount(fsPath(u"arsiv"_s));
        } else if (state == u"other disk"_s) {
            m_volumes->unmount(fsPath(u"arsiv"_s));
            m_volumes->mount(FakeVolumeSource::volume(u"0000-1111"_s, fsPath(u"arsiv"_s), u"ARSIV"_s));
        } else if (state == u"folder gone"_s) {
            QVERIFY(QDir().rmdir(folder));
        } else {
            mountArsiv(u"kopya"_s, 77);
        }
        m_folders->refresh();
        QVERIFY(m_folders->folder(id)->status != FolderStatus::Online);
        QVERIFY(rescan());
        m_scans->scanFolder(id);
        QVERIFY(waitIdle());
        QVERIFY(!missing(id, u"Matrix (1999).mkv"_s));
        QCOMPARE(m_folders->missingCount(), 0);
    }

    void diskThatGoesDuringTheScanMarksNothing()
    {
        mountArsiv();
        const QString folder = makeDir(u"arsiv/Filmler"_s);
        for (int i = 0; i < 4; ++i) {
            touch(u"arsiv/Filmler/Film %1 (2000).mkv"_s.arg(i));
        }
        const qint64 id = addAndScan(folder);
        removeFile(u"arsiv/Filmler/Film 0 (2000).mkv"_s);
        // At the last progress step, before the scan is finished.
        connect(m_scans.get(), &ScanService::scanStateChanged, this, [this] {
            const ScanState state = m_scans->scanState();
            if (state.running && state.total > 0 && state.done == state.total) {
                m_volumes->unmount(fsPath(u"arsiv"_s));
            }
        });
        QVERIFY(rescan());
        QVERIFY(m_folders->folder(id)->status != FolderStatus::Online);
        QVERIFY(!missing(id, u"Film 0 (2000).mkv"_s));
    }

    void onlyWhatIsReallyGone()
    {
        const QString root = makeDir(u"gone"_s);
        touch(u"gone/here.mkv"_s);
        touch(u"gone/Renamed.mkv"_s);
        touch(u"gone/closed/film.mkv"_s);
        QVERIFY(QFile::link(u"/nonexistent/film.mkv"_s, fsPath(u"gone/link.mkv"_s)));
        QVERIFY(QFile::link(u"/nonexistent/dir"_s, fsPath(u"gone/linkdir"_s)));
        const auto id = MissingFiles::rootId(root);
        QVERIFY(id.has_value());
        const QStringList found{u"here.mkv"_s, u"Renamed.mkv"_s};
        const QStringList candidates{u"a.mkv"_s,         u"no dir/b.mkv"_s, u"link.mkv"_s,
                                     u"linkdir/c.mkv"_s, u"renamed.mkv"_s,  u"closed/film.mkv"_s};
        QCOMPARE(MissingFiles::gone(root, id, candidates, found),
                 (QStringList{u"a.mkv"_s, u"no dir/b.mkv"_s, u"renamed.mkv"_s}));

        // No permission on the folder: nobody knows.
        const QString closed = fsPath(u"gone/closed"_s);
        QVERIFY(QFile::setPermissions(closed, {}));
        const bool asRoot = QFileInfo(closed).isReadable();
        const QStringList unreadable = MissingFiles::gone(root, id, {u"closed/other.mkv"_s}, found);
        QVERIFY(QFile::setPermissions(closed, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
        if (!asRoot) {
            QCOMPARE(unreadable, QStringList());
        }

        // Another directory at the path (the disk went): nothing is gone.
        QVERIFY(QDir().rename(root, fsPath(u"old"_s)));
        QCOMPARE(MissingFiles::gone(root, id, candidates, found), QStringList());
        makeDir(u"gone"_s);
        QCOMPARE(MissingFiles::gone(root, id, candidates, found), QStringList());
    }

    void episodes()
    {
        mountArsiv();
        const QString folder = makeDir(u"arsiv/Diziler"_s);
        const QString first = u"Dark/Season 1/Dark - S01E01.mkv"_s;
        const QString second = u"Dark/Season 1/Dark - S01E02.mkv"_s;
        touch(u"arsiv/Diziler/"_s + first);
        touch(u"arsiv/Diziler/"_s + second);
        const qint64 id = addAndScan(folder);
        MetadataRepository metadata(*m_database, m_clock);
        const qint64 series =
            *metadata.upsertSeries(SeriesRecord{.tmdbId = 70523, .title = u"Dark"_s, .metaLanguage = u"tr"_s});
        for (const auto &[path, episode] : {std::pair(first, 1), std::pair(second, 2)}) {
            QVERIFY(m_database->execute(
                u"INSERT INTO episodes (series_id, season, episode) VALUES (%1, 1, %2)"_s.arg(series).arg(episode)));
            QVERIFY(m_database->execute(u"UPDATE media_files SET match_state = 'matched', episode_id ="
                                        " (SELECT id FROM episodes WHERE episode = %1) WHERE id = %2"_s.arg(episode)
                                            .arg(file(id, path)->id)));
        }
        LibraryQueries queries(*m_database);
        removeFile(u"arsiv/Diziler/"_s + first);
        QVERIFY(rescan());
        QCOMPARE(queries.gridItems(ShelfItem::Kind::Series)->size(), 1);
        const auto left = queries.episodes(series, 1);
        QCOMPARE(left->size(), 1);
        QCOMPARE(left->constFirst().episode, 2);

        // The other one is renamed: the new file is an item of its own with something to play until it is matched.
        QVERIFY(QFile::rename(fsPath(u"arsiv/Diziler/"_s + second),
                              fsPath(u"arsiv/Diziler/Dark/Season 1/Dark S01E02 1080p.mkv"_s)));
        QVERIFY(rescan());
        const auto items = queries.gridItems(ShelfItem::Kind::Series);
        QCOMPARE(items->size(), 1);
        QVERIFY(items->constFirst().item.pending);
        QVERIFY(queries.firstPlayable(items->constFirst().item)->has_value());

        removeFile(u"arsiv/Diziler/Dark/Season 1/Dark S01E02 1080p.mkv"_s);
        QVERIFY(rescan());
        QVERIFY(queries.gridItems(ShelfItem::Kind::Series)->isEmpty());
        QVERIFY(queries.recentlyAdded(20)->isEmpty());
    }

    void removeMissingDeletesTheRecords()
    {
        mountArsiv();
        m_volumes->mount(FakeVolumeSource::volume(u"2222-BBBB"_s, fsPath(u"yedek"_s), u"YEDEK"_s));
        const QString folder = makeDir(u"arsiv/Filmler"_s);
        const QString spare = makeDir(u"yedek/Filmler"_s);
        for (const QString &name : {u"Gone (1999)"_s, u"Back (2000)"_s, u"Here (2001)"_s}) {
            touch(u"arsiv/Filmler/%1.mkv"_s.arg(name));
        }
        touch(u"yedek/Filmler/Offline (2002).mkv"_s);
        const qint64 id = addAndScan(folder);
        const qint64 spareId = addAndScan(spare);
        matchMovie(id, u"Gone (1999).mkv"_s, 1);
        matchMovie(id, u"Back (2000).mkv"_s, 2);
        matchMovie(id, u"Here (2001).mkv"_s, 3);
        matchMovie(spareId, u"Offline (2002).mkv"_s, 4);
        const QString copies = m_dir->dataFilePath(u"subtitles/%1"_s.arg(file(id, u"Gone (1999).mkv"_s)->id));
        QVERIFY(QDir().mkpath(copies));
        removeFile(u"arsiv/Filmler/Gone (1999).mkv"_s);
        removeFile(u"arsiv/Filmler/Back (2000).mkv"_s);
        removeFile(u"yedek/Filmler/Offline (2002).mkv"_s);
        QVERIFY(rescan());
        QCOMPARE(m_folders->missingCount(), 3);

        // The records of a disk that is not connected are not counted and stay; so does a file that is back.
        m_volumes->unmount(fsPath(u"yedek"_s));
        QCOMPARE(m_folders->missingCount(), 2);
        touch(u"arsiv/Filmler/Back (2000).mkv"_s);
        QCOMPARE(m_folders->cleanMissing(), QString());
        QVERIFY(waitIdle());
        QVERIFY(!file(id, u"Gone (1999).mkv"_s));
        QVERIFY(!QFileInfo::exists(copies));
        QCOMPARE(file(id, u"Back (2000).mkv"_s)->presence, FilePresence::Present);
        QVERIFY(missing(spareId, u"Offline (2002).mkv"_s));
        QCOMPARE(m_folders->missingCount(), 0);
        QCOMPARE(count(u"movies"_s), 3);
        QCOMPARE(count(u"playback_state"_s), 3);
        QVERIFY(QFileInfo::exists(fsPath(u"arsiv/Filmler/Here (2001).mkv"_s)));
    }
};

QTEST_MAIN(TestMissingFiles)
#include "tst_missing_files.moc"
