// SPDX-License-Identifier: GPL-3.0-or-later
// QA (T-007): every block-device mount LinuxVolumeSource lists on this machine carries the same UUID and label as
// util-linux (`lsblk -J -o PATH,UUID,LABEL`), via libudev and via the /dev/disk fallback; every mount point (e.g. an
// attached external disk) resolves back to itself. Read-only: nothing is mounted, unmounted or written.
#include "platform/FolderLocator.h"
#include "platform/LinuxVolumeSource.h"

#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QStandardPaths>
#include <QtTest>

namespace {

struct LsblkInfo
{
    QString uuid;
    QString label;
};

// canonical device path -> lsblk's UUID/label.
QHash<QString, LsblkInfo> lsblkDevices()
{
    QHash<QString, LsblkInfo> devices;
    const QString lsblk = QStandardPaths::findExecutable(QStringLiteral("lsblk"));
    if (lsblk.isEmpty()) {
        return devices;
    }
    QProcess process;
    process.start(lsblk, {QStringLiteral("-J"), QStringLiteral("-o"), QStringLiteral("PATH,UUID,LABEL")});
    if (!process.waitForFinished(10000) || process.exitCode() != 0) {
        return devices;
    }
    const QJsonArray list = QJsonDocument::fromJson(process.readAllStandardOutput())
                                .object()
                                .value(QStringLiteral("blockdevices"))
                                .toArray();
    std::function<void(const QJsonArray &)> walk = [&](const QJsonArray &nodes) {
        for (const QJsonValue &value : nodes) {
            const QJsonObject node = value.toObject();
            const QString path = QFileInfo(node.value(QStringLiteral("path")).toString()).canonicalFilePath();
            if (!path.isEmpty()) {
                devices.insert(path, {node.value(QStringLiteral("uuid")).toString(),
                                      node.value(QStringLiteral("label")).toString()});
            }
            walk(node.value(QStringLiteral("children")).toArray());
        }
    };
    walk(list);
    return devices;
}

QList<MountedVolume> blockVolumes(const QList<MountedVolume> &volumes)
{
    QList<MountedVolume> result;
    for (const MountedVolume &volume : volumes) {
        if (volume.device.startsWith(QLatin1String("/dev/")) && QFileInfo(volume.device).exists()) {
            result.append(volume);
        }
    }
    return result;
}

} // namespace

class TestLinuxVolumeSourceQa : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        m_lsblk = lsblkDevices();
        if (m_lsblk.isEmpty()) {
            QSKIP("lsblk is not available or lists no block devices here");
        }
    }

    void matchesLsblk_data()
    {
        QTest::addColumn<bool>("useUdev");
        QTest::newRow("libudev") << true;
        QTest::newRow("/dev/disk fallback") << false;
    }
    void matchesLsblk()
    {
        QFETCH(bool, useUdev);
        LinuxVolumeSource::Options options;
        options.useUdev = useUdev;
        options.pollInterval = std::chrono::milliseconds(0);
        const LinuxVolumeSource source(options);
        const QList<MountedVolume> volumes = blockVolumes(source.volumes());
        if (volumes.isEmpty()) {
            QSKIP("no block-device mounts here (container)");
        }
        int checked = 0;
        for (const MountedVolume &volume : volumes) {
            const QString device = QFileInfo(volume.device).canonicalFilePath();
            if (!m_lsblk.contains(device)) {
                continue; // e.g. loop devices hidden by lsblk options
            }
            const LsblkInfo &expected = m_lsblk[device];
            const QByteArray where = (volume.mountPoint + QStringLiteral(" ") + volume.device).toUtf8();
            QVERIFY2(volume.uuid == expected.uuid,
                     (where + " uuid " + volume.uuid.toUtf8() + " != lsblk " + expected.uuid.toUtf8()).constData());
            QVERIFY2(volume.label == expected.label,
                     (where + " label " + volume.label.toUtf8() + " != lsblk " + expected.label.toUtf8()).constData());
            qInfo().noquote() << "checked" << volume.mountPoint << volume.fsType << volume.device
                              << "uuid=" + volume.uuid << "label=" + volume.label;
            ++checked;
        }
        QVERIFY(checked > 0);
    }

    // Every block-device mount point with a UUID is a folder that resolves back to itself (Online, same path).
    void everyMountPointResolvesBack()
    {
        const LinuxVolumeSource source;
        for (const MountedVolume &volume : blockVolumes(source.volumes())) {
            if (volume.uuid.isEmpty() || !QFileInfo(volume.mountPoint).isReadable()) {
                continue;
            }
            const PathIdentity id = FolderLocator::identifyPath(volume.mountPoint, source.volumes());
            if (id.mountPoint != volume.mountPoint) {
                continue; // hidden by a later mount on the same point
            }
            QCOMPARE(id.mode, FolderIdentityMode::Uuid);
            QCOMPARE(id.volumeUuid, volume.uuid);
            FolderRecord folder;
            folder.identityMode = id.mode;
            folder.volumeUuid = id.volumeUuid;
            folder.relPath = id.relPath;
            folder.lastAbsPath = id.absPath;
            const FolderResolution r =
                FolderLocator::resolve(folder, source.volumes(), RealFileSystemProbe::instance());
            QVERIFY2(r.status == FolderStatus::Online, qPrintable(volume.mountPoint));
            QCOMPARE(r.absPath, QDir::cleanPath(volume.mountPoint));
            QVERIFY(!r.remounted);
        }
    }

private:
    QHash<QString, LsblkInfo> m_lsblk;
};

QTEST_GUILESS_MAIN(TestLinuxVolumeSourceQa)
#include "tst_linux_volume_source_qa.moc"
