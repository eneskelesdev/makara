// SPDX-License-Identifier: GPL-3.0-or-later
// QA (T-009): independent acceptance checks of FolderService beyond the developer's tests, on a temporary database,
// real scratch directories and a FakeVolumeSource:
//  - offline / missing folders never lose records and no file is marked missing (US-021, US-030, US-033);
//  - state change reaches statusChanged well within 5 s of VolumeSource::changed (US-023);
//  - remount at another path / another disk on the old path / a different disk with the same rel_path;
//  - duplicate detection edge cases (prefix siblings, other disk same rel_path, symlink to a parent, Unicode path,
//    offline path-mode folder chosen again);
//  - NFR-08: add, refresh and remove never write into the archive (names, sizes, mtimes, ctimes unchanged; a
//    read-only archive can be added);
//  - removal deletes only the removed folder's subtitle copies;
//  - a real restart (database closed and reopened) keeps the folders, their new path and the previous-path note;
//  - the real graph (AppContext::createDefault: LinuxVolumeSource) identifies a folder on the system disk by UUID.
#include "AppContext.h"
#include "Clock.h"
#include "Database.h"
#include "FakeVolumeSource.h"
#include "TempDataDir.h"
#include "library/FolderService.h"
#include "platform/FileSystemProbe.h"
#include "platform/VolumeSource.h"
#include "repositories/FolderRepository.h"
#include "repositories/MediaFileRepository.h"

#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include <memory>

#include <sys/stat.h>
#include <unistd.h>

using namespace Qt::StringLiterals;

namespace {

const QString kArsiv = u"7C1E4B2A-93F0-4D6E-B8A1-2F5C90D13E77"_s;
const QString kOther = u"2222-BBBB"_s;

QString describe(const Error &error)
{
    return QString::fromLatin1(errorCodeName(error.code)) + u": "_s + error.detail;
}

// Every entry below `root` with size, mtime and ctime (nanoseconds): any write, rename, chmod or delete shows up.
QStringList snapshot(const QString &root)
{
    QStringList entries;
    QDirIterator it(root, QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot,
                    QDirIterator::Subdirectories);
    const QDir base(root);
    auto stamp = [](const QString &path) {
        struct stat st{};
        if (::lstat(QFile::encodeName(path).constData(), &st) != 0) {
            return u"?"_s;
        }
        return u"%1 %2.%3 %4.%5 %6"_s.arg(st.st_size)
            .arg(st.st_mtim.tv_sec)
            .arg(st.st_mtim.tv_nsec)
            .arg(st.st_ctim.tv_sec)
            .arg(st.st_ctim.tv_nsec)
            .arg(st.st_mode, 0, 8);
    };
    entries.append(u". "_s + stamp(root));
    while (it.hasNext()) {
        const QString path = it.next();
        entries.append(base.relativeFilePath(path) + u" "_s + stamp(path));
    }
    entries.sort();
    return entries;
}

void touch(const QString &path)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("video");
}

ScannedFile scanned(const QString &relPath)
{
    return ScannedFile{.relPath = relPath,
                       .sizeBytes = 5,
                       .mtime = 1,
                       .parsedKind = ParsedKind::Movie,
                       .parsedTitle = u"Film"_s,
                       .parsedYear = 2020,
                       .parsedSeason = std::nullopt,
                       .parsedEpisode = std::nullopt,
                       .seriesGroupKey = {}};
}

void setTreeWritable(const QString &root, bool writable)
{
    const QFileDevice::Permissions readOnly = QFileDevice::ReadOwner | QFileDevice::ExeOwner | QFileDevice::ReadGroup |
                                              QFileDevice::ExeGroup | QFileDevice::ReadOther | QFileDevice::ExeOther;
    const QFileDevice::Permissions perms = writable ? readOnly | QFileDevice::WriteOwner : readOnly;
    QDirIterator it(root, QDir::AllEntries | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
    QStringList all{root};
    while (it.hasNext()) {
        all.append(it.next());
    }
    for (const QString &path : std::as_const(all)) {
        QFile::setPermissions(path, perms);
    }
}

} // namespace

