// SPDX-License-Identifier: GPL-3.0-or-later
// T-007: FakeVolumeSource (tests/support): programmatic volume list, changed() only on real changes.
#include "FakeVolumeSource.h"

#include <QSignalSpy>
#include <QtTest>

class TestFakeVolumeSource : public QObject
{
    Q_OBJECT

private slots:
    void startsEmpty()
    {
        const FakeVolumeSource source;
        QVERIFY(source.volumes().isEmpty());
    }

    void mountAndUnmountEmitChanged()
    {
        FakeVolumeSource source;
        QSignalSpy spy(&source, &VolumeSource::changed);

        const MountedVolume disk = FakeVolumeSource::volume(QStringLiteral("1111-AAAA"),
                                                            QStringLiteral("/media/u/Arsiv"), QStringLiteral("A"));
        source.mount(disk);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(source.volumes(), QList<MountedVolume>{disk});

        QVERIFY(!source.unmount(QStringLiteral("/media/u/Yok")));
        QCOMPARE(spy.count(), 1);

        QVERIFY(source.unmount(QStringLiteral("/media/u/Arsiv")));
        QCOMPARE(spy.count(), 2);
        QVERIFY(source.volumes().isEmpty());
    }

    void unmountRemovesTopmostMount()
    {
        FakeVolumeSource source;
        const MountedVolume lower = FakeVolumeSource::volume(QStringLiteral("a"), QStringLiteral("/m"));
        const MountedVolume upper = FakeVolumeSource::volume(QStringLiteral("b"), QStringLiteral("/m"));
        source.mount(lower);
        source.mount(upper);
        QVERIFY(source.unmount(QStringLiteral("/m")));
        QCOMPARE(source.volumes(), QList<MountedVolume>{lower});
    }

    void setVolumesEmitsOnlyOnDifference()
    {
        FakeVolumeSource source;
        QSignalSpy spy(&source, &VolumeSource::changed);
        const QList<MountedVolume> list{
            FakeVolumeSource::volume(QStringLiteral("a"), QStringLiteral("/a")),
            FakeVolumeSource::share(QStringLiteral("nas:/x"), QStringLiteral("/mnt/nas")),
        };
        source.setVolumes(list);
        QCOMPARE(spy.count(), 1);
        source.setVolumes(list);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(source.volumes(), list);

        source.clear();
        QCOMPARE(spy.count(), 2);
        source.clear();
        QCOMPARE(spy.count(), 2);
    }

    void helpers()
    {
        const MountedVolume a = FakeVolumeSource::volume(QStringLiteral("u1"), QStringLiteral("/a"));
        const MountedVolume a2 = FakeVolumeSource::volume(QStringLiteral("u1"), QStringLiteral("/b"));
        const MountedVolume b = FakeVolumeSource::volume(QStringLiteral("u2"), QStringLiteral("/a"));
        QVERIFY(a.devNum != 0);
        QCOMPARE(a.devNum, a2.devNum); // same UUID -> same device by default
        QVERIFY(a.devNum != b.devNum);
        QCOMPARE(a.fsRoot, QStringLiteral("/"));
        QCOMPARE(FakeVolumeSource::volume(QStringLiteral("u1"), QStringLiteral("/a"), {}, {}, 42).devNum, 42U);

        const MountedVolume share = FakeVolumeSource::share(QStringLiteral("nas:/x"), QStringLiteral("/mnt/nas"));
        QVERIFY(share.uuid.isEmpty());
        QCOMPARE(share.fsType, QStringLiteral("nfs4"));
        QCOMPARE(share.device, QStringLiteral("nas:/x"));
    }
};

QTEST_GUILESS_MAIN(TestFakeVolumeSource)
#include "tst_fake_volume_source.moc"
