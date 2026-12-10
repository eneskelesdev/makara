// SPDX-License-Identifier: GPL-3.0-or-later
// T-007: FolderLocator (US-033, ADR-006): folder state rules, identity of an added folder, disk name.
#include "FakeVolumeSource.h"
#include "TempDataDir.h"
#include "platform/FolderLocator.h"
#include "platform/LanguageManager.h"

#include <QSet>
#include <QtTest>

#include <memory>

namespace {

// Directories that "exist" are listed explicitly; everything else is missing.
class FakeFileSystemProbe final : public FileSystemProbe
{
public:
    explicit FakeFileSystemProbe(std::initializer_list<QString> dirs = {})
        : m_dirs(dirs)
    {}
    void addDir(const QString &path) { m_dirs.insert(path); }

    [[nodiscard]] bool exists(const QString &path) const override { return m_dirs.contains(path); }
    [[nodiscard]] bool isReadableDir(const QString &path) const override { return m_dirs.contains(path); }

private:
    QSet<QString> m_dirs;
};

const QString kUuid = QStringLiteral("1111-aaaa");
const QString kOtherUuid = QStringLiteral("2222-bbbb");

FolderRecord uuidFolder(const QString &uuid, const QString &relPath, const QString &lastAbsPath)
{
    FolderRecord folder;
    folder.id = 1;
    folder.identityMode = FolderIdentityMode::Uuid;
    folder.volumeUuid = uuid;
    folder.relPath = relPath;
    folder.lastAbsPath = lastAbsPath;
    return folder;
}

FolderRecord pathFolder(const QString &path)
{
    FolderRecord folder;
    folder.id = 2;
    folder.identityMode = FolderIdentityMode::Path;
    folder.relPath = path;
    folder.lastAbsPath = path;
    return folder;
}

} // namespace