class TestFolderServiceQa : public QObject
{
    Q_OBJECT

private:
    QString fsPath(const QString &relative) const { return QDir::cleanPath(m_root + u"/"_s + relative); }
    QString makeDir(const QString &relative) const
    {
        QDir().mkpath(fsPath(relative));
        return QFileInfo(fsPath(relative)).canonicalFilePath();
    }

    void mountDisk(const QString &uuid, const QString &at, const QString &label = u"ARSIV"_s)
    {
        m_volumes->mount(FakeVolumeSource::volume(uuid, fsPath(at), label));
    }

    qint64 addOk(const QString &path)
    {
        const auto added = m_service->addFolder(path);
        if (!added) {
            qWarning() << "addFolder failed" << path << static_cast<int>(added.error());
            return -1;
        }
        return added->id;
    }

    void openService()
    {
        auto database = Database::open(m_dir->dataFilePath(u"library.sqlite"_s));
        QVERIFY2(database, database ? "" : qPrintable(describe(database.error())));
        m_database = std::move(*database);
        m_service = std::make_unique<FolderService>(
            *m_database, *m_volumes, m_clock, RealFileSystemProbe::instance(),
            FolderService::Options{.subtitlesDir = m_dir->dataFilePath(u"subtitles"_s)});
    }

    void closeService()
    {
        m_service.reset();
        m_database.reset();
    }

    QList<MediaFileRecord> filesOf(qint64 folderId) const
    {
        auto files = MediaFileRepository(*m_database, m_clock).listByFolder(folderId);
        return files ? *files : QList<MediaFileRecord>{};
    }

    std::unique_ptr<TempDataDir> m_dir;
    QString m_root;
    std::unique_ptr<Database> m_database;
    std::unique_ptr<FakeVolumeSource> m_volumes;
    ManualClock m_clock;
    std::unique_ptr<FolderService> m_service;

private slots:
    void init()
    {
        m_dir = std::make_unique<TempDataDir>();
        QVERIFY(m_dir->isValid());
        QDir().mkpath(m_dir->path() + u"/fs"_s);
        m_root = QFileInfo(m_dir->path() + u"/fs"_s).canonicalFilePath();
        m_volumes = std::make_unique<FakeVolumeSource>();
        openService();
    }

    void cleanup()
    {
        closeService();
        m_volumes.reset();
        if (m_dir) {
            setTreeWritable(m_root, true);
        }
        m_dir.reset();
    }

    // US-021 / US-030 / US-033: unplugging the disk (Offline), another disk on the old path (Offline) and the folder
    // gone from the disk (MissingOnDisk) keep the folder record and every file row; no row becomes "missing".
    void offlineFolderKeepsRecordsAndNoFileIsMarkedMissing()
    {
        mountDisk(kArsiv, u"arsiv"_s);
        const QString filmler = makeDir(u"arsiv/Filmler"_s);
        const qint64 id = addOk(filmler);
        QVERIFY(id > 0);
        const auto ids =
            MediaFileRepository(*m_database, m_clock)
                .upsertBatch(id, {scanned(u"A (2020).mkv"_s), scanned(u"B (2021).mkv"_s), scanned(u"C (2022).mkv"_s)});
        QVERIFY(ids);
        m_service->refresh();
        QCOMPARE(m_service->folder(id)->itemCount, 3);

        auto checkKept = [&](FolderStatus expected, const char *step) {
            QVERIFY2(m_service->folder(id), step);
            QCOMPARE(m_service->folder(id)->status, expected);
            QCOMPARE(m_service->folder(id)->itemCount, 3);
            const auto stored = FolderRepository(*m_database, m_clock).find(id);
            QVERIFY2(stored && stored->has_value(), step);
            const QList<MediaFileRecord> files = filesOf(id);
            QCOMPARE(files.size(), 3);
            for (const MediaFileRecord &file : files) {
                QVERIFY2(file.presence == FilePresence::Present, step);
            }
        };

        QVERIFY(m_volumes->unmount(fsPath(u"arsiv"_s)));
        checkKept(FolderStatus::Offline, "unplugged");

        mountDisk(kOther, u"arsiv"_s, u"BASKA"_s);
        makeDir(u"arsiv/Filmler"_s); // the other disk even has a folder with the same name
        m_service->refresh();
        checkKept(FolderStatus::Offline, "other disk on the old path");

        QVERIFY(m_volumes->unmount(fsPath(u"arsiv"_s)));
        mountDisk(kArsiv, u"arsiv2"_s);
        checkKept(FolderStatus::MissingOnDisk, "own disk, folder not on it");

        makeDir(u"arsiv2/Filmler"_s);
        m_service->refresh();
        checkKept(FolderStatus::Online, "back");
    }

