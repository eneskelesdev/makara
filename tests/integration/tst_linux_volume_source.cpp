// SPDX-License-Identifier: GPL-3.0-or-later
// T-007: LinuxVolumeSource on this machine (ADR-006): the real /proc/self/mountinfo is watched, the root file
// system's UUID from libudev (and from the /dev/disk/by-uuid fallback) equals `findmnt -no UUID /`.
// Plugging a real disk in and out is a manual check (task file, "Elle doğrulama").
#include "platform/FolderLocator.h"
#include "platform/LinuxVolumeSource.h"

#include <QDir>
#include <QElapsedTimer>
#include <QProcess>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

using namespace std::chrono_literals;

#include <optional>

namespace {

std::optional<MountedVolume> rootVolume(const QList<MountedVolume> &volumes)
{
    std::optional<MountedVolume> root;
    for (const MountedVolume &volume : volumes) {
        if (volume.mountPoint == QLatin1String("/")) {
            root = volume; // the last (topmost) one
        }
    }
    return root;
}

// UUID of "/" according to util-linux, or the by-uuid symlink of the root device; empty if neither knows it.
QString expectedRootUuid(const MountedVolume &root)
{
    const QString findmnt = QStandardPaths::findExecutable(QStringLiteral("findmnt"));
    if (!findmnt.isEmpty()) {
        QProcess process;
        process.start(findmnt, {QStringLiteral("-no"), QStringLiteral("UUID"), QStringLiteral("/")});
        if (process.waitForFinished(10000) && process.exitCode() == 0) {
            const QString uuid = QString::fromUtf8(process.readAllStandardOutput()).trimmed();
            if (!uuid.isEmpty()) {
                return uuid;
            }
        }
    }
    const QFileInfoList links =
        QDir(QStringLiteral("/dev/disk/by-uuid")).entryInfoList(QDir::AllEntries | QDir::System | QDir::NoDotAndDotDot);
    for (const QFileInfo &link : links) {
        if (link.canonicalFilePath() == QFileInfo(root.device).canonicalFilePath()) {
            return link.fileName();
        }
    }
    return {};
}

} // namespace

class TestLinuxVolumeSource : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        const LinuxVolumeSource source;
        const std::optional<MountedVolume> root = rootVolume(source.volumes());
        if (!root || !root->device.startsWith(QLatin1String("/dev/"))) {
            QSKIP("the root file system is not a block device here (container / overlay)");
        }
        m_root = *root;
        m_expectedUuid = expectedRootUuid(m_root);
        if (m_expectedUuid.isEmpty()) {
            QSKIP("neither findmnt nor /dev/disk/by-uuid knows the root file system's UUID");
        }
    }

    void watchesTheRealMountTable()
    {
        const LinuxVolumeSource source;
        QVERIFY(source.isWatching());
        for (const MountedVolume &volume : source.volumes()) {
            QVERIFY2(!MountInfoParser::isSystemFsType(volume.fsType), qPrintable(volume.mountPoint));
        }
    }

    // T-050: tmpfs is not in volumes(), but the folder on it is recognised.
    void temporaryLocationFromTheMountTable()
    {
        QTemporaryFile table;
        QVERIFY(table.open());
        table.write("1 0 8:2 / / rw - ext4 /dev/none rw\n2 1 0:40 / /tmp rw - tmpfs tmpfs rw\n");
        table.close();
        LinuxVolumeSource::Options options;
        options.mountInfoPath = table.fileName();
        options.pollInterval = std::chrono::milliseconds(0);
        options.useUdev = false;
        const LinuxVolumeSource source(options);
        QCOMPARE(source.volumes().size(), 1);
        QVERIFY(source.isTemporaryLocation(QStringLiteral("/tmp/Filmler")));
        QVERIFY(!source.isTemporaryLocation(QStringLiteral("/home/u/Filmler")));
    }

    void rootUuidFromUdev()
    {
        const LinuxVolumeSource source;
        const std::optional<MountedVolume> root = rootVolume(source.volumes());
        QVERIFY(root);
        QCOMPARE(root->uuid, m_expectedUuid);
        QVERIFY(root->devNum != 0);
    }

    void rootUuidFromByUuidFallback()
    {
        LinuxVolumeSource::Options options;
        options.useUdev = false;
        const LinuxVolumeSource source(options);
        const std::optional<MountedVolume> root = rootVolume(source.volumes());
        QVERIFY(root);
        QCOMPARE(root->uuid, m_expectedUuid);
    }

    void unchangedTableEmitsNothing()
    {
        LinuxVolumeSource source;
        QSignalSpy spy(&source, &VolumeSource::changed);
        source.refresh();
        source.refresh();
        QCOMPARE(spy.count(), 0);
    }

    // The source tree is on a real disk (unlike the per-test temporary profile, which may be on tmpfs).
    void sourceFolderIdentityResolvesBack()
    {
        const LinuxVolumeSource source;
        const QString home = QStringLiteral(MAKARA_SOURCE_DIR);
        const PathIdentity id = FolderLocator::identifyPath(home, source.volumes());
        FolderRecord folder;
        folder.identityMode = id.mode;
        folder.volumeUuid = id.volumeUuid;
        folder.relPath = id.relPath;
        folder.lastAbsPath = id.absPath;
        const FolderResolution resolution =
            FolderLocator::resolve(folder, source.volumes(), RealFileSystemProbe::instance());
        QCOMPARE(resolution.status, FolderStatus::Online);
        QCOMPARE(resolution.absPath, QDir::cleanPath(home));
    }

    // POLLPRI end to end, without root and without touching the machine: the test runs itself again inside a private
    // user + mount namespace (`unshare -rm`) and bind-mounts the source tree there (visible to that process only).
    // The periodic re-read is off, so only the mount table notification can produce the signal.
    void mountTableEventWithinFiveSeconds()
    {
        if (qEnvironmentVariableIsSet(kChildVariable)) {
            runInNamespace();
            return;
        }
        const QString unshare = QStandardPaths::findExecutable(QStringLiteral("unshare"));
        if (unshare.isEmpty()) {
            QSKIP("unshare (util-linux) is not installed");
        }
        QProcess child;
        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        env.insert(QString::fromLatin1(kChildVariable), QStringLiteral("1"));
        child.setProcessEnvironment(env);
        child.setProcessChannelMode(QProcess::MergedChannels);
        child.start(unshare, {QStringLiteral("-rm"), QCoreApplication::applicationFilePath(),
                              QStringLiteral("mountTableEventWithinFiveSeconds")});
        QVERIFY(child.waitForFinished(60000));
        const QString output = QString::fromUtf8(child.readAll());
        if (!output.contains(QLatin1String(kChildMarker))) {
            QSKIP(qPrintable(QStringLiteral("unprivileged mount namespaces are not available: ") + output.trimmed()));
        }
        QVERIFY2(child.exitStatus() == QProcess::NormalExit && child.exitCode() == 0, qPrintable(output));
    }

