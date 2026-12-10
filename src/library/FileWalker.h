// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QString>
#include <QtTypes>

#include <functional>

// One video file below a library folder, as found on disk (value type; built on a scan worker thread).
struct FoundFile
{
    QString relPath; // relative to the walked root, '/' separators ("Dark/Season 2/Dark - S02E05.mkv")
    qint64 sizeBytes = 0;
    qint64 mtime = 0; // Unix epoch seconds

    friend bool operator==(const FoundFile &, const FoundFile &) = default;
};

// Lists the library's video files below `root` (US-003). Read only: never creates, changes or deletes anything
// (NFR-08). Reentrant, no QObject: ScanService runs it on a worker thread.
//  - Recursive. Directories and files whose name starts with '.' are skipped (hidden), and so is everything that is
//    neither a directory nor a regular file (sockets, devices, broken symbolic links).
//  - Symbolic links are followed (a link to a film elsewhere is part of the library), but a directory whose real path
//    was already visited is not entered again: link loops ("Diziler/loop -> ..") and two links to one directory end.
//    Paths are reported as reached, below `root` (the link's path, not the target's).
//  - Filters in this order: isVideoFile() (extension), then isSample() (sample clips < 150 MiB are left out). Extras
//    (isExtra()) are NOT filtered here: the scan keeps them as unmatched rows (US-019: no file is lost).
//  - `cancelled` is polled before every directory entry; once it returns true the walk stops and returns what it has.
//  - Names that are not valid UTF-8 (copied from old Latin-1/CP1254 systems) are skipped with a "makara.scan" warning;
//    every other entry of the directory is still listed.
// The result is sorted by relPath. An unreadable root or subdirectory just yields fewer files (and a warning).
[[nodiscard]] QList<FoundFile> walkVideoFiles(const QString &root, const std::function<bool()> &cancelled = {});
