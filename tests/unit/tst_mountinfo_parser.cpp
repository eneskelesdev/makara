// SPDX-License-Identifier: GPL-3.0-or-later
// T-007: MountInfoParser (ADR-006): /proc/self/mountinfo fields, octal escapes, system file system filter.
#include "MountInfoParser.h"

#include <QFile>
#include <QtTest>

namespace {

QString fixture(const QString &name)
{
    QFile file(QStringLiteral(MAKARA_MOUNTINFO_FIXTURES_DIR "/") + name);
    if (!file.open(QIODevice::ReadOnly)) {
        qFatal("cannot open fixture %s", qPrintable(file.fileName()));
    }
    return QString::fromUtf8(file.readAll());
}

const MountInfoEntry *byMountPoint(const QList<MountInfoEntry> &entries, const QString &mountPoint)
{
    for (const MountInfoEntry &entry : entries) {
        if (entry.mountPoint == mountPoint) {
            return &entry;
        }
    }
    return nullptr;
}

QStringList mountPoints(const QList<MountInfoEntry> &entries)
{
    QStringList points;
    for (const MountInfoEntry &entry : entries) {
        points.append(entry.mountPoint);
    }
    return points;
}

} // namespace

class TestMountInfoParser : public QObject
{
    Q_OBJECT

private slots:
    void ext4ExternalDisk()
    {
        const QList<MountInfoEntry> entries = MountInfoParser::parse(fixture(QStringLiteral("ext4_external.txt")));
        QCOMPARE(entries.size(), 11);

        const MountInfoEntry *disk = byMountPoint(entries, QStringLiteral("/media/u/Arsiv"));
        QVERIFY(disk != nullptr);
        QCOMPARE(disk->mountId, 412);
        QCOMPARE(disk->parentId, 24);
        QCOMPARE(disk->major, 8U);
        QCOMPARE(disk->minor, 17U);
        QCOMPARE(disk->root, QStringLiteral("/"));
        QCOMPARE(disk->fsType, QStringLiteral("ext4"));
        QCOMPARE(disk->source, QStringLiteral("/dev/sdb1"));

        const MountInfoEntry *root = byMountPoint(entries, QStringLiteral("/"));
        QVERIFY(root != nullptr);
        QCOMPARE(root->major, 259U);
        QCOMPARE(root->minor, 2U);
        QCOMPARE(root->source, QStringLiteral("/dev/nvme0n1p2"));

        QCOMPARE(mountPoints(MountInfoParser::userMounts(entries)),
                 (QStringList{QStringLiteral("/"), QStringLiteral("/boot/efi"), QStringLiteral("/media/u/Arsiv")}));
    }

    void escapedSpacesInLabelAndRoot()
    {
        const QList<MountInfoEntry> entries = MountInfoParser::parse(fixture(QStringLiteral("label_with_space.txt")));
        QCOMPARE(entries.size(), 3);

        QCOMPARE(entries[1].mountPoint, QStringLiteral("/media/u/Film Arşivi"));
        QCOMPARE(entries[1].fsType, QStringLiteral("exfat"));
        QCOMPARE(entries[1].source, QStringLiteral("/dev/sdc1"));

        QCOMPARE(entries[2].root, QStringLiteral("/Yedek Klasör"));
        QCOMPARE(entries[2].mountPoint, QStringLiteral("/mnt/back\\slash\ttab"));
        QCOMPARE(entries[2].fsType, QStringLiteral("ntfs3"));
    }

    void btrfsSubvolumes()
    {
        const QList<MountInfoEntry> entries = MountInfoParser::parse(fixture(QStringLiteral("btrfs_subvolumes.txt")));
        QCOMPARE(entries.size(), 4);

        const MountInfoEntry *root = byMountPoint(entries, QStringLiteral("/"));
        const MountInfoEntry *home = byMountPoint(entries, QStringLiteral("/home"));
        const MountInfoEntry *bind = byMountPoint(entries, QStringLiteral("/srv/videolar"));
        QVERIFY(root && home && bind);
        QCOMPARE(root->root, QStringLiteral("/@"));
        QCOMPARE(home->root, QStringLiteral("/@home"));
        QCOMPARE(bind->root, QStringLiteral("/@home/u/Videolar"));
        // btrfs reports an anonymous device number (0:NN); the source device identifies the file system.
        QCOMPARE(home->major, 0U);
        QCOMPARE(home->minor, 24U);
        QCOMPARE(home->source, QStringLiteral("/dev/nvme0n1p3"));
        QCOMPARE(home->fsType, QStringLiteral("btrfs"));
    }

