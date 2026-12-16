// SPDX-License-Identifier: GPL-3.0-or-later
// T-009: FolderService (US-002, US-021, US-023, US-033) on a temporary database, real scratch directories and a
// FakeVolumeSource: add (identity, duplicate / nested / remounted duplicate, unreadable, symlink), list model, state
// updates on volume changes (unplug, other mount point, other disk on the old path, duplicate UUID), removal (records
// only, archive untouched, offline folder) and the statusChanged / scanRequested signals.
#include "Clock.h"
#include "Database.h"
#include "FakeVolumeSource.h"
#include "TempDataDir.h"
#include "library/FolderService.h"
#include "platform/FileSystemProbe.h"
#include "repositories/FolderRepository.h"
#include "repositories/MediaFileRepository.h"
#include "repositories/PlaybackStateRepository.h"
#include "repositories/SubtitleRepository.h"
#include "ui/FolderListModel.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QSignalSpy>
#include <QUrl>
#include <QtTest>

#include <memory>

#include <unistd.h>

using namespace Qt::StringLiterals;

namespace {

const QString kArsiv = u"7C1E4B2A-93F0-4D6E-B8A1-2F5C90D13E77"_s;
const QString kOther = u"2222-BBBB"_s;

QString describe(const Error &error)
{
    return QString::fromLatin1(errorCodeName(error.code)) + u": "_s + error.detail;
}

QStringList listTree(const QString &root)
{
    QStringList entries;
    QDirIterator it(root, QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot,
                    QDirIterator::Subdirectories);
    const QDir base(root);
    while (it.hasNext()) {
        const QString path = it.next();
        entries.append(base.relativeFilePath(path) + u" "_s + QString::number(QFileInfo(path).size()));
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

} // namespace

class TestFolderService : public QObject
{
    Q_OBJECT

private:
    // Scratch file system: <tmp>/fs/{arsiv,arsiv2,home}; "arsiv" is where the fake disk is mounted.
    QString fsPath(const QString &relative) const { return QDir::cleanPath(m_root + u"/"_s + relative); }
    QString makeDir(const QString &relative) const
    {
        QDir().mkpath(fsPath(relative));
        return QFileInfo(fsPath(relative)).canonicalFilePath();
    }

    void mountArsiv(const QString &at = u"arsiv"_s, const QString &uuid = kArsiv)
    {
        m_volumes->mount(FakeVolumeSource::volume(uuid, fsPath(at), u"ARSIV"_s));
    }

    FolderInfo addOk(const QString &path)
    {
        const auto added = m_service->addFolder(path);
        if (!added) {
            qWarning() << "addFolder failed" << path << static_cast<int>(added.error());
            return {};
        }
        return *added;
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
        auto database = Database::open(m_dir->dataFilePath(u"library.sqlite"_s));
        QVERIFY2(database, database ? "" : qPrintable(describe(database.error())));
        m_database = std::move(*database);
        m_volumes = std::make_unique<FakeVolumeSource>();
        m_service = std::make_unique<FolderService>(
            *m_database, *m_volumes, m_clock, RealFileSystemProbe::instance(),
            FolderService::Options{.subtitlesDir = m_dir->dataFilePath(u"subtitles"_s)});
    }

    void cleanup()
    {
        m_service.reset();
        m_volumes.reset();
        m_database.reset();
        m_dir.reset();
    }

    // AC 1: stored as (identity_mode, volume_uuid, rel_path), listed, scanRequested(folderId) at once (<= 1 s).
    void addStoresDiskIdentityListsAndRequestsScan()
    {
        mountArsiv();
        const QString filmler = makeDir(u"arsiv/Filmler"_s);
        QSignalSpy scan(m_service.get(), &FolderService::scanRequested);
        QSignalSpy changed(m_service.get(), &FolderService::foldersChanged);

        const auto added = m_service->addFolder(filmler);
        QVERIFY(added);
        QCOMPARE(scan.count(), 1);
        QCOMPARE(scan.first().first().toLongLong(), added->id);
        QVERIFY(changed.count() >= 1);

        const auto stored = FolderRepository(*m_database, m_clock).find(added->id);
        QVERIFY(stored && stored->has_value());
        QCOMPARE((*stored)->identityMode, FolderIdentityMode::Uuid);
        QCOMPARE((*stored)->volumeUuid, kArsiv);
        QCOMPARE((*stored)->relPath, u"/Filmler"_s);
        QCOMPARE((*stored)->lastAbsPath, filmler);

        QCOMPARE(added->status, FolderStatus::Online);
        QCOMPARE(added->name, u"Filmler"_s);
        QCOMPARE(added->diskName, u"ARSIV"_s);
        QCOMPARE(added->absPath, filmler);

        FolderListModel *model = m_service->model();
        QCOMPARE(model->rowCount(), 1);
        const QModelIndex row = model->index(0);
        QCOMPARE(model->data(row, FolderListModel::FolderIdRole).toLongLong(), added->id);
        QCOMPARE(model->data(row, FolderListModel::DiskNameRole).toString(), u"ARSIV"_s);
        QCOMPARE(model->data(row, FolderListModel::AbsPathRole).toString(), filmler);
        QCOMPARE(model->data(row, FolderListModel::StatusRole).toString(), u"online"_s);
        QCOMPARE(model->data(row, FolderListModel::IdentityModeRole).toString(), u"uuid"_s);
        QCOMPARE(model->data(row, FolderListModel::UuidRole).toString(), kArsiv);
        QCOMPARE(model->data(row, FolderListModel::RelPathRole).toString(), u"/Filmler"_s);
        QCOMPARE(model->data(row, FolderListModel::MountPointRole).toString(), fsPath(u"arsiv"_s));
        QCOMPARE(model->data(row, FolderListModel::LabelRole).toString(), u"ARSIV"_s);
        QCOMPARE(model->data(row, FolderListModel::PreviousPathRole).toString(), QString());
        QCOMPARE(model->data(row, FolderListModel::LastScanAtRole).toLongLong(), -1);
        QCOMPARE(model->data(row, FolderListModel::ItemCountRole).toInt(), 0);

        // The disk is remembered (label, mount point) to name it while it is unplugged.
        const auto volume = FolderRepository(*m_database, m_clock).volume(kArsiv);
        QVERIFY(volume && volume->has_value());
        QCOMPARE((*volume)->label, u"ARSIV"_s);
    }

    // A folder on a file system without UUID (network share) is stored by path and shows the badge state.
    void addOnShareUsesPathMode()
    {
        m_volumes->mount(FakeVolumeSource::share(u"nas:/export"_s, fsPath(u"nas"_s)));
        const QString belgesel = makeDir(u"nas/Belgeseller"_s);
        const FolderInfo info = addOk(belgesel);
        QCOMPARE(info.identityMode, FolderIdentityMode::Path);
        QCOMPARE(info.status, FolderStatus::Online);
        QCOMPARE(info.relPath, belgesel);
        QCOMPARE(m_service->model()->data(m_service->model()->index(0), FolderListModel::IdentityModeRole).toString(),
                 u"path"_s);
    }

    // AC 2: same folder, a subfolder, a parent folder -> Duplicate, list unchanged.
    void duplicateNestedAndParentAreRejected()
    {
        mountArsiv();
        const QString filmler = makeDir(u"arsiv/Filmler"_s);
        const QString sub = makeDir(u"arsiv/Filmler/Aksiyon"_s);
        const QString arsiv = makeDir(u"arsiv"_s);
        const QString diziler = makeDir(u"arsiv/Diziler"_s);
        addOk(filmler);
        QSignalSpy scan(m_service.get(), &FolderService::scanRequested);

        for (const QString &path : {filmler, filmler + u"/"_s, sub, arsiv}) {
            const auto again = m_service->addFolder(path);
            QVERIFY2(!again, qPrintable(path));
            QCOMPARE(again.error(), FolderService::AddError::Duplicate);
        }
        QCOMPARE(m_service->folders().size(), 1);
        QCOMPARE(scan.count(), 0);
        QCOMPARE(FolderService::errorMessage(FolderService::AddError::Duplicate), qtTrId("err_folder_dup"));

        // A sibling ("/Diziler" vs "/Filmler") is not nested.
        QVERIFY(m_service->addFolder(diziler));
        QCOMPARE(m_service->folders().size(), 2);
    }

    // AC 2: the same disk mounted at another path, the same folder chosen again -> still a duplicate (uuid, rel_path).
    void duplicateOnRemountedDiskIsRejected()
    {
        mountArsiv();
        addOk(makeDir(u"arsiv/Filmler"_s));
        QVERIFY(m_volumes->unmount(fsPath(u"arsiv"_s)));
        mountArsiv(u"arsiv2"_s, kArsiv.toLower()); // also: UUIDs compare case-insensitively
        const QString moved = makeDir(u"arsiv2/Filmler"_s);
        const QString movedChild = makeDir(u"arsiv2/Filmler/Dram"_s);

        for (const QString &path : {moved, movedChild}) {
            const auto again = m_service->addFolder(path);
            QVERIFY(!again);
            QCOMPARE(again.error(), FolderService::AddError::Duplicate);
        }
        QCOMPARE(m_service->folders().size(), 1);
    }

    // AC 3: missing, not a directory, not readable -> Unreadable, nothing stored.
    void unreadableFolderIsRejected()
    {
        mountArsiv();
        const QString locked = makeDir(u"arsiv/Kilitli"_s);
        touch(fsPath(u"arsiv/file.mkv"_s));

        for (const QString &path : {fsPath(u"arsiv/Yok"_s), fsPath(u"arsiv/file.mkv"_s), QString()}) {
            const auto added = m_service->addFolder(path);
            QVERIFY(!added);
            QCOMPARE(added.error(), FolderService::AddError::Unreadable);
        }
        QCOMPARE(m_service->addFromUrl(QUrl(u"https://example.org/Filmler"_s)),
                 FolderService::errorMessage(FolderService::AddError::Unreadable));

        if (::geteuid() == 0) {
            QSKIP("running as root: permissions are not enforced");
        }
        QVERIFY(QFile::setPermissions(locked, QFileDevice::Permissions()));
        const auto added = m_service->addFolder(locked);
        QFile::setPermissions(locked, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
        QVERIFY(!added);
        QCOMPARE(added.error(), FolderService::AddError::Unreadable);
        QCOMPARE(m_service->folders().size(), 0);
    }

    // Review T-007: a folder reached through a symbolic link is identified (and duplicate-checked) by its real path.
    void symlinkIsCanonicalised()
    {
        mountArsiv();
        const QString filmler = makeDir(u"arsiv/Filmler"_s);
        const QString link = fsPath(u"home/Filmler-link"_s);
        QDir().mkpath(fsPath(u"home"_s));
        QVERIFY(QFile::link(filmler, link));

        const FolderInfo info = addOk(link);
        QCOMPARE(info.identityMode, FolderIdentityMode::Uuid);
        QCOMPARE(info.uuid, kArsiv);
        QCOMPARE(info.relPath, u"/Filmler"_s);
        QCOMPARE(info.absPath, filmler);
        QVERIFY(!m_service->addFolder(filmler));
    }

    // AC 4: at least five folders.
    void fiveFoldersAreListed()
    {
        mountArsiv();
        for (const QString &name : {u"A"_s, u"B"_s, u"C"_s, u"D"_s, u"E"_s, u"F"_s}) {
            addOk(makeDir(u"arsiv/"_s + name));
        }
        QCOMPARE(m_service->model()->rowCount(), 6);
        QCOMPARE(m_service->folders().at(4).name, u"E"_s);
    }

    // AC 8: unplug -> Offline; other mount point -> Online with the new path and the previous-path note; another disk
    // on the old path -> Offline. statusChanged(folderId, status) announces every change.
    void statesFollowVolumeChanges()
    {
        mountArsiv();
        const QString filmler = makeDir(u"arsiv/Filmler"_s);
        const QString moved = makeDir(u"arsiv2/Filmler"_s);
        const qint64 id = addOk(filmler).id;
        QSignalSpy status(m_service.get(), &FolderService::statusChanged);
        QSignalSpy rows(m_service->model(), &QAbstractItemModel::dataChanged);
        QSignalSpy resets(m_service->model(), &QAbstractItemModel::modelReset);

        QVERIFY(m_volumes->unmount(fsPath(u"arsiv"_s)));
        QCOMPARE(m_service->folder(id)->status, FolderStatus::Offline);
        QCOMPARE(m_service->folder(id)->absPath, filmler);     // last known path
        QCOMPARE(m_service->folder(id)->diskName, u"ARSIV"_s); // remembered label
        QCOMPARE(status.count(), 1);
        QCOMPARE(status.at(0).at(0).toLongLong(), id);
        QCOMPARE(status.at(0).at(1).value<FolderStatus>(), FolderStatus::Offline);
        QCOMPARE(rows.count(), 1); // a row update, not a reset (keeps the view's focus)
        QCOMPARE(resets.count(), 0);

        mountArsiv(u"arsiv2"_s);
        const FolderInfo online = *m_service->folder(id);
        QCOMPARE(online.status, FolderStatus::Online);
        QCOMPARE(online.absPath, moved);
        QCOMPARE(online.mountPoint, fsPath(u"arsiv2"_s));
        QCOMPARE(online.previousPath, filmler);
        QCOMPARE(status.count(), 2);
        QCOMPARE(status.at(1).at(1).value<FolderStatus>(), FolderStatus::Online);
        const auto stored = FolderRepository(*m_database, m_clock).find(id);
        QCOMPARE((*stored)->lastAbsPath, moved);
        QCOMPARE((*stored)->previousAbsPath, filmler);

        // Back to the old mount point, but now a different disk is mounted there.
        QVERIFY(m_volumes->unmount(fsPath(u"arsiv2"_s)));
        m_volumes->mount(FakeVolumeSource::volume(kOther, fsPath(u"arsiv"_s), u"BASKA"_s));
        QCOMPARE(m_service->folder(id)->status, FolderStatus::Offline);
        QVERIFY(m_service->folder(id)->previousPath.isEmpty()); // the note only while the disk is mounted
        QCOMPARE(status.count(), 3);

        // Identical volume list again: no state change, no signal.
        m_volumes->setVolumes(m_volumes->volumes());
        m_service->refresh();
        QCOMPARE(status.count(), 3);
    }

    void missingAndDuplicateStates()
    {
        mountArsiv();
        const QString filmler = makeDir(u"arsiv/Filmler"_s);
        const qint64 id = addOk(filmler).id;
        QSignalSpy status(m_service.get(), &FolderService::statusChanged);

        QVERIFY(QDir(filmler).removeRecursively());
        m_service->refresh();
        QCOMPARE(m_service->folder(id)->status, FolderStatus::MissingOnDisk);
        QCOMPARE(status.count(), 1);

        makeDir(u"arsiv/Filmler"_s);
        m_volumes->mount(FakeVolumeSource::volume(kArsiv, fsPath(u"klon"_s), u"ARSIV"_s, u"/"_s, 0x999));
        QCOMPARE(m_service->folder(id)->status, FolderStatus::DuplicateUuid);
        QCOMPARE(m_service->duplicateDiskName(), u"ARSIV"_s);
        QCOMPARE(m_service->model()->data(m_service->model()->index(0), FolderListModel::StatusRole).toString(),
                 u"duplicate"_s);
    }

    // Review T-007: a path-mode folder on a network share whose share is not mounted: the empty mount point directory
    // on the system disk must not count as the folder (US-021).
    void unmountedShareIsOffline()
    {
        m_volumes->mount(FakeVolumeSource::volume(u"ROOT-UUID"_s, m_root, u"Sistem"_s));
        m_volumes->mount(FakeVolumeSource::share(u"nas:/export"_s, fsPath(u"nas"_s)));
        const QString belgesel = makeDir(u"nas/Belgeseller"_s);
        const qint64 id = addOk(belgesel).id;
        QCOMPARE(m_service->folder(id)->identityMode, FolderIdentityMode::Path);
        QCOMPARE(m_service->folder(id)->status, FolderStatus::Online);

        QVERIFY(m_volumes->unmount(fsPath(u"nas"_s))); // the directory itself stays (readable, on the root disk)
        QVERIFY(QFileInfo(belgesel).isDir());
        QCOMPARE(m_service->folder(id)->status, FolderStatus::Offline);
    }

    // AC 7: removal deletes the folder, its files, playback state, subtitle rows and copies; nothing in the archive
    // changes. An offline folder can be removed too.
    void removeDeletesOnlyMakaraRecords()
    {
        mountArsiv();
        const QString filmler = makeDir(u"arsiv/Filmler"_s);
        touch(filmler + u"/Film (2020).mkv"_s);
        touch(filmler + u"/Film (2020).srt"_s);
        const QString diziler = makeDir(u"arsiv/Diziler"_s);
        const qint64 id = addOk(filmler).id;
        const qint64 keep = addOk(diziler).id;

        MediaFileRepository files(*m_database, m_clock);
        const auto fileIds = files.upsertBatch(id, {ScannedFile{.relPath = u"Film (2020).mkv"_s,
                                                                .sizeBytes = 5,
                                                                .mtime = 1,
                                                                .parsedKind = ParsedKind::Movie,
                                                                .parsedTitle = u"Film"_s,
                                                                .parsedYear = 2020,
                                                                .parsedSeason = std::nullopt,
                                                                .parsedEpisode = std::nullopt,
                                                                .seriesGroupKey = {}}});
        QVERIFY(fileIds);
        const qint64 fileId = fileIds->first();
        QVERIFY(PlaybackStateRepository(*m_database, m_clock).savePosition(fileId, 42.0, 100.0));
        const QString copyDir = m_dir->dataFilePath(u"subtitles/"_s + QString::number(fileId));
        touch(copyDir + u"/Film.tr.srt"_s);
        QVERIFY(SubtitleRepository(*m_database, m_clock)
                    .add(NewSubtitle{.fileId = fileId,
                                     .storedPath = u"subtitles/"_s + QString::number(fileId) + u"/Film.tr.srt"_s,
                                     .displayName = u"Film.tr.srt"_s,
                                     .language = u"tr"_s,
                                     .source = SubtitleSource::File,
                                     .providerFileId = {}}));
        m_service->refresh();
        QCOMPARE(m_service->folder(id)->itemCount, 1);

        const QStringList archiveBefore = listTree(fsPath(u"arsiv"_s));
        QVERIFY(m_volumes->unmount(fsPath(u"arsiv"_s))); // offline folders are removable too
        QCOMPARE(m_service->folder(id)->status, FolderStatus::Offline);

        QSignalSpy status(m_service.get(), &FolderService::statusChanged);
        QVERIFY(m_service->removeFolder(id));
        QVERIFY(!m_service->folder(id));
        QVERIFY(m_service->folder(keep));
        QCOMPARE(m_service->model()->rowCount(), 1);
        QCOMPARE(status.count(), 0);
        QCOMPARE(listTree(fsPath(u"arsiv"_s)), archiveBefore); // NFR-08: archive untouched
        QVERIFY(!QFileInfo::exists(copyDir));                  // Makara's own copy is gone
        QVERIFY(!files.find(fileId)->has_value());
        QVERIFY(!PlaybackStateRepository(*m_database, m_clock).get(fileId)->has_value());
        QVERIFY(SubtitleRepository(*m_database, m_clock).listForFile(fileId)->isEmpty());

        const auto missing = m_service->removeFolder(id);
        QVERIFY(!missing);
        QCOMPARE(missing.error().code, ErrorCode::NotFound);
        QVERIFY(!m_service->remove(id).isEmpty());
    }

    // A new service (next start) shows the stored folders with their current state right away.
    void foldersAreResolvedAtStart()
    {
        mountArsiv();
        const QString filmler = makeDir(u"arsiv/Filmler"_s);
        addOk(filmler);
        m_service.reset();
        m_volumes->clear();
        m_service = std::make_unique<FolderService>(*m_database, *m_volumes, m_clock, RealFileSystemProbe::instance(),
                                                    FolderService::Options{});
        QCOMPARE(m_service->folders().size(), 1);
        QCOMPARE(m_service->folders().first().status, FolderStatus::Offline);
        QCOMPARE(m_service->folders().first().diskName, u"ARSIV"_s);
        QCOMPARE(m_service->folders().first().mountPoint, fsPath(u"arsiv"_s)); // last seen, for the details
    }

    // T-050: only a folder that could be added is asked about, and asking adds nothing.
    void temporaryLocationNeedsAWarning()
    {
        mountArsiv();
        m_volumes->setTemporaryPath(fsPath(u"gecici"_s));
        const QString temporary = makeDir(u"gecici/Filmler"_s);
        const QString normal = makeDir(u"arsiv/Filmler"_s);
        QVERIFY(QFile::link(temporary, fsPath(u"baglanti"_s)));

        QVERIFY(m_service->needsTemporaryWarning(temporary));
        QVERIFY(m_service->needsTemporaryWarning(fsPath(u"baglanti"_s)));
        QVERIFY(!m_service->needsTemporaryWarning(normal));
        QVERIFY(!m_service->needsTemporaryWarning(fsPath(u"gecici/yok"_s)));
        QVERIFY(m_service->isTemporaryUrl(QUrl::fromLocalFile(temporary)));
        QVERIFY(!m_service->isTemporaryUrl(QUrl(u"smb://nas/film"_s)));
        QCOMPARE(m_service->folders().size(), 0);

        QVERIFY(addOk(temporary).id > 0);
        QVERIFY(!m_service->needsTemporaryWarning(temporary)); // a duplicate: its error, no question
    }

    // QML entry point: file:// URL from the FolderDialog.
    void addFromUrl()
    {
        mountArsiv();
        const QString filmler = makeDir(u"arsiv/Filmler"_s);
        QCOMPARE(m_service->addFromUrl(QUrl::fromLocalFile(filmler)), QString());
        QCOMPARE(m_service->addFromUrl(QUrl::fromLocalFile(filmler)),
                 FolderService::errorMessage(FolderService::AddError::Duplicate));
    }
};

QTEST_GUILESS_MAIN(TestFolderService)
#include "tst_folder_service.moc"
