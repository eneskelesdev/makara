// SPDX-License-Identifier: GPL-3.0-or-later
// QA (T-012): independent acceptance checks of ScanService on real scratch directories, a FakeVolumeSource and a
// temporary database: disk unplugged in the middle of a scan (only whole batches written, nothing deleted), shutdown
// during a scan (database consistent after reopening), deleted / returning / renamed files, earlier rows and playback
// state untouched by later scans (US-003), NFR-08 with ctime and a read-only archive, unreadable subfolders, very long
// paths, Unicode (NFC / NFD) and non UTF-8 names, symbolic link loops, repeated scanRequested, and the v1 -> v2
// migration of a database holding data.
#include "Clock.h"
#include "Database.h"
#include "FakeVolumeSource.h"
#include "MediaNameParser.h"
#include "TempDataDir.h"
#include "library/FileWalker.h"
#include "library/FolderService.h"
#include "library/ScanService.h"
#include "platform/FileSystemProbe.h"
#include "repositories/FolderRepository.h"
#include "repositories/MediaFileRepository.h"
#include "repositories/MetadataRepository.h"

#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QSignalSpy>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QtTest>

#include <atomic>
#include <memory>

#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

using namespace Qt::StringLiterals;

namespace {

const QString kArsiv = u"5D0C3B2A-11F0-4D6E-B8A1-2F5C90D1AAAA"_s;
constexpr int kWaitMs = 30'000;

QString describe(const Error &error)
{
    return QString::fromLatin1(errorCodeName(error.code)) + u": "_s + error.detail;
}

// Name, size, mtime and ctime (ms) of every entry below `root`, hidden ones and directories included.
QStringList snapshotWithCtime(const QString &root)
{
    QStringList entries;
    QDirIterator it(root, QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot,
                    QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QFileInfo info = it.nextFileInfo();
        entries.append(QDir(root).relativeFilePath(info.filePath()) + u" "_s + QString::number(info.size()) + u" "_s +
                       QString::number(info.lastModified().toMSecsSinceEpoch()) + u" "_s +
                       QString::number(info.metadataChangeTime().toMSecsSinceEpoch()));
    }
    QFileInfo self(root);
    entries.append(u". "_s + QString::number(self.lastModified().toMSecsSinceEpoch()) + u" "_s +
                   QString::number(self.metadataChangeTime().toMSecsSinceEpoch()));
    entries.sort();
    return entries;
}

// Removes the entries of the open directory `dirFd` (closed here) with descriptor-relative POSIX calls only: Qt's
// removeRecursively() stops at names that are not valid UTF-8 (T-012 QA), and path-based calls fail beyond PATH_MAX.
// Directories are made accessible first; symbolic links are removed, never followed.
void removeEntriesAt(int dirFd)
{
    DIR *dir = ::fdopendir(dirFd);
    if (dir == nullptr) {
        ::close(dirFd);
        return;
    }
    QList<QByteArray> names;
    while (const dirent *entry = ::readdir(dir)) {
        const QByteArray name(entry->d_name);
        if (name != "." && name != "..") {
            names.append(name);
        }
    }
    for (const QByteArray &name : names) {
        struct stat st{};
        if (::fstatat(dirfd(dir), name.constData(), &st, AT_SYMLINK_NOFOLLOW) != 0) {
            continue;
        }
        if (S_ISDIR(st.st_mode)) {
            ::fchmodat(dirfd(dir), name.constData(), 0700, 0);
            const int child = ::openat(dirfd(dir), name.constData(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW);
            if (child >= 0) {
                removeEntriesAt(child);
            }
            ::unlinkat(dirfd(dir), name.constData(), AT_REMOVEDIR);
        } else {
            ::unlinkat(dirfd(dir), name.constData(), 0);
        }
    }
    ::closedir(dir);
}

void removeTreeRaw(const QByteArray &path)
{
    ::chmod(path.constData(), 0700);
    const int fd = ::open(path.constData(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW);
    if (fd >= 0) {
        removeEntriesAt(fd);
    }
    ::rmdir(path.constData());
}

bool touchRaw(const QByteArray &path, qint64 size = 5)
{
    const int fd = ::open(path.constData(), O_CREAT | O_WRONLY, 0644);
    if (fd < 0) {
        return false;
    }
    const bool ok = ::ftruncate(fd, size) == 0;
    ::close(fd);
    return ok;
}

QStringList walkedPaths(const QString &root)
{
    QStringList paths;
    for (const FoundFile &file : walkVideoFiles(root)) {
        paths.append(file.relPath);
    }
    return paths;
}

} // namespace

class TestScanServiceQa : public QObject
{
    Q_OBJECT

private:
    QString fsPath(const QString &relative) const { return QDir::cleanPath(m_root + u"/"_s + relative); }
    QString makeDir(const QString &relative) const
    {
        QDir().mkpath(fsPath(relative));
        return QFileInfo(fsPath(relative)).canonicalFilePath();
    }
    bool touch(const QString &relative, qint64 size = 5) const
    {
        QDir().mkpath(QFileInfo(fsPath(relative)).absolutePath());
        QFile file(fsPath(relative));
        return file.open(QIODevice::WriteOnly) && file.resize(size);
    }
    void mountArsiv(const QString &at = u"arsiv"_s)
    {
        m_volumes->mount(FakeVolumeSource::volume(kArsiv, fsPath(at), u"ARSIV"_s));
    }
    void build(int batchSize)
    {
        m_folders = std::make_unique<FolderService>(*m_database, *m_volumes, m_clock, RealFileSystemProbe::instance(),
                                                    FolderService::Options{});
        m_scans = std::make_unique<ScanService>(*m_database, *m_folders, m_clock,
                                                ScanService::Options{.batchSize = batchSize});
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
    qint64 addAndScan(const QString &path)
    {
        const auto added = m_folders->addFolder(path);
        if (!added || !waitIdle()) {
            return 0;
        }
        return added->id;
    }
    QStringList dump(const QStringList &tables = {u"library_folders"_s, u"volumes"_s, u"media_files"_s,
                                                  u"playback_state"_s, u"movies"_s, u"episodes"_s}) const
    {
        QStringList rows;
        for (const QString &table : tables) {
            auto query = m_database->execute(u"SELECT * FROM "_s + table + u" ORDER BY 1"_s);
            if (!query) {
                rows.append(u"ERROR "_s + describe(query.error()));
                continue;
            }
            while (query->next()) {
                QStringList values{table};
                for (int i = 0; i < query->record().count(); ++i) {
                    const QVariant value = query->value(i);
                    values.append(value.isNull() ? u"NULL"_s : value.toString());
                }
                rows.append(values.join(u'|'));
            }
        }
        return rows;
    }
    QVariant scalar(const QString &sql) const
    {
        auto query = m_database->execute(sql);
        return query && query->next() ? query->value(0) : QVariant();
    }
    QList<MediaFileRecord> files(qint64 folderId) const
    {
        auto listed = MediaFileRepository(*m_database, m_clock).listByFolder(folderId);
        return listed ? *listed : QList<MediaFileRecord>();
    }
    QStringList relPaths(qint64 folderId) const
    {
        QStringList paths;
        for (const MediaFileRecord &row : files(folderId)) {
            paths.append(row.relPath);
        }
        return paths;
    }
    std::optional<MediaFileRecord> file(qint64 folderId, const QString &relPath) const
    {
        auto found = MediaFileRepository(*m_database, m_clock).findByPath(folderId, relPath);
        return found ? *found : std::nullopt;
    }
    void addPlayback(qint64 fileId) const
    {
        QVERIFY(m_database->execute(
            u"INSERT INTO playback_state (file_id, position_s, duration_s, watched, last_played_at, audio_track, "
            u"subtitle_track, sub_delay_ms) VALUES (%1, 600.0, 7200.0, 0, 1700000100, 'aid:2', 'sid:1', 250)"_s.arg(
                fileId)));
    }

    std::unique_ptr<TempDataDir> m_dir;
    QString m_root;
    std::unique_ptr<Database> m_database;
    std::unique_ptr<FakeVolumeSource> m_volumes;
    ManualClock m_clock;
    std::unique_ptr<FolderService> m_folders;
    std::unique_ptr<ScanService> m_scans;
    QByteArray m_rawFile; // a file Qt cannot name (non UTF-8); removed with unlink() in cleanup()

    // Shared by the two "interrupted scan" tests: 5 earlier files (one matched by hand, one with a playback
    // position), then `count` new ones sorted after them. Returns the folder id.
    qint64 prepareInterruptedScan(int count, QStringList &before)
    {
        mountArsiv();
        const QString filmler = makeDir(u"arsiv/Filmler"_s);
        for (int i = 0; i < 5; ++i) {
            if (!touch(u"arsiv/Filmler/Eski %1 (2001).mkv"_s.arg(i))) {
                return 0;
            }
        }
        const qint64 id = addAndScan(filmler);
        if (id == 0 || files(id).size() != 5) {
            return 0;
        }
        const auto movie = MetadataRepository(*m_database, m_clock)
                               .upsertMovie(MovieRecord{.tmdbId = 1, .title = u"Eski"_s, .metaLanguage = u"tr"_s});
        if (!movie) {
            return 0;
        }
        if (!MediaFileRepository(*m_database, m_clock)
                 .setMatch(file(id, u"Eski 0 (2001).mkv"_s)->id,
                           MatchUpdate{.state = MatchState::Matched, .movieId = *movie, .manual = true})) {
            return 0;
        }
        addPlayback(file(id, u"Eski 1 (2001).mkv"_s)->id);
        before = dump();
        for (int i = 0; i < count; ++i) {
            if (!touch(u"arsiv/Filmler/Yeni %1 (2002).mkv"_s.arg(i, 5, 10, QChar(u'0')))) {
                return 0;
            }
        }
        return id;
    }

    // After an interrupted scan: earlier rows exactly as before, every new row belongs to a whole written batch
    // (rows = the first `done` files in path order), nothing missing, no scan time stored.
    void checkInterrupted(qint64 id, const QStringList &before, int done, int total)
    {
        QVERIFY2(done > 5 && done < total, qPrintable(u"done %1 of %2"_s.arg(done).arg(total)));
        QStringList after = dump();
        after.removeIf(
            [](const QString &row) { return row.startsWith(u"media_files|"_s) && row.contains(u"|Yeni "_s); });
        QCOMPARE(after, before); // earlier rows, playback, match, last_scan_at: unchanged
        QStringList expected;
        for (int i = 0; i < done - 5; ++i) {
            expected.append(u"Yeni %1 (2002).mkv"_s.arg(i, 5, 10, QChar(u'0')));
        }
        QStringList written = relPaths(id);
        written.removeIf([](const QString &path) { return path.startsWith(u"Eski "_s); });
        QCOMPARE(written.size(), expected.size());
        QCOMPARE(written, expected);
        QCOMPARE(scalar(u"SELECT count(*) FROM media_files WHERE presence <> 'present'"_s).toInt(), 0);
        QCOMPARE(scalar(u"PRAGMA integrity_check"_s).toString(), u"ok"_s);
        QVERIFY(!scalar(u"PRAGMA foreign_key_check"_s).isValid());
    }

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
        build(50);
    }

    void cleanup()
    {
        m_scans.reset();
        m_folders.reset();
        m_volumes.reset();
        m_database.reset();
        if (!m_rawFile.isEmpty()) {
            ::unlink(m_rawFile.constData());
            m_rawFile.clear();
        }
        // Restore permissions so the temporary tree can be deleted; odd (non UTF-8) names need POSIX removal.
        if (!m_root.isEmpty()) {
            removeTreeRaw(QFile::encodeName(m_root));
        }
        m_dir.reset();
    }

    // US-021 / US-033: the disk is unplugged after some batches were written. The scan stops; earlier rows, playback
    // and the manual match are untouched; the rows written are exactly the whole batches written before (no half
    // batch); nothing is deleted or marked missing; no scanFinished, no last_scan_at.
    void unpluggedMidScanKeepsWholeBatchesOnly()
    {
        QStringList before;
        const int count = 3000;
        const qint64 id = prepareInterruptedScan(count, before);
        QVERIFY(id > 0);
        QSignalSpy finished(m_scans.get(), &ScanService::scanFinished);
        int doneAtUnplug = -1;
        int total = 0;
        connect(m_scans.get(), &ScanService::scanStateChanged, this, [&] {
            const ScanState state = m_scans->scanState();
            if (doneAtUnplug < 0 && state.running && state.done >= 100) {
                doneAtUnplug = state.done;
                total = state.total;
                QVERIFY(m_volumes->unmount(fsPath(u"arsiv"_s)));
            }
        });
        m_scans->scanFolder(id);
        QVERIFY(waitIdle());
        QCOMPARE(finished.count(), 0);
        QCOMPARE(m_folders->folder(id)->status, FolderStatus::Offline);
        QCOMPARE(total, count + 5);
        checkInterrupted(id, before, doneAtUnplug, total);

        // Plugged in again: the next scan completes the folder without duplicates and keeps everything else.
        mountArsiv();
        m_scans->rescanAll();
        QVERIFY(waitIdle());
        QCOMPARE(finished.count(), 1);
        QCOMPARE(finished.first().at(1).toInt(), count + 5 - doneAtUnplug);
        QCOMPARE(files(id).size(), count + 5);
        QVERIFY(file(id, u"Eski 0 (2001).mkv"_s)->manualMatch);
        QCOMPARE(scalar(u"SELECT count(*) FROM playback_state"_s).toInt(), 1);
    }

    // The application quits while a scan runs (AppContext destroys ScanService first): the worker is cancelled and
    // awaited, the database reopens cleanly with only whole batches written.
    void shutdownMidScanLeavesConsistentDatabase()
    {
        QStringList before;
        const int count = 3000;
        const qint64 id = prepareInterruptedScan(count, before);
        QVERIFY(id > 0);
        int done = 0;
        int total = 0;
        connect(m_scans.get(), &ScanService::scanStateChanged, this, [&] {
            const ScanState state = m_scans->scanState();
            if (state.running) {
                done = state.done;
                total = state.total;
            }
        });
        m_scans->scanFolder(id);
        QElapsedTimer timer;
        timer.start();
        while (done < 100 && timer.elapsed() < kWaitMs) {
            QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
        }
        QVERIFY(done >= 100);
        QElapsedTimer stopping;
        stopping.start();
        m_scans.reset(); // as ~AppContext does
        QVERIFY2(stopping.elapsed() < 2000, qPrintable(QString::number(stopping.elapsed())));
        m_folders.reset();
        m_database.reset();
        auto reopened = Database::open(m_dir->dataFilePath(u"library.sqlite"_s));
        QVERIFY(reopened);
        m_database = std::move(*reopened);
        build(50);
        checkInterrupted(id, before, done, total);
    }

    // Deleted from an Online folder: the row is marked missing (T-042) and keeps its playback state and manual match;
    // the file coming back gets the same row (same id, added_at).
    void deletedAndReturningFileKeepsItsRow()
    {
        mountArsiv();
        const QString filmler = makeDir(u"arsiv/Filmler"_s);
        QVERIFY(touch(u"arsiv/Filmler/Matrix (1999).mkv"_s, 10));
        QVERIFY(touch(u"arsiv/Filmler/Elle (2016).mkv"_s, 10));
        const qint64 id = addAndScan(filmler);
        QVERIFY(id > 0);
        const auto matrix = file(id, u"Matrix (1999).mkv"_s);
        const auto movie = MetadataRepository(*m_database, m_clock)
                               .upsertMovie(MovieRecord{.tmdbId = 603, .title = u"Matrix"_s, .metaLanguage = u"tr"_s});
        QVERIFY(movie);
        QVERIFY(
            MediaFileRepository(*m_database, m_clock)
                .setMatch(matrix->id, MatchUpdate{.state = MatchState::Matched, .movieId = *movie, .manual = true}));
        addPlayback(matrix->id);
        const QStringList before = dump({u"playback_state"_s});

        QVERIFY(QFile::remove(fsPath(u"arsiv/Filmler/Matrix (1999).mkv"_s)));
        m_clock.advance(100);
        m_scans->rescanAll();
        QVERIFY(waitIdle());
        QCOMPARE(dump({u"playback_state"_s}), before);
        auto expected = *matrix;
        expected.presence = FilePresence::Missing;
        expected.matchState = MatchState::Matched;
        expected.unmatchedReason = UnmatchedReason::None;
        expected.movieId = *movie;
        expected.manualMatch = true;
        QCOMPARE(file(id, u"Matrix (1999).mkv"_s), std::optional(expected));

        // The file returns with another size / mtime.
        QVERIFY(touch(u"arsiv/Filmler/Matrix (1999).mkv"_s, 20));
        m_clock.advance(100);
        m_scans->rescanAll();
        QVERIFY(waitIdle());
        const auto back = file(id, u"Matrix (1999).mkv"_s);
        QVERIFY(back);
        QCOMPARE(back->id, matrix->id);
        QCOMPARE(back->addedAt, matrix->addedAt);
        QCOMPARE(back->presence, FilePresence::Present);
        QCOMPARE(back->sizeBytes, std::optional<qint64>(20));
        QVERIFY(back->manualMatch);
        QCOMPARE(back->movieId, std::optional<qint64>(*movie));
        QCOMPARE(scalar(u"SELECT position_s FROM playback_state WHERE file_id = %1"_s.arg(matrix->id)).toDouble(),
                 600.0);

        // Marked missing while the file is there unchanged (same size and mtime): the scan still brings it back.
        QVERIFY(MediaFileRepository(*m_database, m_clock).setPresence({matrix->id}, FilePresence::Missing));
        m_scans->rescanAll();
        QVERIFY(waitIdle());
        QCOMPARE(file(id, u"Matrix (1999).mkv"_s)->presence, FilePresence::Present);
        QCOMPARE(file(id, u"Matrix (1999).mkv"_s)->id, matrix->id);
        QCOMPARE(files(id).size(), 2);
    }

    // Renamed / moved inside the folder: keyed by rel_path, so the new path is a new pending row and the old row is
    // marked missing (T-042), with its match and playback state.
    void renamedFileBecomesANewRowAndTheOldOneIsKept()
    {
        mountArsiv();
        const QString filmler = makeDir(u"arsiv/Filmler"_s);
        QVERIFY(touch(u"arsiv/Filmler/Matrix (1999).mkv"_s));
        const qint64 id = addAndScan(filmler);
        const auto old = file(id, u"Matrix (1999).mkv"_s);
        QVERIFY(old);
        addPlayback(old->id);
        QVERIFY(QDir().mkpath(fsPath(u"arsiv/Filmler/Matrix (1999)"_s)));
        QVERIFY(QFile::rename(fsPath(u"arsiv/Filmler/Matrix (1999).mkv"_s),
                              fsPath(u"arsiv/Filmler/Matrix (1999)/The Matrix (1999).mkv"_s)));
        QSignalSpy finished(m_scans.get(), &ScanService::scanFinished);
        m_scans->rescanAll();
        QVERIFY(waitIdle());
        QCOMPARE(finished.first().at(1).toInt(), 1);
        QCOMPARE(relPaths(id), (QStringList{u"Matrix (1999).mkv"_s, u"Matrix (1999)/The Matrix (1999).mkv"_s}));
        auto expected = *old;
        expected.presence = FilePresence::Missing;
        QCOMPARE(file(id, u"Matrix (1999).mkv"_s), std::optional(expected));
        const auto moved = file(id, u"Matrix (1999)/The Matrix (1999).mkv"_s);
        QCOMPARE(moved->matchState, MatchState::Pending);
        QVERIFY(moved->id != old->id);
        QCOMPARE(scalar(u"SELECT file_id FROM playback_state"_s).toLongLong(), old->id);
    }

    // US-003: three scans in a row with nothing changed on disk: the database dump (all tables, all columns) is the
    // same except last_scan_at; scanFinished reports 0 added.
    void repeatedScansChangeNothing()
    {
        mountArsiv();
        const QString filmler = makeDir(u"arsiv/Filmler"_s);
        QVERIFY(touch(u"arsiv/Filmler/Matrix (1999).mkv"_s));
        QVERIFY(touch(u"arsiv/Filmler/Dark/Season 1/Dark - S01E01.mkv"_s));
        QVERIFY(touch(u"arsiv/Filmler/Ezel/Ezel 45. Bölüm.mkv"_s));
        QVERIFY(touch(u"arsiv/Filmler/Matrix (1999)/Trailers/Trailer.mkv"_s));
        QVERIFY(touch(u"arsiv/Filmler/rastgele.mp4"_s));
        const qint64 id = addAndScan(filmler);
        QVERIFY(id > 0);
        addPlayback(file(id, u"Matrix (1999).mkv"_s)->id);
        auto withoutScanTime = [this] {
            QStringList rows = dump();
            rows.removeIf([](const QString &row) { return row.startsWith(u"library_folders|"_s); });
            return rows;
        };
        const QStringList before = withoutScanTime();
        QSignalSpy finished(m_scans.get(), &ScanService::scanFinished);
        for (int round = 0; round < 3; ++round) {
            m_clock.advance(1000);
            m_scans->rescanAll();
            QVERIFY(waitIdle());
            QCOMPARE(withoutScanTime(), before);
        }
        QCOMPARE(finished.count(), 3);
        for (const QList<QVariant> &call : std::as_const(finished)) {
            QCOMPARE(call.at(1).toInt(), 0);
        }
        QCOMPARE(m_folders->folder(id)->lastScanAt, std::optional<qint64>(1'700'000'000 + 3000));
    }

    // NFR-08: names, sizes, mtimes and ctimes of everything in the archive (directories included) are unchanged, and
    // a read-only archive is scanned fully (no write is even attempted that could fail).
    void readOnlyArchiveIsScannedAndUntouched()
    {
        mountArsiv();
        const QString filmler = makeDir(u"arsiv/Filmler"_s);
        QVERIFY(touch(u"arsiv/Filmler/Film (2020).mkv"_s));
        QVERIFY(touch(u"arsiv/Filmler/Dark/Season 1/Dark - S01E01.mkv"_s));
        QVERIFY(touch(u"arsiv/Filmler/.gizli/a.mkv"_s));
        QVERIFY(touch(u"arsiv/Filmler/Film (2020).srt"_s));
        const QFileDevice::Permissions readOnly =
            QFileDevice::ReadOwner | QFileDevice::ExeOwner | QFileDevice::ReadGroup | QFileDevice::ExeGroup;
        for (const QString &dir : {u"arsiv/Filmler/Dark/Season 1"_s, u"arsiv/Filmler/Dark"_s, u"arsiv/Filmler/.gizli"_s,
                                   u"arsiv/Filmler"_s}) {
            QVERIFY(QFile::setPermissions(fsPath(dir), readOnly));
        }
        QTest::qWait(20); // ctime resolution
        const QStringList before = snapshotWithCtime(fsPath(u"arsiv"_s));
        const qint64 id = addAndScan(filmler);
        QVERIFY(id > 0);
        m_scans->rescanAll();
        QVERIFY(waitIdle());
        QCOMPARE(files(id).size(), 2);
        QCOMPARE(snapshotWithCtime(fsPath(u"arsiv"_s)), before);
    }

    // An unreadable subfolder (and an unreadable file) does not abort the scan; the rest is scanned and
    // scanFinished is emitted.
    void unreadableSubfolderDoesNotStopTheScan()
    {
        if (::geteuid() == 0) {
            QSKIP("root reads everything");
        }
        mountArsiv();
        const QString filmler = makeDir(u"arsiv/Filmler"_s);
        QVERIFY(touch(u"arsiv/Filmler/A (2001).mkv"_s));
        QVERIFY(touch(u"arsiv/Filmler/kilitli/Gizli (2002).mkv"_s));
        QVERIFY(touch(u"arsiv/Filmler/kilitli2/alt/Gizli (2003).mkv"_s));
        QVERIFY(touch(u"arsiv/Filmler/Z/Z (2004).mkv"_s));
        QVERIFY(touch(u"arsiv/Filmler/Okunmaz (2005).mkv"_s));
        QVERIFY(QFile::setPermissions(fsPath(u"arsiv/Filmler/kilitli"_s), QFileDevice::Permissions{}));
        QVERIFY(QFile::setPermissions(fsPath(u"arsiv/Filmler/kilitli2"_s), QFileDevice::WriteOwner)); // no r, no x
        QVERIFY(QFile::setPermissions(fsPath(u"arsiv/Filmler/Okunmaz (2005).mkv"_s), QFileDevice::Permissions{}));
        QSignalSpy finished(m_scans.get(), &ScanService::scanFinished);
        const qint64 id = addAndScan(filmler);
        QVERIFY(id > 0);
        QCOMPARE(finished.count(), 1);
        // The unreadable file is listed (its metadata is readable); the locked folders' files are not reachable.
        QCOMPARE(relPaths(id), (QStringList{u"A (2001).mkv"_s, u"Okunmaz (2005).mkv"_s, u"Z/Z (2004).mkv"_s}));
    }

    // Very long paths (~3.5 KB), Turkish letters, NFC and NFD spellings (two distinct files on Linux): rows keep the
    // exact names, the parse is right, and a second scan adds nothing (rel_path is stable).
    void longAndUnicodePathsAreStable()
    {
        mountArsiv();
        const QString filmler = makeDir(u"arsiv/Filmler"_s);
        QString deep;
        const QString segment = QString(200, u'd');
        while (fsPath(u"arsiv/Filmler/"_s + deep).size() < 3300) {
            deep += segment + u'/';
        }
        const QString longRel = deep + u"Uzun Film (2011).mkv"_s;
        QVERIFY(touch(u"arsiv/Filmler/"_s + longRel));
        QVERIFY(fsPath(u"arsiv/Filmler/"_s + longRel).size() > 3300);
        const QString nfc = u"Amélie (2001).mkv"_s;
        const QString nfd = u"Amélie (2001).mkv"_s;
        QVERIFY(nfc != nfd);
        QVERIFY(touch(u"arsiv/Filmler/"_s + nfc));
        QVERIFY(touch(u"arsiv/Filmler/"_s + nfd));
        const QString turkish = u"Şahsiyet/Sezon 1/Şahsiyet S01E02 Çağrı.mkv"_s;
        QVERIFY(touch(u"arsiv/Filmler/"_s + turkish));
        const qint64 id = addAndScan(filmler);
        QVERIFY(id > 0);
        QCOMPARE(files(id).size(), 4);
        const auto longRow = file(id, longRel);
        QVERIFY(longRow);
        QCOMPARE(longRow->parsedTitle, u"Uzun Film"_s);
        QCOMPARE(longRow->parsedYear, std::optional<int>(2011));
        QVERIFY(file(id, nfc));
        QVERIFY(file(id, nfd));
        QCOMPARE(file(id, nfc)->parsedTitle, file(id, nfd)->parsedTitle.normalized(QString::NormalizationForm_C));
        const auto sahsiyet = file(id, turkish);
        QVERIFY(sahsiyet);
        QCOMPARE(sahsiyet->parsedKind, ParsedKind::Episode);
        QCOMPARE(sahsiyet->parsedSeason, std::optional<int>(1));
        QCOMPARE(sahsiyet->parsedEpisode, std::optional<int>(2));

        const QList<MediaFileRecord> first = files(id);
        QSignalSpy finished(m_scans.get(), &ScanService::scanFinished);
        m_scans->rescanAll();
        QVERIFY(waitIdle());
        QCOMPARE(finished.first().at(1).toInt(), 0);
        QCOMPARE(files(id), first);
    }

    // A name that is not valid UTF-8 (a disk written by an old Latin-1 / Windows-1254 system): the other files of the
    // folder must not be lost (US-019); the odd file itself may be listed or left out, but consistently.
    // Qt 6.10.2's directory listing (QDirIterator, QDirListing, QDir::entryList) stops at such a name: every entry
    // readdir() returns after it is skipped. The bad name is created last (tmpfs lists the newest entry first).
    void nonUtf8NameDoesNotHideOtherFiles()
    {
        mountArsiv();
        const QString filmler = makeDir(u"arsiv/Filmler"_s);
        const QStringList good{u"A (2001).mkv"_s, u"Dizi/Dizi S01E01.mkv"_s, u"Normal (2002).mkv"_s};
        for (const QString &name : good) {
            QVERIFY(touch(u"arsiv/Filmler/"_s + name));
        }
        m_rawFile = QFile::encodeName(filmler) + "/Kara Sevda \xDE\xFE (2015).mkv"; // CP1254 "Şş"
        const int fd = ::open(m_rawFile.constData(), O_CREAT | O_WRONLY, 0644);
        QVERIFY(fd >= 0);
        QCOMPARE(::write(fd, "12345", 5), ssize_t(5));
        ::close(fd);
        const qint64 id = addAndScan(filmler);
        QVERIFY(id > 0);
        const QList<MediaFileRecord> first = files(id);
        qInfo() << "rows for a folder with a non UTF-8 name:" << relPaths(id);
        for (const MediaFileRecord &row : first) {
            QVERIFY2(QFileInfo::exists(filmler + u"/"_s + row.relPath),
                     qPrintable(u"row does not point at a file: "_s + row.relPath));
        }
        QSignalSpy finished(m_scans.get(), &ScanService::scanFinished);
        m_scans->rescanAll();
        QVERIFY(waitIdle());
        QCOMPARE(finished.first().at(1).toInt(), 0);
        QCOMPARE(files(id), first);
        QStringList found = relPaths(id);
        found.removeIf([](const QString &path) { return path.startsWith(u"Kara Sevda"_s); });
        QCOMPARE(found, good);
    }

    // Symbolic link loops (to the folder itself, to a parent, mutual links) end; every real file once.
    void symbolicLinkLoopsEnd()
    {
        mountArsiv();
        const QString filmler = makeDir(u"arsiv/Filmler"_s);
        QVERIFY(touch(u"arsiv/Filmler/A/Film A (2001).mkv"_s));
        QVERIFY(touch(u"arsiv/Filmler/B/Film B (2002).mkv"_s));
        QVERIFY(QFile::link(filmler, fsPath(u"arsiv/Filmler/A/kendisi"_s)));
        QVERIFY(QFile::link(fsPath(u"arsiv"_s), fsPath(u"arsiv/Filmler/B/ust"_s)));
        QVERIFY(QFile::link(fsPath(u"arsiv/Filmler/B"_s), fsPath(u"arsiv/Filmler/A/b"_s)));
        QVERIFY(QFile::link(fsPath(u"arsiv/Filmler/A"_s), fsPath(u"arsiv/Filmler/B/a"_s)));
        QSignalSpy finished(m_scans.get(), &ScanService::scanFinished);
        const qint64 id = addAndScan(filmler);
        QVERIFY(id > 0);
        QCOMPARE(finished.count(), 1);
        QCOMPARE(relPaths(id), (QStringList{u"A/Film A (2001).mkv"_s, u"B/Film B (2002).mkv"_s}));
    }

    // Folders.scanRequested fired many times while the folder is being scanned: one more scan at most, never two in
    // parallel; a queued folder that is removed is dropped.
    void repeatedScanRequestsAreCoalesced()
    {
        mountArsiv();
        const QString filmler = makeDir(u"arsiv/Filmler"_s);
        const QString diziler = makeDir(u"arsiv/Diziler"_s);
        for (int i = 0; i < 300; ++i) {
            QVERIFY(touch(u"arsiv/Filmler/Film %1 (2001).mkv"_s.arg(i)));
        }
        QVERIFY(touch(u"arsiv/Diziler/Dizi.S01E01.mkv"_s));
        const qint64 a = addAndScan(filmler);
        const qint64 b = addAndScan(diziler);
        QVERIFY(a > 0 && b > 0);
        int maxRunning = 0;
        int running = 0;
        QSignalSpy finished(m_scans.get(), &ScanService::scanFinished);
        connect(m_scans.get(), &ScanService::scanStateChanged, this, [&] {
            running = m_scans->scanState().running ? 1 : 0;
            maxRunning = std::max(maxRunning, running);
        });
        for (int i = 0; i < 20; ++i) {
            emit m_folders->scanRequested(a);
        }
        emit m_folders->scanRequested(b);
        QCOMPARE(m_scans->scanState().queued, 2);
        QVERIFY(m_folders->removeFolder(b)); // queued, then removed: dropped
        const int queuedAfterRemoval = m_scans->scanState().queued;
        QVERIFY(waitIdle());
        QCOMPARE(finished.count(), 2);
        QCOMPARE(finished.at(0).at(0).toLongLong(), a);
        QCOMPARE(finished.at(1).at(0).toLongLong(), a);
        QCOMPARE(maxRunning, 1);
        QCOMPARE(files(a).size(), 300);
        QCOMPARE(scalar(u"SELECT count(*) FROM media_files"_s).toInt(), 300);
        // scanState.queued follows the queue (T-016 shows it): the removed folder no longer waits.
        QCOMPARE(queuedAfterRemoval, 1);
    }

    // --- Fix round 1 (POSIX FileWalker) regression checks ---

    // Every kind of invalid UTF-8 (CP1254 bytes, overlong, UTF-16 surrogate, truncated, lone continuation, beyond
    // U+10FFFF, 5-byte form) is skipped with one warning each; a name starting with U+FEFF is skipped with its own
    // warning (it cannot round trip through SQLite); every other valid name (4-byte emoji, literal U+FFFD, Turkish
    // letters) is listed, and its relPath round-trips to the exact bytes on disk (the row can be played).
    void invalidUtf8VariantsAreSkippedAndValidNamesRoundTrip()
    {
        const QString filmler = makeDir(u"arsiv/Filmler"_s);
        const QByteArray root = QFile::encodeName(filmler);
        const QList<QByteArray> invalid{
            "Bad1 \xDE\xFE (2001).mkv",
            "Bad2 \xC0\xAF (2002).mkv",
            "Bad3 \xED\xA0\x80 (2003).mkv",
            "Bad4 (2004) \xE2\x82.mkv",
            "Bad5 \x80 (2005).mkv",
            "Bad6 \xF4\x90\x80\x80 (2006).mkv",
            "Bad7 \xF8\x88\x80\x80\x80 (2007).mkv",
            "Bad8 \xFF (2008).mkv",
        };
        const QList<QByteArray> valid{
            "Good1 \xF0\x9F\x8E\xAC (2011).mkv",  // U+1F3AC
            "Good2 \xEF\xBF\xBD (2012).mkv",      // a literal U+FFFD
            "Good4 \xC5\x9E\xC4\xB1k (2014).mkv", // "Şık"
        };
        for (const QByteArray &name : invalid) {
            QVERIFY(touchRaw(root + '/' + name));
            QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u"not valid UTF-8.*Bad%1 "_s.arg(name.at(3))));
        }
        for (const QByteArray &name : valid) {
            QVERIFY(touchRaw(root + '/' + name));
        }
        QVERIFY(touchRaw(root + "/\xEF\xBB\xBF"
                                "Bom (2013).mkv"));
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u"starts with U\\+FEFF.*%EF%BB%BFBom "_s));
        const QList<FoundFile> found = walkVideoFiles(filmler);
        QCOMPARE(found.size(), valid.size());
        QSet<QByteArray> bytes;
        for (const FoundFile &file : found) {
            const QByteArray encoded = QFile::encodeName(file.relPath);
            bytes.insert(encoded);
            QVERIFY2(QFileInfo::exists(filmler + u"/"_s + file.relPath), qPrintable(file.relPath));
        }
        QCOMPARE(bytes, QSet<QByteArray>(valid.begin(), valid.end()));
    }