class TestFolderLocator : public QObject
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

    // (a) UUID mounted and folder present -> Online, absPath = mountPoint + relPath.
    void onlineWhenUuidMountedAndFolderExists()
    {
        FakeVolumeSource source;
        source.mount(FakeVolumeSource::volume(QStringLiteral("root-uuid"), QStringLiteral("/")));
        source.mount(FakeVolumeSource::volume(kUuid, QStringLiteral("/media/u/Arsiv"), QStringLiteral("Arsiv")));
        const FakeFileSystemProbe probe{QStringLiteral("/media/u/Arsiv/Filmler")};

        const FolderResolution r = FolderLocator::resolve(
            uuidFolder(kUuid, QStringLiteral("/Filmler"), QStringLiteral("/media/u/Arsiv/Filmler")), source.volumes(),
            probe);
        QCOMPARE(r.status, FolderStatus::Online);
        QCOMPARE(r.absPath, QStringLiteral("/media/u/Arsiv/Filmler"));
        QCOMPARE(r.mountPoint, QStringLiteral("/media/u/Arsiv"));
        QCOMPARE(r.diskName, QStringLiteral("Arsiv"));
        QVERIFY(!r.remounted);
        QVERIFY(r.previousPath.isEmpty());
    }

    void onlineAtFileSystemRoot()
    {
        const QList<MountedVolume> volumes{FakeVolumeSource::volume(kUuid, QStringLiteral("/media/u/Arsiv"))};
        const FakeFileSystemProbe probe{QStringLiteral("/media/u/Arsiv")};
        const FolderResolution r = FolderLocator::resolve(
            uuidFolder(kUuid, QStringLiteral("/"), QStringLiteral("/media/u/Arsiv")), volumes, probe);
        QCOMPARE(r.status, FolderStatus::Online);
        QCOMPARE(r.absPath, QStringLiteral("/media/u/Arsiv"));
    }

    // (b) UUID not mounted -> Offline; the last known path and the last seen disk name are kept.
    void offlineWhenUuidNotMounted()
    {
        const QList<MountedVolume> volumes{FakeVolumeSource::volume(QStringLiteral("root-uuid"), QStringLiteral("/"))};
        const FakeFileSystemProbe probe{QStringLiteral("/media/u/Arsiv/Filmler")}; // even a stale directory
        const FolderRecord folder =
            uuidFolder(kUuid, QStringLiteral("/Filmler"), QStringLiteral("/media/u/Arsiv/Filmler"));

        const FolderResolution r = FolderLocator::resolve(folder, volumes, probe);
        QCOMPARE(r.status, FolderStatus::Offline);
        QCOMPARE(r.absPath, QStringLiteral("/media/u/Arsiv/Filmler"));
        QVERIFY(!r.remounted);

        const VolumeRecord lastSeen{.uuid = kUuid,
                                    .label = QStringLiteral("Arşiv"),
                                    .lastMountPoint = QStringLiteral("/media/u/Arsiv"),
                                    .lastSeenAt = 1};
        QCOMPARE(FolderLocator::resolve(folder, volumes, probe, lastSeen).diskName, QStringLiteral("Arşiv"));
        const VolumeRecord unlabeled{
            .uuid = kUuid, .label = {}, .lastMountPoint = QStringLiteral("/media/u/Arsiv"), .lastSeenAt = 1};
        QCOMPARE(FolderLocator::resolve(folder, volumes, probe, unlabeled).diskName, QStringLiteral("Arsiv"));
        QCOMPARE(FolderLocator::resolve(folder, {}, probe).diskName, QStringLiteral("/media/u/Arsiv/Filmler"));
    }

    // (c) Another disk on the old mount point -> Offline (never "the same folder").
    void offlineWhenOtherDiskOnOldMountPoint()
    {
        FakeVolumeSource source;
        source.mount(FakeVolumeSource::volume(kOtherUuid, QStringLiteral("/media/u/Arsiv"), QStringLiteral("Baska")));
        const FakeFileSystemProbe probe{QStringLiteral("/media/u/Arsiv/Filmler")};

        const FolderResolution r = FolderLocator::resolve(
            uuidFolder(kUuid, QStringLiteral("/Filmler"), QStringLiteral("/media/u/Arsiv/Filmler")), source.volumes(),
            probe);
        QCOMPARE(r.status, FolderStatus::Offline);
        QVERIFY(r.mountPoint.isEmpty());
        QVERIFY(!r.remounted);
    }

    // (d) UUID mounted at a different mount point -> Online, remounted, previousPath = old path.
    void onlineAndRemountedAtNewMountPoint()
    {
        FakeVolumeSource source;
        source.mount(FakeVolumeSource::volume(kUuid, QStringLiteral("/media/u/Arsiv1"), QStringLiteral("Arsiv")));
        const FakeFileSystemProbe probe{QStringLiteral("/media/u/Arsiv1/Filmler")};

        const FolderResolution r = FolderLocator::resolve(
            uuidFolder(kUuid, QStringLiteral("/Filmler"), QStringLiteral("/media/u/Arsiv/Filmler")), source.volumes(),
            probe);
        QCOMPARE(r.status, FolderStatus::Online);
        QCOMPARE(r.absPath, QStringLiteral("/media/u/Arsiv1/Filmler"));
        QVERIFY(r.remounted);
        QCOMPARE(r.previousPath, QStringLiteral("/media/u/Arsiv/Filmler"));
    }

    // (e) UUID mounted but the folder is not on the disk -> MissingOnDisk.
    void missingOnDiskWhenFolderGone()
    {
        const QList<MountedVolume> volumes{FakeVolumeSource::volume(kUuid, QStringLiteral("/media/u/Arsiv"))};
        const FakeFileSystemProbe probe{QStringLiteral("/media/u/Arsiv")};
        const FolderResolution r = FolderLocator::resolve(
            uuidFolder(kUuid, QStringLiteral("/Filmler"), QStringLiteral("/media/u/Arsiv/Filmler")), volumes, probe);
        QCOMPARE(r.status, FolderStatus::MissingOnDisk);
        QCOMPARE(r.absPath, QStringLiteral("/media/u/Arsiv/Filmler"));
        QCOMPARE(r.diskName, QStringLiteral("Arsiv"));
    }

    // (f) The same UUID on two different devices -> DuplicateUuid, whatever exists on disk.
    void duplicateUuidOnTwoDevices()
    {
        const QList<MountedVolume> volumes{
            FakeVolumeSource::volume(kUuid, QStringLiteral("/media/u/Arsiv"), QStringLiteral("Arsiv"), {}, 0x811),
            FakeVolumeSource::volume(kUuid, QStringLiteral("/media/u/Arsiv1"), QStringLiteral("Arsiv"), {}, 0x821),
        };
        const FakeFileSystemProbe probe{QStringLiteral("/media/u/Arsiv/Filmler"),
                                        QStringLiteral("/media/u/Arsiv1/Filmler")};
        const FolderResolution r = FolderLocator::resolve(
            uuidFolder(kUuid, QStringLiteral("/Filmler"), QStringLiteral("/media/u/Arsiv/Filmler")), volumes, probe);
        QCOMPARE(r.status, FolderStatus::DuplicateUuid);
        QCOMPARE(r.absPath, QStringLiteral("/media/u/Arsiv/Filmler")); // last known path, not a guess
        QCOMPARE(r.diskName, QStringLiteral("Arsiv"));
        QVERIFY(!r.remounted);
    }

    // Without device numbers the mount source decides whether two mounts are one file system.
    void duplicateUuidByDeviceNameWithoutNumbers()
    {
        MountedVolume a = FakeVolumeSource::volume(kUuid, QStringLiteral("/a"));
        MountedVolume b = FakeVolumeSource::volume(kUuid, QStringLiteral("/b"));
        a.devNum = 0;
        b.devNum = 0;
        a.device = QStringLiteral("/dev/sdb1");
        b.device = QStringLiteral("/dev/sdc1");
        const FakeFileSystemProbe probe{QStringLiteral("/a/F"), QStringLiteral("/b/F")};
        const FolderRecord folder = uuidFolder(kUuid, QStringLiteral("/F"), QStringLiteral("/a/F"));
        QCOMPARE(FolderLocator::resolve(folder, {a, b}, probe).status, FolderStatus::DuplicateUuid);
        b.device = a.device;
        QCOMPARE(FolderLocator::resolve(folder, {a, b}, probe).status, FolderStatus::Online);
    }

    // (g) Two mounts of the same device (btrfs subvolumes / bind mount) are not a conflict.
    void sameDeviceMountedTwiceIsNotAConflict()
    {
        const quint64 dev = 0x10303;
        const QList<MountedVolume> volumes{
            FakeVolumeSource::volume(kUuid, QStringLiteral("/"), {}, QStringLiteral("/@"), dev),
            FakeVolumeSource::volume(kUuid, QStringLiteral("/home"), {}, QStringLiteral("/@home"), dev),
            FakeVolumeSource::volume(kUuid, QStringLiteral("/srv/videolar"), {}, QStringLiteral("/@home/u/Videolar"),
                                     dev),
        };
        const FakeFileSystemProbe probe{QStringLiteral("/home/u/Videolar/Filmler"),
                                        QStringLiteral("/srv/videolar/Filmler")};

        // Most specific fsRoot wins: the bind mount.
        const FolderResolution r = FolderLocator::resolve(
            uuidFolder(kUuid, QStringLiteral("/@home/u/Videolar/Filmler"), QStringLiteral("/srv/videolar/Filmler")),
            volumes, probe);
        QCOMPARE(r.status, FolderStatus::Online);
        QCOMPARE(r.absPath, QStringLiteral("/srv/videolar/Filmler"));
        QVERIFY(!r.remounted);
        QCOMPARE(r.diskName, QStringLiteral("videolar"));

        // Subvolume @home at /home.
        const FolderResolution home = FolderLocator::resolve(
            uuidFolder(kUuid, QStringLiteral("/@home/u/Diziler"), QStringLiteral("/home/u/Diziler")), volumes,
            FakeFileSystemProbe{QStringLiteral("/home/u/Diziler")});
        QCOMPARE(home.status, FolderStatus::Online);
        QCOMPARE(home.absPath, QStringLiteral("/home/u/Diziler"));

        // Subvolume @ at "/".
        const FolderResolution sys =
            FolderLocator::resolve(uuidFolder(kUuid, QStringLiteral("/@/srv/media"), QStringLiteral("/srv/media")),
                                   volumes, FakeFileSystemProbe{QStringLiteral("/srv/media")});
        QCOMPARE(sys.status, FolderStatus::Online);
        QCOMPARE(sys.absPath, QStringLiteral("/srv/media"));
        QCOMPARE(sys.diskName, QStringLiteral("System disk"));
    }

    void bindMountsWithSameRootPreferTheLastKnownPath()
    {
        const quint64 dev = 0x811;
        const QList<MountedVolume> volumes{
            FakeVolumeSource::volume(kUuid, QStringLiteral("/media/u/A"), {}, QStringLiteral("/"), dev),
            FakeVolumeSource::volume(kUuid, QStringLiteral("/mnt/b"), {}, QStringLiteral("/"), dev),
        };
        const FakeFileSystemProbe probe{QStringLiteral("/media/u/A/F"), QStringLiteral("/mnt/b/F")};
        const FolderResolution r =
            FolderLocator::resolve(uuidFolder(kUuid, QStringLiteral("/F"), QStringLiteral("/mnt/b/F")), volumes, probe);
        QCOMPARE(r.status, FolderStatus::Online);
        QCOMPARE(r.absPath, QStringLiteral("/mnt/b/F"));
        QVERIFY(!r.remounted);
    }

    // The file system is mounted but only another subvolume of it: the folder is not reachable -> Offline.
    void otherSubvolumeOnlyIsOffline()
    {
        const QList<MountedVolume> volumes{
            FakeVolumeSource::volume(kUuid, QStringLiteral("/"), {}, QStringLiteral("/@"), 0x10303)};
        const FolderResolution r = FolderLocator::resolve(
            uuidFolder(kUuid, QStringLiteral("/@home/u/Filmler"), QStringLiteral("/home/u/Filmler")), volumes,
            FakeFileSystemProbe{QStringLiteral("/home/u/Filmler")});
        QCOMPARE(r.status, FolderStatus::Offline);
    }

    // A mount hidden by a later mount on the same mount point is not reachable.
    void overmountedVolumeIsOffline()
    {
        FakeVolumeSource source;
        source.mount(FakeVolumeSource::volume(kUuid, QStringLiteral("/media/u/Arsiv")));
        source.mount(FakeVolumeSource::volume(kOtherUuid, QStringLiteral("/media/u/Arsiv")));
        const FolderResolution r = FolderLocator::resolve(
            uuidFolder(kUuid, QStringLiteral("/Filmler"), QStringLiteral("/media/u/Arsiv/Filmler")), source.volumes(),
            FakeFileSystemProbe{QStringLiteral("/media/u/Arsiv/Filmler")});
        QCOMPARE(r.status, FolderStatus::Offline);
    }

    // (h) Path mode: reachable -> Online, otherwise Offline; the disk name is the folder path.
    void pathMode()
    {
        const QList<MountedVolume> volumes{
            FakeVolumeSource::share(QStringLiteral("nas:/export"), QStringLiteral("/mnt/nas"))};
        const FolderRecord folder = pathFolder(QStringLiteral("/mnt/nas/Filmler"));

        const FolderResolution online =
            FolderLocator::resolve(folder, volumes, FakeFileSystemProbe{QStringLiteral("/mnt/nas/Filmler")});
        QCOMPARE(online.status, FolderStatus::Online);
        QCOMPARE(online.absPath, QStringLiteral("/mnt/nas/Filmler"));
        QCOMPARE(online.diskName, QStringLiteral("/mnt/nas/Filmler"));
        QVERIFY(!online.remounted);

        const FolderResolution offline = FolderLocator::resolve(folder, volumes, FakeFileSystemProbe{});
        QCOMPARE(offline.status, FolderStatus::Offline);
        QCOMPARE(offline.absPath, QStringLiteral("/mnt/nas/Filmler"));
    }

    // T-009 (review T-007): path mode counts only if the mount holding the path has no UUID. An unmounted share leaves
    // its (readable, empty) mount point directory on the system disk: Offline, never "an empty folder" (US-021).
    void pathModeUnmountedShareOnSystemDiskIsOffline()
    {
        const FolderRecord folder = pathFolder(QStringLiteral("/mnt/nas/Filmler"));
        const FakeFileSystemProbe probe{QStringLiteral("/mnt/nas/Filmler")};
        const MountedVolume root = FakeVolumeSource::volume(kUuid, QStringLiteral("/"));
        const MountedVolume share = FakeVolumeSource::share(QStringLiteral("nas:/export"), QStringLiteral("/mnt/nas"));

        QCOMPARE(FolderLocator::resolve(folder, {root, share}, probe).status, FolderStatus::Online);
        QCOMPARE(FolderLocator::resolve(folder, {root, share}, probe).mountPoint, QStringLiteral("/mnt/nas"));
        QCOMPARE(FolderLocator::resolve(folder, {root}, probe).status, FolderStatus::Offline);
        // T-012 (review T-009): the system disk below the unmounted share is not the folder's mount point.
        QVERIFY(FolderLocator::resolve(folder, {root}, probe).mountPoint.isEmpty());
        // No listed mount holds the path at all (e.g. no mount table): the path alone decides.
        QCOMPARE(FolderLocator::resolve(folder, {}, probe).status, FolderStatus::Online);
        // A UUID-less root file system (libudev gave none): the folder was identified by path on it; still Online.
        MountedVolume bareRoot = root;
        bareRoot.uuid.clear();
        QCOMPARE(FolderLocator::resolve(folder, {bareRoot}, probe).status, FolderStatus::Online);
    }

    // T-009: UUIDs are compared case-insensitively (tools differ in how they print FAT/NTFS serials).
    void uuidMatchIgnoresCase()
    {
        const QList<MountedVolume> volumes{FakeVolumeSource::volume(QStringLiteral("ABCD-1234"), "/media/u/Arsiv")};
        const FolderResolution r =
            FolderLocator::resolve(uuidFolder(QStringLiteral("abcd-1234"), QStringLiteral("/Filmler"),
                                              QStringLiteral("/media/u/Arsiv/Filmler")),
                                   volumes, FakeFileSystemProbe{QStringLiteral("/media/u/Arsiv/Filmler")});
        QCOMPARE(r.status, FolderStatus::Online);
    }

    // T-009 (QA T-007): another disk mounted later on the folder path or between the disk's mount point and the
    // folder hides it (Offline). A mount inside the folder, or one made before the disk (so hidden by it), does not.
    void laterMountOnTheFolderPathHidesIt()
    {
        const FakeFileSystemProbe probe{QStringLiteral("/media/u/Arsiv/Filmler")};
        const FolderRecord folder =
            uuidFolder(kUuid, QStringLiteral("/Filmler"), QStringLiteral("/media/u/Arsiv/Filmler"));
        const MountedVolume disk = FakeVolumeSource::volume(kUuid, QStringLiteral("/media/u/Arsiv"));
        const auto other = [](const QString &at) { return FakeVolumeSource::volume(kOtherUuid, at); };

        QCOMPARE(FolderLocator::resolve(folder, {disk, other(QStringLiteral("/media/u/Arsiv/Filmler"))}, probe).status,
                 FolderStatus::Offline);
        QCOMPARE(FolderLocator::resolve(folder, {disk, other(QStringLiteral("/media/u/Arsiv"))}, probe).status,
                 FolderStatus::Offline); // overmounted (hidden)
        QCOMPARE(FolderLocator::resolve(folder, {disk, other(QStringLiteral("/media/u/Arsiv/Filmler/Ekstra"))}, probe)
                     .status,
                 FolderStatus::Online);
        QCOMPARE(FolderLocator::resolve(folder, {other(QStringLiteral("/media/u/Arsiv/Filmler")), disk}, probe).status,
                 FolderStatus::Online);
        QCOMPARE(FolderLocator::resolve(folder, {disk, other(QStringLiteral("/media/u/Arsiv2"))}, probe).status,
                 FolderStatus::Online); // "/media/u/Arsiv2" is not within "/media/u/Arsiv"
    }

    // State follows the volume list of a FakeVolumeSource through plug / unplug / remount.
    void followsVolumeChanges()
    {
        FakeVolumeSource source;
        FakeFileSystemProbe probe{QStringLiteral("/media/u/Arsiv/Filmler"), QStringLiteral("/media/u/Arsiv1/Filmler")};
        const FolderRecord folder =
            uuidFolder(kUuid, QStringLiteral("/Filmler"), QStringLiteral("/media/u/Arsiv/Filmler"));

        QCOMPARE(FolderLocator::resolve(folder, source.volumes(), probe).status, FolderStatus::Offline);
        source.mount(FakeVolumeSource::volume(kUuid, QStringLiteral("/media/u/Arsiv")));
        QCOMPARE(FolderLocator::resolve(folder, source.volumes(), probe).status, FolderStatus::Online);
        source.unmount(QStringLiteral("/media/u/Arsiv"));
        QCOMPARE(FolderLocator::resolve(folder, source.volumes(), probe).status, FolderStatus::Offline);
        source.mount(FakeVolumeSource::volume(kUuid, QStringLiteral("/media/u/Arsiv1")));
        const FolderResolution moved = FolderLocator::resolve(folder, source.volumes(), probe);
        QCOMPARE(moved.status, FolderStatus::Online);
        QVERIFY(moved.remounted);
    }

    // ------------------------------------------------------------------------------------------ identifyPath
    void identifyPath_data()
    {
        QTest::addColumn<QString>("absPath");
        QTest::addColumn<int>("mode");
        QTest::addColumn<QString>("uuid");
        QTest::addColumn<QString>("relPath");
        QTest::addColumn<QString>("mountPoint");
        QTest::addColumn<QString>("diskName");

        const int uuid = static_cast<int>(FolderIdentityMode::Uuid);
        const int path = static_cast<int>(FolderIdentityMode::Path);
        QTest::newRow("external disk") << QStringLiteral("/media/u/Arsiv/Filmler") << uuid << kUuid
                                       << QStringLiteral("/Filmler") << QStringLiteral("/media/u/Arsiv")
                                       << QStringLiteral("Arsiv");
        QTest::newRow("trailing slash") << QStringLiteral("/media/u/Arsiv/Filmler/") << uuid << kUuid
                                        << QStringLiteral("/Filmler") << QStringLiteral("/media/u/Arsiv")
                                        << QStringLiteral("Arsiv");
        QTest::newRow("disk root") << QStringLiteral("/media/u/Arsiv") << uuid << kUuid << QStringLiteral("/")
                                   << QStringLiteral("/media/u/Arsiv") << QStringLiteral("Arsiv");
        QTest::newRow("prefix is not a component")
            << QStringLiteral("/media/u/Arsiv2/Filmler") << uuid << QStringLiteral("root-uuid")
            << QStringLiteral("/@/media/u/Arsiv2/Filmler") << QStringLiteral("/") << QStringLiteral("System disk");
        QTest::newRow("btrfs @home") << QStringLiteral("/home/u/Filmler") << uuid << QStringLiteral("root-uuid")
                                     << QStringLiteral("/@home/u/Filmler") << QStringLiteral("/home")
                                     << QStringLiteral("home");
        QTest::newRow("btrfs @") << QStringLiteral("/srv/media") << uuid << QStringLiteral("root-uuid")
                                 << QStringLiteral("/@/srv/media") << QStringLiteral("/")
                                 << QStringLiteral("System disk");
        QTest::newRow("bind mount") << QStringLiteral("/srv/videolar/Diziler") << uuid << QStringLiteral("root-uuid")
                                    << QStringLiteral("/@home/u/Videolar/Diziler") << QStringLiteral("/srv/videolar")
                                    << QStringLiteral("videolar");
        QTest::newRow("network share") << QStringLiteral("/mnt/nas/Filmler") << path << QString()
                                       << QStringLiteral("/mnt/nas/Filmler") << QStringLiteral("/mnt/nas")
                                       << QStringLiteral("/mnt/nas/Filmler");
        QTest::newRow("unlabeled usb") << QStringLiteral("/media/u/USB/Video") << uuid << QStringLiteral("33-CC")
                                       << QStringLiteral("/Video") << QStringLiteral("/media/u/USB")
                                       << QStringLiteral("USB");
    }
    void identifyPath()
    {
        QFETCH(QString, absPath);
        QFETCH(int, mode);
        QFETCH(QString, uuid);
        QFETCH(QString, relPath);
        QFETCH(QString, mountPoint);
        QFETCH(QString, diskName);

        const quint64 rootDev = 0x10303;
        const QList<MountedVolume> volumes{
            FakeVolumeSource::volume(QStringLiteral("root-uuid"), QStringLiteral("/"), {}, QStringLiteral("/@"),
                                     rootDev),
            FakeVolumeSource::volume(QStringLiteral("root-uuid"), QStringLiteral("/home"), {}, QStringLiteral("/@home"),
                                     rootDev),
            FakeVolumeSource::volume(QStringLiteral("root-uuid"), QStringLiteral("/srv/videolar"), {},
                                     QStringLiteral("/@home/u/Videolar"), rootDev),
            FakeVolumeSource::volume(kUuid, QStringLiteral("/media/u/Arsiv"), QStringLiteral("Arsiv")),
            FakeVolumeSource::volume(QStringLiteral("33-CC"), QStringLiteral("/media/u/USB")),
            FakeVolumeSource::share(QStringLiteral("nas:/export"), QStringLiteral("/mnt/nas")),
        };

        const PathIdentity id = FolderLocator::identifyPath(absPath, volumes);
        QCOMPARE(static_cast<int>(id.mode), mode);
        QCOMPARE(id.volumeUuid, uuid);
        QCOMPARE(id.relPath, relPath);
        QCOMPARE(id.mountPoint, mountPoint);
        QCOMPARE(id.diskName, diskName);
        QCOMPARE(id.absPath, QDir::cleanPath(absPath));
    }

    void identifyPathRoundTrip()
    {
        // What identifyPath stores is what resolve finds again.
        const QList<MountedVolume> volumes{
            FakeVolumeSource::volume(kUuid, QStringLiteral("/"), {}, QStringLiteral("/@"), 7),
            FakeVolumeSource::volume(kUuid, QStringLiteral("/home"), {}, QStringLiteral("/@home"), 7),
        };
        const PathIdentity id = FolderLocator::identifyPath(QStringLiteral("/home/u/Filmler"), volumes);
        FolderRecord folder = uuidFolder(id.volumeUuid, id.relPath, id.absPath);
        const FolderResolution r =
            FolderLocator::resolve(folder, volumes, FakeFileSystemProbe{QStringLiteral("/home/u/Filmler")});
        QCOMPARE(r.status, FolderStatus::Online);
        QCOMPARE(r.absPath, QStringLiteral("/home/u/Filmler"));
        QVERIFY(!r.remounted);
    }

    void identifyPathWithoutVolumesIsPathMode()
    {
        const PathIdentity id = FolderLocator::identifyPath(QStringLiteral("/data/Filmler"), {});
        QCOMPARE(id.mode, FolderIdentityMode::Path);
        QCOMPARE(id.relPath, QStringLiteral("/data/Filmler"));
        QVERIFY(id.mountPoint.isEmpty());
        QCOMPARE(id.diskName, QStringLiteral("/data/Filmler"));
    }

    void identifyPathTopmostMountWins()
    {
        const QList<MountedVolume> volumes{
            FakeVolumeSource::volume(kUuid, QStringLiteral("/media/u/Arsiv")),
            FakeVolumeSource::volume(kOtherUuid, QStringLiteral("/media/u/Arsiv")),
        };
        QCOMPARE(FolderLocator::identifyPath(QStringLiteral("/media/u/Arsiv/F"), volumes).volumeUuid, kOtherUuid);
    }

    // ------------------------------------------------------------------------------------------ disk name
    void diskName()
    {
        const auto uuid = FolderIdentityMode::Uuid;
        const QString folder = QStringLiteral("/media/u/Arsiv/Filmler");
        QCOMPARE(FolderLocator::diskName(uuid, QStringLiteral("Film Arşivi"), QStringLiteral("/media/u/X"), folder),
                 QStringLiteral("Film Arşivi"));
        QCOMPARE(FolderLocator::diskName(uuid, {}, QStringLiteral("/media/u/Arsiv"), folder), QStringLiteral("Arsiv"));
        QCOMPARE(FolderLocator::diskName(uuid, {}, QStringLiteral("/media/u/Arsiv/"), folder), QStringLiteral("Arsiv"));
        QCOMPARE(FolderLocator::diskName(uuid, QStringLiteral("Etiket"), QStringLiteral("/"), folder),
                 QStringLiteral("Etiket"));
        QCOMPARE(FolderLocator::diskName(uuid, {}, {}, folder), folder);
        QCOMPARE(FolderLocator::diskName(FolderIdentityMode::Path, QStringLiteral("Etiket"), QStringLiteral("/mnt/nas"),
                                         QStringLiteral("/mnt/nas/Filmler")),
                 QStringLiteral("/mnt/nas/Filmler"));
    }

    void systemDiskNameIsTranslated()
    {
        const QString folder = QStringLiteral("/home/u/Filmler");
        m_languages->setLanguage(QStringLiteral("tr"));
        QCOMPARE(FolderLocator::diskName(FolderIdentityMode::Uuid, {}, QStringLiteral("/"), folder),
                 QStringLiteral("Sistem diski"));
        m_languages->setLanguage(QStringLiteral("en"));
        QCOMPARE(FolderLocator::diskName(FolderIdentityMode::Uuid, {}, QStringLiteral("/"), folder),
                 QStringLiteral("System disk"));
    }

    void isPathWithin()
    {
        QVERIFY(FolderLocator::isPathWithin(QStringLiteral("/media/u/A"), QStringLiteral("/media/u/A")));
        QVERIFY(FolderLocator::isPathWithin(QStringLiteral("/media/u/A/x"), QStringLiteral("/media/u/A")));
        QVERIFY(!FolderLocator::isPathWithin(QStringLiteral("/media/u/AB"), QStringLiteral("/media/u/A")));
        QVERIFY(FolderLocator::isPathWithin(QStringLiteral("/anything"), QStringLiteral("/")));
        QVERIFY(!FolderLocator::isPathWithin(QStringLiteral("relative"), QStringLiteral("/")));
        QVERIFY(!FolderLocator::isPathWithin(QStringLiteral("/a"), QString()));
    }

private:
    std::unique_ptr<TempDataDir> m_dir;
    std::unique_ptr<LanguageManager> m_languages;
};

QTEST_GUILESS_MAIN(TestFolderLocator)
#include "tst_folder_locator.moc"
