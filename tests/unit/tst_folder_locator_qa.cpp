// SPDX-License-Identifier: GPL-3.0-or-later
// QA (T-007): independent checks of the US-033 folder state rules (FolderLocator) beyond the developer's tests:
// offline folders never become MissingOnDisk, the exact US-033 remount scenario, real-world UUID shapes
// (NTFS / FAT / exFAT upper-case hex), Unicode and space paths, foreign mounts inside the folder's path.
#include "FakeVolumeSource.h"
#include "TempDataDir.h"
#include "platform/FolderLocator.h"
#include "platform/LanguageManager.h"

#include <QSet>
#include <QtTest>

#include <memory>

namespace {

// Directories that "exist" are listed explicitly; everything else is missing.
class QaProbe final : public FileSystemProbe
{
public:
    QaProbe(std::initializer_list<QString> dirs = {})
        : m_dirs(dirs)
    {}
    [[nodiscard]] bool exists(const QString &path) const override { return m_dirs.contains(path); }
    [[nodiscard]] bool isReadableDir(const QString &path) const override { return m_dirs.contains(path); }

private:
    QSet<QString> m_dirs;
};

// Every directory exists: the most hostile probe for "offline must stay offline".
class EverythingExistsProbe final : public FileSystemProbe
{
public:
    [[nodiscard]] bool exists(const QString & /*path*/) const override { return true; }
    [[nodiscard]] bool isReadableDir(const QString & /*path*/) const override { return true; }
};

FolderRecord uuidFolder(const QString &uuid, const QString &relPath, const QString &lastAbsPath)
{
    FolderRecord folder;
    folder.id = 7;
    folder.identityMode = FolderIdentityMode::Uuid;
    folder.volumeUuid = uuid;
    folder.relPath = relPath;
    folder.lastAbsPath = lastAbsPath;
    return folder;
}

const QString kArsiv = QStringLiteral("5f0c2e7a-1b2c-4d5e-8f90-a1b2c3d4e5f6");
const QString kNtfs = QStringLiteral("0123456789ABCDEF"); // NTFS serial as udev/lsblk print it
const QString kFat = QStringLiteral("0162-6D38");         // FAT/exFAT serial as udev/lsblk print it

} // namespace

