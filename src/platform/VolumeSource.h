// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QObject>
#include <QString>

// A mounted file system that can hold a library folder (ADR-006). System/pseudo file systems are never listed.
struct MountedVolume
{
    QString uuid;       // file system UUID (ID_FS_UUID); empty = none (network share, or the system gave none)
    QString label;      // file system label (ID_FS_LABEL); may be empty
    QString mountPoint; // "/media/u/Arsiv"
    QString fsRoot;     // path inside the file system mounted at mountPoint (mountinfo root; btrfs "/@home")
    QString device;     // mount source ("/dev/sdb1", "nas:/export")
    QString fsType;     // "ext4", "btrfs", "nfs4", ...
    quint64 devNum = 0; // device number of the file system (st_rdev of a /dev source, else mountinfo major:minor);
                        // two mounts with the same devNum are the same file system (btrfs subvolumes, bind mounts)

    friend bool operator==(const MountedVolume &, const MountedVolume &) = default;
};

// The list of mounted file systems and its change notification. LinuxVolumeSource is the real one,
// tests use FakeVolumeSource (tests/support).
class VolumeSource : public QObject
{
    Q_OBJECT

public:
    using QObject::QObject;

    // In mount order (a later mount on the same mount point hides an earlier one).
    [[nodiscard]] virtual QList<MountedVolume> volumes() const = 0;

    // True if `absPath` (canonical) is on a file system that does not last (tmpfs, gvfs share; T-050). volumes() does
    // not list those: the folder would be taken for one of the disk below.
    [[nodiscard]] virtual bool isTemporaryLocation(const QString &absPath) const = 0;

signals:
    // The list returned by volumes() changed (a disk was mounted, unmounted, or remounted elsewhere).
    void changed();
};