private:
    static constexpr const char *kChildVariable = "MAKARA_TEST_VOLUME_NAMESPACE_CHILD";
    static constexpr const char *kChildMarker = "volume-namespace-child-started";

    static void runInNamespace()
    {
        qInfo("%s", kChildMarker);
        const QString mountTool = QStandardPaths::findExecutable(QStringLiteral("mount"));
        const QString umountTool = QStandardPaths::findExecutable(QStringLiteral("umount"));
        QVERIFY(!mountTool.isEmpty() && !umountTool.isEmpty());
        // On the same (real) disk as the source tree: a tmpfs mount point would be filtered out as a system mount.
        QTemporaryDir target(QStringLiteral(MAKARA_BINARY_DIR "/volume-ns-XXXXXX"));
        QVERIFY(target.isValid());

        LinuxVolumeSource::Options options;
        options.pollInterval = 0ms;
        options.debounce = 300ms;
        LinuxVolumeSource source(options);
        QVERIFY(source.isWatching());
        QSignalSpy spy(&source, &VolumeSource::changed);
        const auto mountedAtTarget = [&] {
            for (const MountedVolume &volume : source.volumes()) {
                if (volume.mountPoint == target.path()) {
                    return true;
                }
            }
            return false;
        };

        QElapsedTimer timer;
        timer.start();
        QCOMPARE(
            QProcess::execute(mountTool, {QStringLiteral("--bind"), QStringLiteral(MAKARA_SOURCE_DIR), target.path()}),
            0);
        QTRY_VERIFY_WITH_TIMEOUT(spy.count() >= 1, 5000);
        QVERIFY(timer.elapsed() <= 5000);
        QVERIFY(mountedAtTarget());

        spy.clear();
        timer.restart();
        QCOMPARE(QProcess::execute(umountTool, {target.path()}), 0);
        QTRY_VERIFY_WITH_TIMEOUT(spy.count() >= 1, 5000);
        QVERIFY(timer.elapsed() <= 5000);
        QVERIFY(!mountedAtTarget());
    }

    MountedVolume m_root;
    QString m_expectedUuid;
};

QTEST_GUILESS_MAIN(TestLinuxVolumeSource)
#include "tst_linux_volume_source.moc"
