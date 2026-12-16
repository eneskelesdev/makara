// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "MountInfoParser.h"
#include "VolumeSource.h"

#include <QByteArray>
#include <QList>
#include <QString>
#include <QTimer>

#include <chrono>
#include <functional>

class QSocketNotifier;
struct udev;

// Mounted file systems of this machine (ADR-006): /proc/self/mountinfo, with the UUID and label of every /dev/...
// source from libudev (fallback: /dev/disk/by-uuid and /dev/disk/by-label symlinks). Network file systems get no
// UUID. Changes are noticed through POLLPRI on the open mountinfo file (QSocketNotifier, Exception) followed by a
// debounce, with a periodic re-read as a safety net; changed() is emitted only if the list really changed.
// Never mounts or writes anything.
class LinuxVolumeSource final : public VolumeSource
{
    Q_OBJECT

public:
    struct Options
    {
        QString mountInfoPath = QStringLiteral("/proc/self/mountinfo");
        std::chrono::milliseconds debounce{300};
        std::chrono::milliseconds pollInterval{3000};
        bool useUdev = true; // false: the /dev/disk symlink fallback only
        QString byUuidDir = QStringLiteral("/dev/disk/by-uuid");
        QString byLabelDir = QStringLiteral("/dev/disk/by-label");
        // Turns one mount table entry into a volume (UUID, label, devNum). Empty: the real lookup (identifyDevice).
        std::function<MountedVolume(const MountInfoEntry &)> identify;
    };

    explicit LinuxVolumeSource(QObject *parent = nullptr);
    explicit LinuxVolumeSource(Options options, QObject *parent = nullptr);
    ~LinuxVolumeSource() override;
    LinuxVolumeSource(const LinuxVolumeSource &) = delete;
    LinuxVolumeSource &operator=(const LinuxVolumeSource &) = delete;
    LinuxVolumeSource(LinuxVolumeSource &&) = delete;
    LinuxVolumeSource &operator=(LinuxVolumeSource &&) = delete;

    [[nodiscard]] QList<MountedVolume> volumes() const override;
    // From the last mount table read.
    [[nodiscard]] bool isTemporaryLocation(const QString &absPath) const override;

    // Re-reads the mount table now; emits changed() only if the volume list differs from the last one.
    void refresh();
    // Re-reads after the debounce interval; calls within the interval are merged into one read.
    void scheduleRefresh();
    // True if the mount table file is open and watched for POLLPRI.
    [[nodiscard]] bool isWatching() const;

    // The real lookup of one mount: devNum from stat() of a /dev source (btrfs reports an anonymous major:minor),
    // UUID/label from libudev, then from the /dev/disk symlinks. Network file systems: no UUID, no label.
    [[nodiscard]] MountedVolume identifyDevice(const MountInfoEntry &entry) const;

    // Decodes udev's `\xHH` escapes (ID_FS_LABEL_ENC, /dev/disk/by-label names); the bytes are read as UTF-8.
    [[nodiscard]] static QString decodeUdevString(const QString &encoded);

private:
    void onMountTableEvent();
    [[nodiscard]] bool readMountTable(QByteArray &out) const;
    [[nodiscard]] QList<MountedVolume> buildVolumes(const QByteArray &table) const;
    [[nodiscard]] QString findSymlinkName(const QString &dir, quint64 devNum) const;

    Options m_options;
    int m_fd = -1;
    QSocketNotifier *m_notifier = nullptr;
    QTimer m_debounce;
    QTimer m_poll;
    udev *m_udev = nullptr;
    QByteArray m_lastTable;
    bool m_readFailureLogged = false;
    QList<MountedVolume> m_volumes;
};