    // US-023: the new state is visible (statusChanged + model) well within the 5 s budget after VolumeSource::changed.
    void stateChangeIsAnnouncedPromptly()
    {
        mountDisk(kArsiv, u"arsiv"_s);
        const qint64 id = addOk(makeDir(u"arsiv/Filmler"_s));
        QSignalSpy status(m_service.get(), &FolderService::statusChanged);
        QElapsedTimer timer;
        timer.start();
        QVERIFY(m_volumes->unmount(fsPath(u"arsiv"_s)));
        QVERIFY(status.count() == 1 || status.wait(5000));
        QVERIFY2(timer.elapsed() < 1000, qPrintable(QString::number(timer.elapsed())));
        QCOMPARE(status.first().at(0).toLongLong(), id);
        QCOMPARE(status.first().at(1).value<FolderStatus>(), FolderStatus::Offline);
        QCOMPARE(m_service->model()->data(m_service->model()->index(0), FolderListModel::StatusRole).toString(),
                 u"offline"_s);
    }

    // Moving twice: the note always names the path right before the last move; the stored path follows.
    void remountTwiceTracksTheLatestPath()
    {
        mountDisk(kArsiv, u"a"_s);
        const QString first = makeDir(u"a/Filmler"_s);
        const QString second = makeDir(u"b/Filmler"_s);
        const QString third = makeDir(u"c/Filmler"_s);
        const qint64 id = addOk(first);

        QVERIFY(m_volumes->unmount(fsPath(u"a"_s)));
        mountDisk(kArsiv, u"b"_s);
        QCOMPARE(m_service->folder(id)->absPath, second);
        QCOMPARE(m_service->folder(id)->previousPath, first);

        QVERIFY(m_volumes->unmount(fsPath(u"b"_s)));
        QCOMPARE(m_service->folder(id)->status, FolderStatus::Offline);
        QCOMPARE(m_service->folder(id)->absPath, second); // last known path while offline
        mountDisk(kArsiv, u"c"_s);
        QCOMPARE(m_service->folder(id)->status, FolderStatus::Online);
        QCOMPARE(m_service->folder(id)->absPath, third);
        QCOMPARE(m_service->folder(id)->previousPath, second);
        QCOMPARE(m_service->folder(id)->mountPoint, fsPath(u"c"_s));
    }

    // A different disk mounted where the library disk used to be, holding a folder with the same name, can be added
    // as its own folder (another disk = not a duplicate); the original stays Offline with its record.
    void otherDiskOnOldPathIsANewFolder()
    {
        mountDisk(kArsiv, u"arsiv"_s);
        const qint64 first = addOk(makeDir(u"arsiv/Filmler"_s));
        QVERIFY(m_volumes->unmount(fsPath(u"arsiv"_s)));
        mountDisk(kOther, u"arsiv"_s, u"BASKA"_s);
        const qint64 second = addOk(makeDir(u"arsiv/Filmler"_s));
        QVERIFY(second > 0);
        QCOMPARE(m_service->folders().size(), 2);
        QCOMPARE(m_service->folder(first)->status, FolderStatus::Offline);
        QCOMPARE(m_service->folder(second)->status, FolderStatus::Online);
        QCOMPARE(m_service->folder(second)->uuid, kOther);
        QCOMPARE(m_service->folder(second)->diskName, u"BASKA"_s);
    }