class TestFolderLocatorQa : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        m_dir = std::make_unique<TempDataDir>();
        m_languages = std::make_unique<LanguageManager>(
            LanguageManager::Options{.settingsFile = m_dir->configFilePath(QStringLiteral("makara.conf"))});
        m_languages->setLanguage(QStringLiteral("en"));
    }
    void cleanupTestCase()
    {
        m_languages.reset();
        m_dir.reset();
    }

    // QA (T-007), US-021/US-030/US-033: whatever is on disk, a folder whose UUID is not mounted is Offline,
    // never MissingOnDisk or Online.
    void offlineFolderIsNeverMissingOnDisk_data()
    {
        QTest::addColumn<QList<MountedVolume>>("volumes");
        QTest::newRow("nothing mounted") << QList<MountedVolume>{};
        QTest::newRow("only the system disk")
            << QList<MountedVolume>{FakeVolumeSource::volume(QStringLiteral("root"), QStringLiteral("/"))};
        QTest::newRow("other disk on the old mount point") << QList<MountedVolume>{FakeVolumeSource::volume(
            QStringLiteral("other"), QStringLiteral("/media/u/Arsiv"), QStringLiteral("Arsiv"))};
        QTest::newRow("other disk with the same label elsewhere") << QList<MountedVolume>{FakeVolumeSource::volume(
            QStringLiteral("other"), QStringLiteral("/media/u/Arsiv1"), QStringLiteral("Arsiv"))};
        QTest::newRow("network share on the old mount point") << QList<MountedVolume>{
            FakeVolumeSource::share(QStringLiteral("nas:/x"), QStringLiteral("/media/u/Arsiv"))};
        MountedVolume noUuid = FakeVolumeSource::volume({}, QStringLiteral("/media/u/Arsiv"));
        QTest::newRow("uuid-less block device on the old mount point") << QList<MountedVolume>{noUuid};
    }
    void offlineFolderIsNeverMissingOnDisk()
    {
        QFETCH(QList<MountedVolume>, volumes);
        const FolderResolution r = FolderLocator::resolve(
            uuidFolder(kArsiv, QStringLiteral("/Filmler"), QStringLiteral("/media/u/Arsiv/Filmler")), volumes,
            EverythingExistsProbe{});
        QCOMPARE(r.status, FolderStatus::Offline);
        QCOMPARE(r.absPath, QStringLiteral("/media/u/Arsiv/Filmler")); // the last known path is kept
        QVERIFY(!r.remounted);
        QVERIFY(r.mountPoint.isEmpty());
    }

    // QA (T-007), US-033 scenario 1 + 5 together: the disk moved to Arsiv1 while another disk took Arsiv.
    void remountedWhileAnotherDiskTookTheOldPath()
    {
        FakeVolumeSource source;
        source.mount(FakeVolumeSource::volume(QStringLiteral("other"), QStringLiteral("/media/u/Arsiv"),
                                              QStringLiteral("Baska")));
        source.mount(FakeVolumeSource::volume(kArsiv, QStringLiteral("/media/u/Arsiv1"), QStringLiteral("Arsiv")));
        const QaProbe probe{QStringLiteral("/media/u/Arsiv/Filmler"), QStringLiteral("/media/u/Arsiv1/Filmler")};

        const FolderResolution r = FolderLocator::resolve(
            uuidFolder(kArsiv, QStringLiteral("/Filmler"), QStringLiteral("/media/u/Arsiv/Filmler")), source.volumes(),
            probe);
        QCOMPARE(r.status, FolderStatus::Online);
        QCOMPARE(r.absPath, QStringLiteral("/media/u/Arsiv1/Filmler"));
        QCOMPARE(r.mountPoint, QStringLiteral("/media/u/Arsiv1"));
        QVERIFY(r.remounted);
        QCOMPARE(r.previousPath, QStringLiteral("/media/u/Arsiv/Filmler"));
        QCOMPARE(r.diskName, QStringLiteral("Arsiv"));
    }

    // QA (T-007): DuplicateUuid wins over "folder missing": a cloned disk never yields MissingOnDisk.
    void duplicateUuidEvenIfFolderMissingEverywhere()
    {
        const QList<MountedVolume> volumes{
            FakeVolumeSource::volume(kArsiv, QStringLiteral("/media/u/Arsiv"), {}, QStringLiteral("/"), 0x811),
            FakeVolumeSource::volume(kArsiv, QStringLiteral("/media/u/Arsiv1"), {}, QStringLiteral("/"), 0x821),
        };
        const FolderResolution r = FolderLocator::resolve(
            uuidFolder(kArsiv, QStringLiteral("/Filmler"), QStringLiteral("/media/u/Arsiv/Filmler")), volumes,
            QaProbe{});
        QCOMPARE(r.status, FolderStatus::DuplicateUuid);
    }

    // QA (T-007): real-world UUID shapes (NTFS, FAT/exFAT upper-case hex as udev reports them) round-trip through
    // identifyPath -> resolve, including a remount to another path (udisks /run/media vs /media).
    void realWorldUuidShapesRoundTrip_data()
    {
        QTest::addColumn<QString>("uuid");
        QTest::addColumn<QString>("fsType");
        QTest::newRow("ntfs3") << kNtfs << QStringLiteral("ntfs3");
        QTest::newRow("fuseblk (ntfs-3g)") << kNtfs << QStringLiteral("fuseblk");
        QTest::newRow("exfat") << kFat << QStringLiteral("exfat");
        QTest::newRow("vfat") << kFat << QStringLiteral("vfat");
        QTest::newRow("ext4") << kArsiv << QStringLiteral("ext4");
    }
    void realWorldUuidShapesRoundTrip()
    {
        QFETCH(QString, uuid);
        QFETCH(QString, fsType);
        MountedVolume disk = FakeVolumeSource::volume(uuid, QStringLiteral("/run/media/u/Elements"),
                                                      QStringLiteral("Elements"), QStringLiteral("/"), 0x801);
        disk.fsType = fsType;
        disk.device = QStringLiteral("/dev/sda1");
        const QList<MountedVolume> before{FakeVolumeSource::volume(QStringLiteral("root"), QStringLiteral("/")), disk};

        const PathIdentity id = FolderLocator::identifyPath(QStringLiteral("/run/media/u/Elements/Diziler/"), before);
        QCOMPARE(id.mode, FolderIdentityMode::Uuid);
        QCOMPARE(id.volumeUuid, uuid);
        QCOMPARE(id.relPath, QStringLiteral("/Diziler"));
        QCOMPARE(id.diskName, QStringLiteral("Elements"));

        const FolderRecord folder = uuidFolder(id.volumeUuid, id.relPath, id.absPath);
        const FolderResolution same =
            FolderLocator::resolve(folder, before, QaProbe{QStringLiteral("/run/media/u/Elements/Diziler")});
        QCOMPARE(same.status, FolderStatus::Online);
        QVERIFY(!same.remounted);

        disk.mountPoint = QStringLiteral("/media/u/Elements");
        disk.devNum = 0x821; // plugged into another port
        const FolderResolution moved = FolderLocator::resolve(folder, {before.first(), disk},
                                                              QaProbe{QStringLiteral("/media/u/Elements/Diziler")});
        QCOMPARE(moved.status, FolderStatus::Online);
        QVERIFY(moved.remounted);
        QCOMPARE(moved.absPath, QStringLiteral("/media/u/Elements/Diziler"));
    }

    // QA (T-007): spaces and Turkish characters in the label / mount point / folder survive the round trip.
    void unicodeAndSpacesRoundTrip()
    {
        const QString mp = QStringLiteral("/media/ü/Film Arşivi");
        const QList<MountedVolume> volumes{FakeVolumeSource::volume(QStringLiteral("root"), QStringLiteral("/")),
                                           FakeVolumeSource::volume(kArsiv, mp, QStringLiteral("Film Arşivi"))};
        const PathIdentity id = FolderLocator::identifyPath(mp + QStringLiteral("/Yabancı Diziler"), volumes);
        QCOMPARE(id.mode, FolderIdentityMode::Uuid);
        QCOMPARE(id.relPath, QStringLiteral("/Yabancı Diziler"));
        QCOMPARE(id.diskName, QStringLiteral("Film Arşivi"));
        const FolderResolution r = FolderLocator::resolve(uuidFolder(kArsiv, id.relPath, id.absPath), volumes,
                                                          QaProbe{mp + QStringLiteral("/Yabancı Diziler")});
        QCOMPARE(r.status, FolderStatus::Online);
        QVERIFY(!r.remounted);
    }

    // QA (T-007): "/media/u/Arsiv1" is not inside "/media/u/Arsiv" (component-wise prefix).
    void siblingMountPointWithCommonPrefix()
    {
        const QList<MountedVolume> volumes{
            FakeVolumeSource::volume(QStringLiteral("root"), QStringLiteral("/")),
            FakeVolumeSource::volume(kArsiv, QStringLiteral("/media/u/Arsiv")),
            FakeVolumeSource::volume(QStringLiteral("other"), QStringLiteral("/media/u/Arsiv1")),
        };
        const PathIdentity id = FolderLocator::identifyPath(QStringLiteral("/media/u/Arsiv1/Filmler"), volumes);
        QCOMPARE(id.volumeUuid, QStringLiteral("other"));
        QCOMPARE(id.relPath, QStringLiteral("/Filmler"));
    }

    // QA (T-007): a trailing slash in the stored last path is not a "remount".
    void trailingSlashInLastPathIsNotARemount()
    {
        const QList<MountedVolume> volumes{FakeVolumeSource::volume(kArsiv, QStringLiteral("/media/u/Arsiv"))};
        const FolderResolution r = FolderLocator::resolve(
            uuidFolder(kArsiv, QStringLiteral("/Filmler"), QStringLiteral("/media/u/Arsiv/Filmler/")), volumes,
            QaProbe{QStringLiteral("/media/u/Arsiv/Filmler")});
        QCOMPARE(r.status, FolderStatus::Online);
        QVERIFY(!r.remounted);
    }

    // QA (T-007), US-033 scenario 5 variant: another disk mounted ON the folder's path (or one of its parents
    // below the mount point) hides the folder; its files must not be taken as this folder's. Expected: not Online.
    void foreignMountInsideFolderPathIsNotOnline()
    {
        const QList<MountedVolume> volumes{
            FakeVolumeSource::volume(kArsiv, QStringLiteral("/media/u/Arsiv"), {}, QStringLiteral("/"), 0x811),
            FakeVolumeSource::volume(QStringLiteral("other"), QStringLiteral("/media/u/Arsiv/Filmler"), {},
                                     QStringLiteral("/"), 0x821),
        };
        const FolderResolution r = FolderLocator::resolve(
            uuidFolder(kArsiv, QStringLiteral("/Filmler"), QStringLiteral("/media/u/Arsiv/Filmler")), volumes,
            EverythingExistsProbe{});
        QEXPECT_FAIL("",
                     "QA finding (minor): a foreign mount on/above the folder path below the disk's mount point "
                     "is not detected; the folder resolves Online and shows the other disk's files",
                     Continue);
        QVERIFY(r.status != FolderStatus::Online);
    }

private:
    std::unique_ptr<TempDataDir> m_dir;
    std::unique_ptr<LanguageManager> m_languages;
};

QTEST_GUILESS_MAIN(TestFolderLocatorQa)
#include "tst_folder_locator_qa.moc"
