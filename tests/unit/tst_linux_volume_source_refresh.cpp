// SPDX-License-Identifier: GPL-3.0-or-later
// T-007: LinuxVolumeSource change detection on a mount table file (ADR-006): system file systems are dropped,
// changed() only when the volume list really changes, debounce, periodic re-read. Device lookups are faked.
#include "LogCapture.h"
#include "TempDataDir.h"
#include "platform/LinuxVolumeSource.h"

#include <QFile>
#include <QSignalSpy>
#include <QtTest>

#include <memory>

using namespace std::chrono_literals;

namespace {

const QByteArray kBase = "24 1 259:2 / / rw,relatime shared:1 - ext4 /dev/nvme0n1p2 rw\n"
                         "25 24 0:22 / /proc rw,nosuid - proc proc rw\n";
const QByteArray kDisk = "412 24 8:17 / /media/u/Arsiv rw,nosuid,nodev,relatime - ext4 /dev/sdb1 rw\n";
const QByteArray kTmpfs = "500 24 0:70 / /tmp/x rw - tmpfs tmpfs rw\n";
const QByteArray kNfs = "610 24 0:60 / /mnt/nas rw,relatime - nfs4 nas.local:/export rw\n";

// Fake lookup: UUID "uuid-<source>" for /dev sources, none otherwise.
MountedVolume fakeIdentify(const MountInfoEntry &entry)
{
    MountedVolume volume;
    volume.mountPoint = entry.mountPoint;
    volume.fsRoot = entry.root;
    volume.device = entry.source;
    volume.fsType = entry.fsType;
    volume.devNum = (quint64{entry.major} << 20) | entry.minor;
    if (entry.source.startsWith(QLatin1String("/dev/"))) {
        volume.uuid = QStringLiteral("uuid-") + entry.source.mid(5);
    }
    return volume;
}

} // namespace

class TestLinuxVolumeSourceRefresh : public QObject
{
    Q_OBJECT

private slots:
    void init()
    {
        m_dir = std::make_unique<TempDataDir>();
        m_table = m_dir->dataFilePath(QStringLiteral("mountinfo"));
        write(kBase);
    }

    void cleanup() { m_dir.reset(); }

    void initialListWithoutSystemFileSystems()
    {
        write(kBase + kDisk + kTmpfs + kNfs);
        const LinuxVolumeSource source(options());
        const QList<MountedVolume> volumes = source.volumes();
        QCOMPARE(volumes.size(), 3);
        QCOMPARE(volumes[0].mountPoint, QStringLiteral("/"));
        QCOMPARE(volumes[0].uuid, QStringLiteral("uuid-nvme0n1p2"));
        QCOMPARE(volumes[1].mountPoint, QStringLiteral("/media/u/Arsiv"));
        QCOMPARE(volumes[1].uuid, QStringLiteral("uuid-sdb1"));
        QCOMPARE(volumes[2].mountPoint, QStringLiteral("/mnt/nas"));
        QVERIFY(volumes[2].uuid.isEmpty());
    }

    void sameContentTwiceEmitsNothing()
    {
        LinuxVolumeSource source(options());
        QSignalSpy spy(&source, &VolumeSource::changed);
        source.refresh();
        source.refresh();
        QCOMPARE(spy.count(), 0);

        write(kBase + kDisk);
        source.refresh();
        QCOMPARE(spy.count(), 1);
        source.refresh();
        QCOMPARE(spy.count(), 1);
        QCOMPARE(source.volumes().size(), 2);

        write(kBase);
        source.refresh();
        QCOMPARE(spy.count(), 2);
        QCOMPARE(source.volumes().size(), 1);
    }

    void systemMountChangeEmitsNothing()
    {
        LinuxVolumeSource source(options());
        QSignalSpy spy(&source, &VolumeSource::changed);
        write(kBase + kTmpfs); // the table changed, the volume list did not
        source.refresh();
        QCOMPARE(spy.count(), 0);
        QCOMPARE(source.volumes().size(), 1);
    }

    void missingTableIsQuiet()
    {
        write(kBase + kDisk);
        auto opts = options();
        opts.mountInfoPath = m_dir->dataFilePath(QStringLiteral("does-not-exist"));
        const LogCapture log;
        LinuxVolumeSource missing(opts);
        QVERIFY(missing.volumes().isEmpty());
        QVERIFY(!missing.isWatching());
        QSignalSpy spy(&missing, &VolumeSource::changed);
        missing.refresh();
        missing.refresh();
        QCOMPARE(spy.count(), 0);
        // Logged once (open), then once for the failed re-reads, not on every poll.
        QCOMPARE(log.count(QStringLiteral("cannot read")), 1);
        QVERIFY(log.contains(QStringLiteral("cannot open"), QtWarningMsg));
    }