    // Duplicate rule is about path components, not string prefixes; another disk's same rel_path is not a duplicate.
    void duplicateRuleEdgeCases()
    {
        mountDisk(kArsiv, u"arsiv"_s);
        mountDisk(kOther, u"yedek"_s, u"YEDEK"_s);
        QVERIFY(addOk(makeDir(u"arsiv/Film"_s)) > 0);
        QVERIFY(addOk(makeDir(u"arsiv/Filmler"_s)) > 0); // "/Film" is not a parent of "/Filmler"
        QVERIFY(addOk(makeDir(u"arsiv/Fil"_s)) > 0);     // nor "/Fil" of "/Film"
        QVERIFY(addOk(makeDir(u"yedek/Filmler"_s)) > 0); // same rel_path on another disk
        QCOMPARE(m_service->folders().size(), 4);

        // Unicode, spaces and punctuation in the path; the same folder through "." / ".." spellings is a duplicate.
        const QString unicode = makeDir(u"arsiv/Diziler & Belgeseller/Türkçe İçerik (ÇĞŞÖÜ)"_s);
        const qint64 id = addOk(unicode);
        QVERIFY(id > 0);
        QCOMPARE(m_service->folder(id)->relPath, u"/Diziler & Belgeseller/Türkçe İçerik (ÇĞŞÖÜ)"_s);
        for (const QString &spelling :
             {unicode + u"/."_s, fsPath(u"arsiv/Diziler & Belgeseller/../Diziler & Belgeseller"_s),
              fsPath(u"arsiv/Diziler & Belgeseller"_s)}) {
            const auto again = m_service->addFolder(spelling);
            QVERIFY2(!again, qPrintable(spelling));
            QCOMPARE(again.error(), FolderService::AddError::Duplicate);
        }

        // A symbolic link to a parent of a library folder is a duplicate too (canonical path).
        QDir().mkpath(fsPath(u"home"_s));
        QVERIFY(QFile::link(fsPath(u"arsiv"_s), fsPath(u"home/arsiv-link"_s)));
        const auto viaLink = m_service->addFolder(fsPath(u"home/arsiv-link"_s));
        QVERIFY(!viaLink);
        QCOMPARE(viaLink.error(), FolderService::AddError::Duplicate);
        // ... and a link pointing inside a library folder.
        makeDir(u"arsiv/Filmler/Dram"_s);
        QVERIFY(QFile::link(fsPath(u"arsiv/Filmler/Dram"_s), fsPath(u"home/dram-link"_s)));
        const auto viaChildLink = m_service->addFolder(fsPath(u"home/dram-link"_s));
        QVERIFY(!viaChildLink);
        QCOMPARE(viaChildLink.error(), FolderService::AddError::Duplicate);
        QCOMPARE(m_service->folders().size(), 5);
    }