    void networkShares()
    {
        const QList<MountInfoEntry> entries = MountInfoParser::parse(fixture(QStringLiteral("network_shares.txt")));
        QCOMPARE(entries.size(), 5);

        const MountInfoEntry *nfs = byMountPoint(entries, QStringLiteral("/mnt/nas"));
        const MountInfoEntry *cifs = byMountPoint(entries, QStringLiteral("/mnt/smb"));
        const MountInfoEntry *sshfs = byMountPoint(entries, QStringLiteral("/home/u/uzak"));
        QVERIFY(nfs && cifs && sshfs);
        QCOMPARE(nfs->fsType, QStringLiteral("nfs4"));
        QCOMPARE(nfs->source, QStringLiteral("nas.local:/export/video"));
        QCOMPARE(cifs->fsType, QStringLiteral("cifs"));
        QCOMPARE(cifs->source, QStringLiteral("//nas/Filmler"));
        QCOMPARE(sshfs->fsType, QStringLiteral("fuse.sshfs"));
        QCOMPARE(sshfs->source, QStringLiteral("u@sunucu:/data"));

        // Network shares are user mounts (recognised by path), not system file systems.
        QCOMPARE(MountInfoParser::userMounts(entries).size(), 5);
        for (const QString &type : {QStringLiteral("nfs"), QStringLiteral("nfs4"), QStringLiteral("cifs"),
                                    QStringLiteral("smb3"), QStringLiteral("fuse.sshfs")}) {
            QVERIFY2(MountInfoParser::isNetworkFsType(type), qPrintable(type));
        }
        QVERIFY(!MountInfoParser::isNetworkFsType(QStringLiteral("ext4")));
        QVERIFY(!MountInfoParser::isNetworkFsType(QStringLiteral("btrfs")));
    }

    void snapAndSystemFileSystemsAreFiltered()
    {
        const QList<MountInfoEntry> entries = MountInfoParser::parse(fixture(QStringLiteral("snap_squashfs.txt")));
        QCOMPARE(entries.size(), 26);
        QCOMPARE(entries[1].source, QStringLiteral("/dev/loop0"));
        QCOMPARE(entries[1].fsType, QStringLiteral("squashfs"));
        // nsfs root "mnt:[4026532500]" is kept verbatim.
        QCOMPARE(byMountPoint(entries, QStringLiteral("/run/snapd/ns/firefox.mnt"))->root,
                 QStringLiteral("mnt:[4026532500]"));

        QCOMPARE(mountPoints(MountInfoParser::userMounts(entries)),
                 (QStringList{QStringLiteral("/"), QStringLiteral("/media/u/USB")}));
    }

    void systemFsTypes_data()
    {
        QTest::addColumn<QString>("fsType");
        QTest::addColumn<bool>("system");
        for (const char *type :
             {"proc",     "sysfs",       "tmpfs",     "devtmpfs",   "devpts",  "overlay",     "squashfs",
              "cgroup",   "cgroup2",     "autofs",    "securityfs", "pstore",  "bpf",         "tracefs",
              "debugfs",  "mqueue",      "hugetlbfs", "configfs",   "fusectl", "fuse.portal", "fuse.gvfsd-fuse",
              "efivarfs", "binfmt_misc", "ramfs",     "nsfs"}) {
            QTest::newRow(type) << QString::fromLatin1(type) << true;
        }
        for (const char *type :
             {"ext4", "btrfs", "xfs", "vfat", "exfat", "ntfs3", "fuseblk", "nfs4", "cifs", "fuse.sshfs"}) {
            QTest::newRow(type) << QString::fromLatin1(type) << false;
        }
    }
    void systemFsTypes()
    {
        QFETCH(QString, fsType);
        QFETCH(bool, system);
        QCOMPARE(MountInfoParser::isSystemFsType(fsType), system);
    }

    void unescape_data()
    {
        QTest::addColumn<QString>("field");
        QTest::addColumn<QString>("expected");
        QTest::newRow("plain") << QStringLiteral("/media/u/Arsiv") << QStringLiteral("/media/u/Arsiv");
        QTest::newRow("space") << QStringLiteral("/media/u/My\\040Disk") << QStringLiteral("/media/u/My Disk");
        QTest::newRow("tab, newline, backslash")
            << QStringLiteral("a\\011b\\012c\\134d") << QStringLiteral("a\tb\nc\\d");
        QTest::newRow("utf-8 bytes") << QStringLiteral("Ar\\305\\237iv") << QStringLiteral("Arşiv");
        QTest::newRow("raw utf-8 kept") << QStringLiteral("Arşiv\\040Ö") << QStringLiteral("Arşiv Ö");
        QTest::newRow("not an escape") << QStringLiteral("a\\09b\\x") << QStringLiteral("a\\09b\\x");
        QTest::newRow("trailing") << QStringLiteral("end\\04") << QStringLiteral("end\\04");
    }
    void unescape()
    {
        QFETCH(QString, field);
        QFETCH(QString, expected);
        QCOMPARE(MountInfoParser::unescape(field), expected);
    }

    void malformedLinesAreSkipped()
    {
        const QString text = QStringLiteral("garbage\n"
                                            "1 2 3:4 / /a rw\n"                     // no separator
                                            "x 2 3:4 / /b rw - ext4 /dev/sda1 rw\n" // bad id
                                            "5 6 7 / /c rw - ext4 /dev/sda1 rw\n"   // bad major:minor
                                            "7 8 9:1 / /d rw -\n"                   // missing tail
                                            "\n"
                                            "9 1 8:1 / /ok rw master:3 shared:9 - ext4 /dev/sda1 rw\n");
        const QList<MountInfoEntry> entries = MountInfoParser::parse(text);
        QCOMPARE(entries.size(), 1);
        QCOMPARE(entries[0].mountPoint, QStringLiteral("/ok"));
        QCOMPARE(entries[0].source, QStringLiteral("/dev/sda1"));
        QVERIFY(MountInfoParser::parse(QString()).isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestMountInfoParser)
#include "tst_mountinfo_parser.moc"
