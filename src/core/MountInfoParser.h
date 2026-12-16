// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QString>
#include <QStringView>

// One line of /proc/self/mountinfo (proc(5)):
//   36 35 98:0 /mnt1 /mnt/parent rw,noatime master:1 - ext3 /dev/root rw,errors=continue
//   (1)(2)(3)   (4)   (5)         (6)      (7)        (8) (9)   (10)      (11)
// Octal escapes of the kernel (`\040` space, `\011` tab, `\012` newline, `\134` backslash) are decoded in root,
// mountPoint and source.
struct MountInfoEntry
{
    int mountId = 0;
    int parentId = 0;
    quint32 major = 0;
    quint32 minor = 0;
    QString root;       // path inside the file system that is mounted here (btrfs subvolume "/@home", bind mounts)
    QString mountPoint; // where it is mounted
    QString fsType;     // "ext4", "btrfs", "fuse.sshfs", ...
    QString source;     // "/dev/sdb1", "server:/export", "//nas/share", "none", ...

    friend bool operator==(const MountInfoEntry &, const MountInfoEntry &) = default;
};

// Pure parsing of the kernel mount table (ADR-006); no file system access.
class MountInfoParser
{
public:
    // Parses the whole file. Malformed lines are skipped; the order of the file (mount order) is kept.
    [[nodiscard]] static QList<MountInfoEntry> parse(const QString &text);

    // Decodes the kernel's `\NNN` octal escapes; the decoded bytes are read as UTF-8.
    [[nodiscard]] static QString unescape(QStringView field);

    // Pseudo and system file systems that never hold a user's library (proc, sysfs, tmpfs, squashfs, overlay, ...).
    [[nodiscard]] static bool isSystemFsType(const QString &fsType);
    // Network file systems: they have no file system UUID, folders on them are recognised by path.
    [[nodiscard]] static bool isNetworkFsType(const QString &fsType);

    // File systems whose content does not outlive a restart or a connection (T-050): memory (tmpfs, ramfs) and GNOME's
    // gvfs mount of network shares.
    [[nodiscard]] static bool isTemporaryFsType(const QString &fsType);
    // True if the file system holding `path` (longest mount point; on the same mount point the later mount) is a
    // temporary one. `path` is a canonical absolute path; `entries` is the whole table, not only userMounts().
    [[nodiscard]] static bool isTemporaryLocation(const QString &path, const QList<MountInfoEntry> &entries);

    // The entries that can hold a library folder (system file systems removed), order kept.
    [[nodiscard]] static QList<MountInfoEntry> userMounts(const QList<MountInfoEntry> &entries);
};