    // A dangling symlink, a directory without x permission and one without r permission are unreadable.
    void unreadableVariants()
    {
        mountDisk(kArsiv, u"arsiv"_s);
        QDir().mkpath(fsPath(u"home"_s));
        QVERIFY(QFile::link(fsPath(u"arsiv/Yok"_s), fsPath(u"home/kirik-link"_s)));
        auto added = m_service->addFolder(fsPath(u"home/kirik-link"_s));
        QVERIFY(!added);
        QCOMPARE(added.error(), FolderService::AddError::Unreadable);

        if (::geteuid() == 0) {
            QSKIP("running as root: permissions are not enforced");
        }
        const QString noExec = makeDir(u"arsiv/YalnizOkuma"_s);
        const QString noRead = makeDir(u"arsiv/YalnizGecis"_s);
        QVERIFY(QFile::setPermissions(noExec, QFileDevice::ReadOwner));
        QVERIFY(QFile::setPermissions(noRead, QFileDevice::ExeOwner));
        for (const QString &path : {noExec, noRead}) {
            added = m_service->addFolder(path);
            QVERIFY2(!added, qPrintable(path));
            QCOMPARE(added.error(), FolderService::AddError::Unreadable);
        }
        QFile::setPermissions(noExec, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
        QFile::setPermissions(noRead, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
        QCOMPARE(m_service->folders().size(), 0);
    }

    // NFR-08: a read-only archive (e.g. NTFS mounted ro) can be added; add, state changes and removal leave every
    // entry of the archive byte- and metadata-identical (names, sizes, mtime, ctime, mode).
    void archiveIsNeverWritten()
    {
        if (::geteuid() == 0) {
            QSKIP("running as root: a read-only tree is writable anyway");
        }
        mountDisk(kArsiv, u"arsiv"_s);
        const QString filmler = makeDir(u"arsiv/Filmler"_s);
        touch(filmler + u"/Film (2020).mkv"_s);
        touch(filmler + u"/Film (2020).tr.srt"_s);
        touch(fsPath(u"arsiv/Diziler/Dizi/S01E01.mkv"_s));
        setTreeWritable(fsPath(u"arsiv"_s), false);
        QTest::qSleep(20); // a write after this point would get a distinguishable ctime
        const QStringList before = snapshot(fsPath(u"arsiv"_s));

        const qint64 a = addOk(filmler);
        const qint64 b = addOk(fsPath(u"arsiv/Diziler"_s));
        QVERIFY(a > 0 && b > 0);
        QVERIFY(MediaFileRepository(*m_database, m_clock).upsertBatch(a, {scanned(u"Film (2020).mkv"_s)}));
        QVERIFY(m_volumes->unmount(fsPath(u"arsiv"_s)));
        mountDisk(kArsiv, u"arsiv"_s);
        m_service->refresh();
        QVERIFY(m_service->removeFolder(a));
        QVERIFY(m_service->removeFolder(b));
        QCOMPARE(m_service->folders().size(), 0);

        QCOMPARE(snapshot(fsPath(u"arsiv"_s)), before);
    }

    // Removal deletes only the removed folder's subtitle copies (Makara's data directory), not another folder's.
    void removeKeepsOtherFoldersCopies()
    {
        mountDisk(kArsiv, u"arsiv"_s);
        const qint64 gone = addOk(makeDir(u"arsiv/Filmler"_s));
        const qint64 kept = addOk(makeDir(u"arsiv/Diziler"_s));
        MediaFileRepository files(*m_database, m_clock);
        const auto goneIds = files.upsertBatch(gone, {scanned(u"A.mkv"_s)});
        const auto keptIds = files.upsertBatch(kept, {scanned(u"B.mkv"_s)});
        QVERIFY(goneIds && keptIds);
        const QString goneCopy = m_dir->dataFilePath(u"subtitles/"_s + QString::number(goneIds->first()));
        const QString keptCopy = m_dir->dataFilePath(u"subtitles/"_s + QString::number(keptIds->first()));
        touch(goneCopy + u"/A.tr.srt"_s);
        touch(keptCopy + u"/B.tr.srt"_s);

        QVERIFY(m_service->removeFolder(gone));
        QVERIFY(!QFileInfo::exists(goneCopy));
        QVERIFY(QFileInfo(keptCopy + u"/B.tr.srt"_s).isFile());
        QCOMPARE(filesOf(kept).size(), 1);
    }

    // Restart (database closed and opened again, new service): folders are listed with their state; a disk that
    // moved while Makara was closed is found at the new path with the previous-path note; the note survives restarts.
    void foldersSurviveRestart()
    {
        mountDisk(kArsiv, u"arsiv"_s);
        const QString filmler = makeDir(u"arsiv/Filmler"_s);
        const QString moved = makeDir(u"arsiv2/Filmler"_s);
        const qint64 a = addOk(filmler);
        const qint64 b = addOk(makeDir(u"arsiv/Diziler"_s));
        makeDir(u"arsiv2/Diziler"_s);

        closeService();
        m_volumes->clear();
        mountDisk(kArsiv, u"arsiv2"_s); // moved while Makara was closed
        openService();
        QCOMPARE(m_service->folders().size(), 2);
        QCOMPARE(m_service->folder(a)->status, FolderStatus::Online);
        QCOMPARE(m_service->folder(a)->absPath, moved);
        QCOMPARE(m_service->folder(a)->previousPath, filmler);
        QCOMPARE(m_service->folder(b)->status, FolderStatus::Online);

        closeService();
        openService();
        QCOMPARE(m_service->folder(a)->absPath, moved);
        QCOMPARE(m_service->folder(a)->previousPath, filmler);

        closeService();
        m_volumes->clear();
        openService();
        QCOMPARE(m_service->folders().size(), 2);
        QCOMPARE(m_service->folder(a)->status, FolderStatus::Offline);
        QCOMPARE(m_service->folder(a)->diskName, u"ARSIV"_s);
        QCOMPARE(m_service->folder(a)->absPath, moved);
    }

    // A path-mode folder (network share) that is offline: choosing the same path again (now the empty mount point
    // directory on the system disk) must not create a second record for the same place (AC 2: "zaten ekli klasör").
    void offlineShareChosenAgainIsDuplicate()
    {
        mountDisk(u"ROOT-UUID"_s, u""_s, u"Sistem"_s);
        m_volumes->mount(FakeVolumeSource::share(u"nas:/export"_s, fsPath(u"nas"_s)));
        const QString belgesel = makeDir(u"nas/Belgeseller"_s);
        const qint64 id = addOk(belgesel);
        QCOMPARE(m_service->folder(id)->identityMode, FolderIdentityMode::Path);
        QVERIFY(m_volumes->unmount(fsPath(u"nas"_s)));
        QCOMPARE(m_service->folder(id)->status, FolderStatus::Offline);

        const auto again = m_service->addFolder(belgesel);
        QVERIFY2(!again, "the offline share's path was added again as a folder of the system disk");
        QCOMPARE(again.error(), FolderService::AddError::Duplicate);
        QCOMPARE(m_service->folders().size(), 1);

        // Fix round 1 regression: a sibling of the offline share's folder is still a new folder; a subfolder is not.
        makeDir(u"nas/Belgeseller/Doga"_s);
        const auto child = m_service->addFolder(fsPath(u"nas/Belgeseller/Doga"_s));
        QVERIFY(!child);
        QCOMPARE(child.error(), FolderService::AddError::Duplicate);
        QVERIFY(addOk(makeDir(u"nas/Filmler"_s)) > 0);
        QCOMPARE(m_service->folders().size(), 2);
    }

    // Real graph, read only: a scratch folder in the build tree (on a real disk, not tmpfs) is added through
    // AppContext::createDefault() (isolated profile, LinuxVolumeSource) as a UUID folder of the disk holding it.
    void realGraphIdentifiesTheHoldingDisk()
    {
        QTemporaryDir scratch(QStringLiteral(MAKARA_BINARY_DIR "/qa-t009-XXXXXX"));
        QVERIFY(scratch.isValid());
        auto context = AppContext::createDefault();
        QVERIFY2(context, context ? "" : qPrintable(describe(context.error())));
        const QList<MountedVolume> volumes = (*context)->volumes().volumes();
        const QString canonical = QFileInfo(scratch.path()).canonicalFilePath();
        const MountedVolume *holder = nullptr;
        for (const MountedVolume &volume : volumes) {
            if (FolderLocator::isPathWithin(canonical, volume.mountPoint) &&
                (!holder || volume.mountPoint.size() >= holder->mountPoint.size())) {
                holder = &volume;
            }
        }
        if (!holder || holder->uuid.isEmpty()) {
            QSKIP("the build tree is not on a block device file system with a UUID here");
        }
        const auto added = (*context)->folders().addFolder(scratch.path());
        QVERIFY(added);
        QCOMPARE(added->identityMode, FolderIdentityMode::Uuid);
        QCOMPARE(added->uuid.toLower(), holder->uuid.toLower());
        QCOMPARE(added->status, FolderStatus::Online);
        QCOMPARE(added->mountPoint, holder->mountPoint);
        QVERIFY(!added->diskName.isEmpty());
        QVERIFY((*context)->folders().removeFolder(added->id));
        QVERIFY(QFileInfo(scratch.path()).isDir());
    }
};

QTEST_GUILESS_MAIN(TestFolderServiceQa)
#include "tst_folder_service_qa.moc"
