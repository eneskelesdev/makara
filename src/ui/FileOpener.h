// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "library/LibraryQueries.h"
#include "repositories/ExternalPlaybackRepository.h"
#include "repositories/MediaFileRepository.h"

#include <QObject>
#include <QString>
#include <QUrl>

class Clock;
class Database;
class FolderService;
class Router;

// Opens a video file the user chose outside the library pages (US-032; QML singleton `FileOpener`): Ctrl+O / "Open
// file", a file dropped on the window, the command line. A file of the library is played as that library item. Any
// other one is remembered by its path (ExternalPlaybackRepository) and never added to the library. Both go on where
// they were left. What is no playable file shows the player's "can't be played" view.
//
// The path is looked at on a worker thread (its disk may be asleep); a later open() replaces one that is still
// waiting. Main thread only.
class FileOpener : public QObject
{
    Q_OBJECT

public:
    // Everything must outlive the opener.
    FileOpener(Database &database, const Clock &clock, FolderService &folders, Router &router,
               QObject *parent = nullptr);

    Q_INVOKABLE void open(const QUrl &file); // ignored if it is not local
    Q_INVOKABLE void openPath(const QString &path);
    // A local file with a video suffix (what the window accepts when dropped).
    [[nodiscard]] Q_INVOKABLE static bool isVideo(const QUrl &file);

private:
    // `canonicalPath`: without symbolic links; empty if there is no such regular file.
    void play(const QString &path, const QString &canonicalPath);
    [[nodiscard]] qint64 libraryFile(const QString &path) const; // 0 = not in the library

    LibraryQueries m_queries;
    MediaFileRepository m_files;
    PlaybackStateRepository m_states;
    ExternalPlaybackRepository m_externalStates;
    FolderService &m_folders;
    Router &m_router;
    quint64 m_request = 0;
};