    // A directory whose name is not valid UTF-8 (with a subtree) and a non UTF-8 symbolic link: skipped with a
    // warning; the sibling directories before and after it are scanned, and the rows are stable on a second scan.
    void nonUtf8DirectoryAndLinkDoNotHideSiblings()
    {
        mountArsiv();
        const QString diziler = makeDir(u"arsiv/Diziler"_s);
        QVERIFY(touch(u"arsiv/Diziler/A Dizi/A Dizi S01E01.mkv"_s));
        QVERIFY(touch(u"arsiv/Diziler/Z Dizi/Sezon 1/Z Dizi S01E01.mkv"_s));
        QVERIFY(touch(u"arsiv/Diziler/Kok (2000).mkv"_s));
        const QByteArray root = QFile::encodeName(diziler);
        QCOMPARE(::mkdir(root + "/Ask-i Memnu \xFD", 0755), 0);
        QCOMPARE(::mkdir(root + "/Ask-i Memnu \xFD/Sezon 1", 0755), 0);
        QVERIFY(touchRaw(root + "/Ask-i Memnu \xFD/Sezon 1/Ask-i Memnu S01E01.mkv"));
        QCOMPARE(::symlink((root + "/A Dizi").constData(), (root + "/Link \xFE").constData()), 0);
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u"not valid UTF-8.*Ask-i Memnu %FD"_s));
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u"not valid UTF-8.*Link %FE"_s));
        const qint64 id = addAndScan(diziler);
        QVERIFY(id > 0);
        const QStringList expected{u"A Dizi/A Dizi S01E01.mkv"_s, u"Kok (2000).mkv"_s,
                                   u"Z Dizi/Sezon 1/Z Dizi S01E01.mkv"_s};
        QCOMPARE(relPaths(id), expected);
        const QList<MediaFileRecord> first = files(id);
        QSignalSpy finished(m_scans.get(), &ScanService::scanFinished);
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u"not valid UTF-8.*Ask-i Memnu %FD"_s));
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u"not valid UTF-8.*Link %FE"_s));
        m_scans->rescanAll();
        QVERIFY(waitIdle());
        QCOMPARE(finished.count(), 1);
        QCOMPARE(finished.first().at(1).toInt(), 0);
        QCOMPARE(files(id), first);
    }

    // Symbolic links: to a file and to a directory outside the folder (followed, reported under the link path), two
    // links to the same outside directory (reported once, under the first link name, stable), a link to a hidden
    // directory, broken links (file and directory), a self link (ELOOP), and a library root that is itself a link.
    void symbolicLinksOfEveryKind()
    {
        const QString filmler = makeDir(u"arsiv/Filmler"_s);
        QVERIFY(touch(u"arsiv/Filmler/Gercek (2001).mkv"_s));
        QVERIFY(touch(u"arsiv/Filmler/.gizli/Saklı (2002).mkv"_s));
        QVERIFY(touch(u"dis/Belgesel/Doc (2003).mkv"_s));
        QVERIFY(touch(u"dis/Tek (2004).mkv"_s));
        QVERIFY(QFile::link(fsPath(u"dis/Tek (2004).mkv"_s), fsPath(u"arsiv/Filmler/Tek (2004).mkv"_s)));
        QVERIFY(QFile::link(fsPath(u"dis/Belgesel"_s), fsPath(u"arsiv/Filmler/b-bag"_s)));
        QVERIFY(QFile::link(fsPath(u"dis/Belgesel"_s), fsPath(u"arsiv/Filmler/a-bag"_s)));
        QVERIFY(QFile::link(fsPath(u"arsiv/Filmler/.gizli"_s), fsPath(u"arsiv/Filmler/Gorunur"_s)));
        QVERIFY(QFile::link(fsPath(u"yok.mkv"_s), fsPath(u"arsiv/Filmler/Kirik (2005).mkv"_s)));
        QVERIFY(QFile::link(fsPath(u"yok-dizin"_s), fsPath(u"arsiv/Filmler/kirik-dizin"_s)));
        QCOMPARE(::symlink("Kendi (2006).mkv", QFile::encodeName(fsPath(u"arsiv/Filmler/Kendi (2006).mkv"_s))), 0);
        QCOMPARE(::mkfifo(QFile::encodeName(fsPath(u"arsiv/Filmler/Fifo (2007).mkv"_s)).constData(), 0644), 0);

        const QStringList expected{
            u"Gercek (2001).mkv"_s,
            u"Gorunur/Saklı (2002).mkv"_s,
            u"Tek (2004).mkv"_s,
            u"a-bag/Doc (2003).mkv"_s,
        };
        QCOMPARE(walkedPaths(filmler), expected);
        QCOMPARE(walkedPaths(filmler), expected); // stable
        // The root reached through a link: same relative paths.
        QVERIFY(QFile::link(filmler, fsPath(u"kok-bag"_s)));
        QCOMPARE(walkedPaths(fsPath(u"kok-bag"_s)), expected);
        // A link to a file inside the folder is a second entry for the same file (documented, not deduplicated).
        QVERIFY(QFile::link(fsPath(u"arsiv/Filmler/Gercek (2001).mkv"_s), fsPath(u"arsiv/Filmler/Kopya (2001).mkv"_s)));
        QCOMPARE(walkedPaths(filmler).size(), expected.size() + 1);
    }

    // A directory that is readable but not searchable (r--): its names can be listed but not stat'ed; the walk goes
    // on. And a directory with only search permission (--x): cannot be listed, warning, the walk goes on.
    void readableButNotSearchableDirectory()
    {
        if (::geteuid() == 0) {
            QSKIP("root reads everything");
        }
        const QString filmler = makeDir(u"arsiv/Filmler"_s);
        QVERIFY(touch(u"arsiv/Filmler/A (2001).mkv"_s));
        QVERIFY(touch(u"arsiv/Filmler/rOnly/B (2002).mkv"_s));
        QVERIFY(touch(u"arsiv/Filmler/xOnly/C (2003).mkv"_s));
        QVERIFY(touch(u"arsiv/Filmler/Z/D (2004).mkv"_s));
        QVERIFY(QFile::setPermissions(fsPath(u"arsiv/Filmler/rOnly"_s), QFileDevice::ReadOwner));
        QVERIFY(QFile::setPermissions(fsPath(u"arsiv/Filmler/xOnly"_s), QFileDevice::ExeOwner));
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u"^cannot read folder .*xOnly"_s));
        const QStringList found = walkedPaths(filmler);
        qInfo() << "r-- / --x directories:" << found;
        QVERIFY(found.contains(u"A (2001).mkv"_s));
        QVERIFY(found.contains(u"Z/D (2004).mkv"_s));
        QVERIFY(!found.contains(u"xOnly/C (2003).mkv"_s));
    }

    // Very deep trees: 400 nested short directories (well below PATH_MAX) are walked; a file whose absolute path is
    // longer than PATH_MAX (4096) cannot be opened by any path-based API (nor played by mpv): the walk does not crash
    // or loop, the rest of the folder is listed.
    void veryDeepAndOverlongPaths()
    {
        const QString filmler = makeDir(u"arsiv/Filmler"_s);
        QVERIFY(touch(u"arsiv/Filmler/A (2001).mkv"_s));
        QString deep;
        for (int i = 0; i < 400; ++i) {
            deep += u"d/"_s;
        }
        QVERIFY(touch(u"arsiv/Filmler/"_s + deep + u"Derin (2002).mkv"_s));
        // Overlong: built with mkdirat()/openat() relative to directory descriptors.
        const QByteArray segment(250, 'u');
        int fd = ::open(QFile::encodeName(filmler).constData(), O_RDONLY | O_DIRECTORY);
        QVERIFY(fd >= 0);
        QCOMPARE(::mkdirat(fd, "uzun", 0755), 0);
        int next = ::openat(fd, "uzun", O_RDONLY | O_DIRECTORY);
        ::close(fd);
        fd = next;
        int length = filmler.size() + 5;
        while (length < 4300) {
            QCOMPARE(::mkdirat(fd, segment.constData(), 0755), 0);
            next = ::openat(fd, segment.constData(), O_RDONLY | O_DIRECTORY);
            ::close(fd);
            QVERIFY(next >= 0);
            fd = next;
            length += segment.size() + 1;
        }
        const int file = ::openat(fd, "Uzun (2003).mkv", O_CREAT | O_WRONLY, 0644);
        QVERIFY(file >= 0);
        ::close(file);
        ::close(fd);
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u"^cannot read folder .*uuu"_s));
        QElapsedTimer timer;
        timer.start();
        const QStringList found = walkedPaths(filmler);
        QVERIFY(timer.elapsed() < 10'000);
        QCOMPARE(found, (QStringList{u"A (2001).mkv"_s, deep + u"Derin (2002).mkv"_s}));
    }

    // Hidden entries, also with a name that is not valid UTF-8 (skipped silently, no warning), and hidden files at
    // every depth; a dot in the middle of a name is not hidden.
    void hiddenEntriesAtEveryDepth()
    {
        const QString filmler = makeDir(u"arsiv/Filmler"_s);
        QVERIFY(touch(u"arsiv/Filmler/.Film (2001).mkv"_s));
        QVERIFY(touch(u"arsiv/Filmler/.Trash-1000/files/Silinen (2002).mkv"_s));
        QVERIFY(touch(u"arsiv/Filmler/Dizi/Sezon 1/._Dizi S01E01.mkv"_s)); // macOS resource fork
        QVERIFY(touch(u"arsiv/Filmler/Dizi/Sezon 1/Dizi S01E01.mkv"_s));
        QVERIFY(touch(u"arsiv/Filmler/Mr. Robot/Mr.Robot.S01E01.mkv"_s));
        QVERIFY(touchRaw(QFile::encodeName(filmler) + "/.gizli \xFE.mkv"));
        QTest::failOnWarning(QRegularExpression(u"not valid UTF-8"_s));
        QCOMPARE(walkedPaths(filmler),
                 (QStringList{u"Dizi/Sezon 1/Dizi S01E01.mkv"_s, u"Mr. Robot/Mr.Robot.S01E01.mkv"_s}));
    }

    // Cancelling from another thread while a large tree is walked stops promptly.
    void cancellationFromAnotherThreadIsPrompt()
    {
        const QString filmler = makeDir(u"arsiv/Filmler"_s);
        for (int d = 0; d < 100; ++d) {
            for (int f = 0; f < 50; ++f) {
                QVERIFY(touch(u"arsiv/Filmler/D%1/F%2 (2001).mkv"_s.arg(d).arg(f), 0));
            }
        }
        std::atomic<bool> stop{true};
        QElapsedTimer timer;
        timer.start();
        const QList<FoundFile> none = walkVideoFiles(filmler, [&stop] { return stop.load(); });
        QVERIFY(none.isEmpty());
        QVERIFY(timer.elapsed() < 100);
        stop = false;
        QCOMPARE(walkVideoFiles(filmler, [&stop] { return stop.load(); }).size(), 5000);
    }

    // Fix round 1, bug 2: removing a queued folder publishes the new queue length right away (scanStateChanged).
    void removingAQueuedFolderPublishesTheQueueLength()
    {
        mountArsiv();
        const QString filmler = makeDir(u"arsiv/Filmler"_s);
        const QString diziler = makeDir(u"arsiv/Diziler"_s);
        const QString belgesel = makeDir(u"arsiv/Belgesel"_s);
        for (int i = 0; i < 2000; ++i) {
            QVERIFY(touch(u"arsiv/Filmler/Film %1 (2001).mkv"_s.arg(i)));
        }
        const qint64 a = addAndScan(filmler);
        const qint64 b = addAndScan(diziler);
        const qint64 c = addAndScan(belgesel);
        QVERIFY(a > 0 && b > 0 && c > 0);
        m_scans->scanFolder(a);
        m_scans->scanFolder(b);
        m_scans->scanFolder(c);
        QCOMPARE(m_scans->scanState().queued, 2);
        QSignalSpy changed(m_scans.get(), &ScanService::scanStateChanged);
        QVERIFY(m_folders->removeFolder(c));
        QVERIFY(changed.count() >= 1);
        QCOMPARE(m_scans->scanState().queued, 1);
        QVERIFY(m_folders->removeFolder(b));
        QCOMPARE(m_scans->scanState().queued, 0);
        QVERIFY(waitIdle());
        QCOMPARE(m_scans->scanState().queued, 0);
        QVERIFY(!m_scans->scanState().running);
    }

    // A name starting with U+FEFF (BOM) next to the same name without it: both are real files on disk. SQLite drops a
    // leading U+FEFF from text bound as UTF-16 (Qt's driver), so such a name cannot round trip through the database:
    // it is skipped with a warning (orchestrator decision, T-012 fix round 2). Every row must point at an existing
    // file and the two files must not be merged into one row.
    void nameWithLeadingBomIsSkippedWithAWarning()
    {
        mountArsiv();
        const QString filmler = makeDir(u"arsiv/Filmler"_s);
        const QByteArray root = QFile::encodeName(filmler);
        QVERIFY(touchRaw(root + "/\xEF\xBB\xBF"
                                "Film (2001).mkv",
                         7));
        QVERIFY(touchRaw(root + "/Film (2001).mkv", 5));
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u"starts with U\\+FEFF.*%EF%BB%BFFilm"_s));
        const qint64 id = addAndScan(filmler);
        QVERIFY(id > 0);
        for (const MediaFileRecord &row : files(id)) {
            QVERIFY2(QFileInfo::exists(filmler + u"/"_s + row.relPath), qPrintable(row.relPath));
        }
        QCOMPARE(relPaths(id), QStringList{u"Film (2001).mkv"_s});
        QCOMPARE(files(id).constFirst().sizeBytes, std::optional<qint64>(5));
    }

    // Migration: a v1 database (T-006 schema) holding data in every table opens as v2 without losing anything; the
    // new columns are 0; foreign keys and integrity hold; a scan on the upgraded database keeps the old rows.
    void v1DatabaseWithDataUpgradesWithoutLoss()
    {
        m_scans.reset();
        m_folders.reset();
        m_database.reset();
        const QString v1Dir = m_dir->path() + u"/migrations-v1"_s;
        QVERIFY(QDir().mkpath(v1Dir));
        QVERIFY(QFile::copy(u":/migrations/0001_initial.sql"_s, v1Dir + u"/0001_initial.sql"_s));
        const QString path = m_dir->dataFilePath(u"v1.sqlite"_s);
        const QString filmler = makeDir(u"yol/Filmler"_s);
        QVERIFY(touch(u"yol/Filmler/Matrix (1999).mkv"_s, 10));
        QVERIFY(touch(u"yol/Filmler/Ezel/Ezel 45. Bölüm.mkv"_s, 10));
        const qint64 mtime = QFileInfo(filmler + u"/Matrix (1999).mkv"_s).lastModified().toSecsSinceEpoch();
        const qint64 ezelMtime = QFileInfo(filmler + u"/Ezel/Ezel 45. Bölüm.mkv"_s).lastModified().toSecsSinceEpoch();
        const QStringList v1Tables{u"volumes"_s,
                                   u"library_folders"_s,
                                   u"movies"_s,
                                   u"series"_s,
                                   u"episodes"_s,
                                   u"genres"_s,
                                   u"movie_genres"_s,
                                   u"series_genres"_s,
                                   u"media_files"_s,
                                   u"playback_state"_s,
                                   u"series_continue_hidden"_s,
                                   u"external_subtitles"_s};
        QStringList before;
        {
            auto db = Database::open(path, Database::Options{.migrationsDir = v1Dir});
            QVERIFY(db);
            QCOMPARE((*db)->schemaVersion(), 1);
            const QStringList inserts{
                u"INSERT INTO volumes VALUES ('1111-AAAA', 'ARSIV', '/media/u/ARSIV', 5)"_s,
                u"INSERT INTO library_folders (id, identity_mode, rel_path, last_abs_path, added_at, last_scan_at) "
                u"VALUES (1, 'path', '%1', '%1', 10, 20)"_s.arg(filmler),
                u"INSERT INTO library_folders (id, identity_mode, volume_uuid, rel_path, last_abs_path, added_at) "
                u"VALUES (2, 'uuid', '1111-AAAA', '/Diziler', '/media/u/ARSIV/Diziler', 11)"_s,
                u"INSERT INTO movies (id, tmdb_id, title, year, meta_language) VALUES (7, 603, 'Matrix', 1999, 'tr')"_s,
                u"INSERT INTO series (id, tmdb_id, title, meta_language) VALUES (3, 100, 'Ezel', 'tr')"_s,
                u"INSERT INTO episodes (id, series_id, season, episode, title) VALUES (9, 3, 2, 45, 'B45')"_s,
                u"INSERT INTO genres VALUES (28, 'Aksiyon')"_s,
                u"INSERT INTO movie_genres VALUES (7, 28)"_s,
                u"INSERT INTO series_genres VALUES (3, 28)"_s,
                u"INSERT INTO media_files (id, folder_id, rel_path, size_bytes, mtime, added_at, parsed_kind, "
                u"parsed_title, parsed_year, match_state, movie_id) VALUES (1, 1, 'Matrix (1999).mkv', 10, %1, 30, "
                u"'movie', 'Matrix', 1999, 'matched', 7)"_s.arg(mtime),
                u"INSERT INTO media_files (id, folder_id, rel_path, size_bytes, mtime, added_at, parsed_kind, "
                u"parsed_title, parsed_season, parsed_episode, series_group_key, match_state, manual_match, "
                u"episode_id) VALUES (2, 1, 'Ezel/Ezel 45. Bölüm.mkv', 10, %1, 31, 'episode', 'Ezel', 1, 45, "
                u"'ezel|Ezel', 'matched', 1, 9)"_s.arg(ezelMtime),
                u"INSERT INTO media_files (id, folder_id, rel_path, size_bytes, mtime, added_at, presence, "
                u"parsed_kind, match_state, unmatched_reason) VALUES (3, 2, 'x.mkv', 1, 1, 32, 'missing', "
                u"'unknown', 'unmatched', 'parse_failed')"_s,
                u"INSERT INTO playback_state (file_id, position_s, duration_s, watched, last_played_at, "
                u"sub_delay_ms) VALUES (1, 600.5, 8160, 0, 40, -250)"_s,
                u"INSERT INTO series_continue_hidden VALUES (3, 50)"_s,
                u"INSERT INTO external_subtitles (id, file_id, stored_path, source, added_at) "
                u"VALUES (1, 1, 'subtitles/1/a.srt', 'file', 60)"_s,
            };
            for (const QString &sql : inserts) {
                auto done = (*db)->execute(sql);
                QVERIFY2(done, done ? "" : qPrintable(describe(done.error()) + u" in "_s + sql));
            }
            m_database = std::move(*db);
            before = dump(v1Tables);
            m_database.reset();
        }
        QVERIFY(!before.join(u'\n').contains(u"ERROR"_s));

        auto upgraded = Database::open(path);
        QVERIFY2(upgraded, upgraded ? "" : qPrintable(describe(upgraded.error())));
        m_database = std::move(*upgraded);
        QCOMPARE(m_database->schemaVersion(), 5);
        QCOMPARE(scalar(u"PRAGMA integrity_check"_s).toString(), u"ok"_s);
        QVERIFY(!scalar(u"PRAGMA foreign_key_check"_s).isValid());
        // v1 columns of every table unchanged (media_files got two more columns at the end in v2, library_folders one
        // in v3, T-051).
        QStringList after = dump(v1Tables);
        for (QString &row : after) {
            if (row.startsWith(u"media_files|"_s)) {
                QVERIFY2(row.endsWith(u"|0|0"_s), qPrintable(row));
                row.chop(4);
            } else if (row.startsWith(u"library_folders|"_s)) {
                QVERIFY2(row.endsWith(u"|0"_s), qPrintable(row));
                row.chop(2);
            }
        }
        QCOMPARE(after, before);

        // A scan on the upgraded database: unchanged files keep their rows (parsed again since parser_version is 0,
        // T-051, with the same result; manual and automatic matches, playback kept); the offline uuid folder is not
        // touched.
        build(50);
        QCOMPARE(m_folders->folder(1)->status, FolderStatus::Online);
        QSignalSpy finished(m_scans.get(), &ScanService::scanFinished);
        m_scans->rescanAll();
        QVERIFY(waitIdle());
        QCOMPARE(finished.count(), 1);
        QCOMPARE(finished.first().at(1).toInt(), 0);
        QStringList scanned = dump(v1Tables);
        scanned.removeIf([](const QString &row) { return row.startsWith(u"library_folders|1|"_s); });
        QStringList expected = after;
        expected.removeIf([](const QString &row) { return row.startsWith(u"library_folders|1|"_s); });
        for (QString &row : scanned) {
            if (row.startsWith(u"media_files|"_s)) {
                row.chop(4);
            } else if (row.startsWith(u"library_folders|"_s)) {
                row.chop(2);
            }
        }
        QCOMPARE(scanned, expected);
    }
    // QA (T-051): parser_version below kMediaNameParserVersion parses unchanged files again. Rows whose parse stays
    // the same keep every column (unmatched reason, episode state, playback), only the changed parse goes back to
    // pending, a manual row is not touched at all (even though its new parse would differ), addedCount is 0 with no
    // new file, the archive gets no write (names, sizes, mtimes, ctimes), and the next scan skips unchanged files.
    void qaReparseTouchesOnlyChangedAutomaticRows()
    {
        mountArsiv();
        const QString filmler = makeDir(u"arsiv/Filmler"_s);
        const QString ultra = u"Ultra 4K (2019)/Ultra 4K (2019).mkv"_s;
        const QString manual = u"Planet Earth II 4K (2016).mkv"_s; // Unknown before T-051, Movie 2016 now
        QVERIFY(touch(u"arsiv/Filmler/"_s + ultra));
        QVERIFY(touch(u"arsiv/Filmler/"_s + manual));
        QVERIFY(touch(u"arsiv/Filmler/Matrix (1999).mkv"_s));
        QVERIFY(touch(u"arsiv/Filmler/Dark/Season 1/Dark - S01E01.mkv"_s));
        QVERIFY(touch(u"arsiv/Filmler/rastgele.mp4"_s));
        const qint64 id = addAndScan(filmler);
        QVERIFY(id > 0);
        QCOMPARE(files(id).size(), 5);
        QCOMPARE(scalar(u"SELECT parser_version FROM library_folders WHERE id = %1"_s.arg(id)).toInt(),
                 kMediaNameParserVersion);

        // The state an older parser left: Ultra without a year (matched), Planet Earth II unknown but matched by
        // hand; Matrix searched without a result, Dark ambiguous (same parse now: states must stay).
        const auto movie =
            MetadataRepository(*m_database, m_clock)
                .upsertMovie(MovieRecord{.tmdbId = 990001, .title = u"Ultra"_s, .metaLanguage = u"tr"_s});
        QVERIFY(movie);
        MediaFileRepository repository(*m_database, m_clock);
        const qint64 ultraId = file(id, ultra)->id;
        const qint64 manualId = file(id, manual)->id;
        QVERIFY(m_database->execute(u"UPDATE media_files SET parsed_year = NULL WHERE id = %1"_s.arg(ultraId)));
        QVERIFY(repository.setMatch(ultraId, MatchUpdate{.state = MatchState::Matched, .movieId = *movie}));
        QVERIFY(m_database->execute(u"UPDATE media_files SET parsed_kind = 'unknown', parsed_title = NULL, "
                                    u"parsed_year = NULL WHERE id = %1"_s.arg(manualId)));
        QVERIFY(repository.setMatch(manualId,
                                    MatchUpdate{.state = MatchState::Matched, .movieId = *movie, .manual = true}));
        QVERIFY(repository.setMatch(file(id, u"Matrix (1999).mkv"_s)->id,
                                    MatchUpdate{.state = MatchState::Unmatched, .reason = UnmatchedReason::NoResult}));
        QVERIFY(repository.setMatch(file(id, u"Dark/Season 1/Dark - S01E01.mkv"_s)->id,
                                    MatchUpdate{.state = MatchState::Unmatched, .reason = UnmatchedReason::Ambiguous}));
        addPlayback(ultraId);
        addPlayback(manualId);
        QVERIFY(m_database->execute(u"UPDATE library_folders SET parser_version = 0"_s));
        const QStringList before = dump();
        QTest::qWait(20); // ctime resolution
        const QStringList archive = snapshotWithCtime(fsPath(u"arsiv"_s));

        QSignalSpy finished(m_scans.get(), &ScanService::scanFinished);
        m_clock.advance(3600);
        m_scans->rescanAll();
        QVERIFY(waitIdle());
        QCOMPARE(finished.count(), 1);
        QCOMPARE(finished.first().at(1).toInt(), 0); // nothing new: parsed again is not added
        QCOMPARE(scalar(u"SELECT parser_version FROM library_folders WHERE id = %1"_s.arg(id)).toInt(),
                 kMediaNameParserVersion);
        QCOMPARE(snapshotWithCtime(fsPath(u"arsiv"_s)), archive);

        const auto fixed = file(id, ultra);
        QCOMPARE(fixed->parsedYear, std::optional<int>(2019));
        QCOMPARE(fixed->matchState, MatchState::Pending);
        QCOMPARE(fixed->movieId, std::nullopt);
        QCOMPARE(fixed->addedAt, 1'700'000'000);
        // Every other row (manual row with its old parse, unmatched reasons, both playback rows) is as it was.
        const auto withoutUltraAndFolders = [ultraId](QStringList rows) {
            rows.removeIf([ultraId](const QString &row) {
                return row.startsWith(u"library_folders|"_s) ||
                       row.startsWith(u"media_files|"_s + QString::number(ultraId) + u"|"_s);
            });
            return rows;
        };
        QCOMPARE(withoutUltraAndFolders(dump()), withoutUltraAndFolders(before));
        const auto kept = file(id, manual);
        QCOMPARE(kept->parsedKind, ParsedKind::Unknown);
        QVERIFY(kept->manualMatch);
        QCOMPARE(kept->movieId, std::optional<qint64>(*movie));
        QCOMPARE(scalar(u"SELECT count(*) FROM playback_state"_s).toInt(), 2);

        // Version current: an unchanged file is skipped again (a stale parse is not refreshed).
        QVERIFY(m_database->execute(u"UPDATE media_files SET parsed_year = 1950 WHERE id = %1"_s.arg(ultraId)));
        m_scans->rescanAll();
        QVERIFY(waitIdle());
        QCOMPARE(file(id, ultra)->parsedYear, std::optional<int>(1950));
    }

    // QA (T-051): parser_version is per folder: only the outdated folder of two is parsed again.
    void qaOnlyTheOutdatedFolderIsParsedAgain()
    {
        mountArsiv();
        const QString filmler = makeDir(u"arsiv/Filmler"_s);
        const QString diziler = makeDir(u"arsiv/Diziler"_s);
        QVERIFY(touch(u"arsiv/Filmler/Ultra 4K (2019).mkv"_s));
        QVERIFY(touch(u"arsiv/Diziler/Planet Earth II 4K (2016)/Season 1/Planet Earth II - S01E01.mkv"_s));
        const qint64 films = addAndScan(filmler);
        const qint64 series = addAndScan(diziler);
        QVERIFY(films > 0 && series > 0);
        QVERIFY(m_database->execute(u"UPDATE media_files SET parsed_title = 'Eski'"_s));
        QVERIFY(m_database->execute(u"UPDATE library_folders SET parser_version = 0 WHERE id = %1"_s.arg(series)));

        m_scans->rescanAll();
        QVERIFY(waitIdle());
        const auto episode = file(series, u"Planet Earth II 4K (2016)/Season 1/Planet Earth II - S01E01.mkv"_s);
        QCOMPARE(episode->parsedTitle, u"Planet Earth II"_s);
        QCOMPARE(episode->parsedYear, std::optional<int>(2016));
        QCOMPARE(episode->matchState, MatchState::Pending);
        QCOMPARE(file(films, u"Ultra 4K (2019).mkv"_s)->parsedTitle, u"Eski"_s); // current version: skipped
        QCOMPARE(
            scalar(u"SELECT count(*) FROM library_folders WHERE parser_version = %1"_s.arg(kMediaNameParserVersion))
                .toInt(),
            2);
    }

    // QA (T-051, US-021): a folder missing on its disk (renamed) is not scanned: version and rows stay; once the
    // folder is back, it is parsed again and the version is stored. A shutdown mid-scan (service destroyed) does not
    // store the version either.
    void qaMissingFolderAndShutdownKeepTheOldVersion()
    {
        mountArsiv();
        const QString filmler = makeDir(u"arsiv/Filmler"_s);
        QVERIFY(touch(u"arsiv/Filmler/Ultra 4K (2019).mkv"_s));
        const qint64 id = addAndScan(filmler);
        QVERIFY(id > 0);
        QVERIFY(m_database->execute(u"UPDATE media_files SET parsed_kind = 'unknown', parsed_title = NULL, "
                                    u"match_state = 'unmatched', unmatched_reason = 'parse_failed'"_s));
        QVERIFY(m_database->execute(u"UPDATE library_folders SET parser_version = 0"_s));

        QVERIFY(QDir().rename(fsPath(u"arsiv/Filmler"_s), fsPath(u"arsiv/Filmler-tasindi"_s)));
        m_scans->rescanAll();
        QVERIFY(waitIdle());
        QCOMPARE(m_folders->folder(id)->status, FolderStatus::MissingOnDisk);
        QCOMPARE(scalar(u"SELECT parser_version FROM library_folders"_s).toInt(), 0);
        QCOMPARE(file(id, u"Ultra 4K (2019).mkv"_s)->parsedKind, ParsedKind::Unknown);

        QVERIFY(QDir().rename(fsPath(u"arsiv/Filmler-tasindi"_s), fsPath(u"arsiv/Filmler"_s)));
        for (int i = 0; i < 300; ++i) {
            QVERIFY(touch(u"arsiv/Filmler/Film %1 (2001).mkv"_s.arg(i, 4, 10, QChar(u'0'))));
        }
        m_scans.reset();
        build(10);
        QCOMPARE(m_folders->folder(id)->status, FolderStatus::Online);
        m_scans->scanFolder(id);
        QVERIFY(m_scans->scanState().running);
        m_scans.reset(); // shutdown in the middle of the scan
        QCOMPARE(scalar(u"SELECT parser_version FROM library_folders"_s).toInt(), 0);

        build(50);
        m_scans->rescanAll();
        QVERIFY(waitIdle());
        QCOMPARE(scalar(u"SELECT parser_version FROM library_folders"_s).toInt(), kMediaNameParserVersion);
        const auto row = file(id, u"Ultra 4K (2019).mkv"_s);
        QCOMPARE(row->parsedKind, ParsedKind::Movie);
        QCOMPARE(row->parsedTitle, u"Ultra"_s);
        QCOMPARE(row->parsedYear, std::optional<int>(2019));
        QCOMPARE(row->matchState, MatchState::Pending);
        QCOMPARE(files(id).size(), 301);
    }
};

QTEST_GUILESS_MAIN(TestScanServiceQa)
#include "tst_scan_service_qa.moc"
