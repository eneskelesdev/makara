// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>
#include <QStringList>

#include <optional>

#include <sys/types.h>

// Which of the library's files are really gone from a folder (US-030). Worker thread, read only, no QObject.
namespace MissingFiles {

// The directory a scan walks, by device and inode: the same one before and after the check means its disk was there
// all the time (a disk that was pulled leaves nothing, or the empty mount point of another file system).
struct RootId
{
    dev_t dev = 0;
    ino_t ino = 0;
    friend bool operator==(const RootId &, const RootId &) = default;
};
[[nodiscard]] std::optional<RootId> rootId(const QString &root); // nullopt: no such directory

// The paths of `candidates` (relative to `root`; known, but not in the scan's listing `found`) that are gone. Being
// absent from the listing is not enough, it also leaves out what it could not read. Gone means: the system says there
// is no such entry, or only the letters' case changed ("film.mkv" -> "Film.mkv" on exFAT / NTFS, where the old name
// still opens the file). Not gone: no permission, a read error, or a symbolic link on the way whose target is not there
// (a film on another disk). Empty if `root` is not the directory `before` any more.
[[nodiscard]] QStringList gone(const QString &root, const std::optional<RootId> &before, const QStringList &candidates,
                               const QStringList &found);

} // namespace MissingFiles