    void debounceMergesEvents()
    {
        auto opts = options();
        opts.debounce = 50ms;
        LinuxVolumeSource source(opts);
        QSignalSpy spy(&source, &VolumeSource::changed);

        write(kBase + kDisk);
        source.scheduleRefresh();
        source.scheduleRefresh();
        QCOMPARE(spy.count(), 0); // nothing before the debounce interval
        QTRY_COMPARE_WITH_TIMEOUT(spy.count(), 1, 2000);
        QTest::qWait(150);
        QCOMPARE(spy.count(), 1);
    }

    void periodicReadNoticesChanges()
    {
        auto opts = options();
        opts.pollInterval = 50ms;
        LinuxVolumeSource source(opts);
        QSignalSpy spy(&source, &VolumeSource::changed);

        QTest::qWait(200);
        QCOMPARE(spy.count(), 0); // unchanged table: no signal however often it is read

        write(kBase + kDisk);
        QTRY_COMPARE_WITH_TIMEOUT(spy.count(), 1, 2000);
        QCOMPARE(source.volumes().size(), 2);
        QTest::qWait(200);
        QCOMPARE(spy.count(), 1);
    }

    void networkFileSystemsGetNoUuid()
    {
        // The real lookup never asks udev about network shares (no /dev source).
        write(kBase + kNfs);
        auto opts = options();
        opts.identify = nullptr;
        opts.useUdev = false;
        opts.byUuidDir = m_dir->dataFilePath(QStringLiteral("no-by-uuid"));
        opts.byLabelDir = m_dir->dataFilePath(QStringLiteral("no-by-label"));
        const LinuxVolumeSource source(opts);
        const QList<MountedVolume> volumes = source.volumes();
        QCOMPARE(volumes.size(), 2);
        QCOMPARE(volumes[1].fsType, QStringLiteral("nfs4"));
        QCOMPARE(volumes[1].device, QStringLiteral("nas.local:/export"));
        QVERIFY(volumes[1].uuid.isEmpty());
        QVERIFY(volumes[1].label.isEmpty());
    }

    void decodeUdevString_data()
    {
        QTest::addColumn<QString>("encoded");
        QTest::addColumn<QString>("decoded");
        QTest::newRow("plain") << QStringLiteral("Arsiv") << QStringLiteral("Arsiv");
        QTest::newRow("space") << QStringLiteral("Film\\x20Arsivi") << QStringLiteral("Film Arsivi");
        QTest::newRow("utf-8") << QStringLiteral("Ar\\xc5\\x9fiv") << QStringLiteral("Arşiv");
        QTest::newRow("slash") << QStringLiteral("a\\x2fb") << QStringLiteral("a/b");
        QTest::newRow("bad hex kept") << QStringLiteral("a\\xzzb") << QStringLiteral("a\\xzzb");
        QTest::newRow("truncated kept") << QStringLiteral("a\\x2") << QStringLiteral("a\\x2");
        QTest::newRow("empty") << QString() << QString();
    }
    void decodeUdevString()
    {
        QFETCH(QString, encoded);
        QFETCH(QString, decoded);
        QCOMPARE(LinuxVolumeSource::decodeUdevString(encoded), decoded);
    }

private:
    LinuxVolumeSource::Options options() const
    {
        LinuxVolumeSource::Options opts;
        opts.mountInfoPath = m_table;
        opts.pollInterval = 0ms; // tests drive refresh() themselves
        opts.debounce = 10ms;
        opts.identify = fakeIdentify;
        return opts;
    }

    void write(const QByteArray &content) const
    {
        // In place (same inode), like the kernel's table behind an open descriptor.
        QFile file(m_table);
        QVERIFY(file.open(QIODevice::ReadWrite | QIODevice::Truncate));
        QCOMPARE(file.write(content), content.size());
    }

    std::unique_ptr<TempDataDir> m_dir;
    QString m_table;
};

QTEST_GUILESS_MAIN(TestLinuxVolumeSourceRefresh)
#include "tst_linux_volume_source_refresh.moc"
