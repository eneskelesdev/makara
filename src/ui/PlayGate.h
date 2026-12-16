// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "library/LibraryQueries.h"

#include <QObject>
#include <QString>
#include <QTimer>

#include <chrono>

class Database;
class FileSystemProbe;
class FolderService;
class Router;
class ScanService;

// Every "Play" of a library file goes through here (US-022, US-033; QML singleton `PlayGate`): the player opens only
// if the file's folder is Online and the file is there. Otherwise `state` says which dialog the shell shows and the
// request is kept:
//
//   ""             nothing pending
//   "waiting"      "Connect the disk": its disk is not connected
//   "stillMissing" the same after retry() did not find it either
//   "duplicate"    the same dialog: the disk's ID is on several disks
//   "found"        the disk is back; the player opens after Options::foundDelay, from the position asked for
//   "notFound"     "File not found": the disk is connected, the file (or its folder) is not at `expectedPath`
//
// Follows FolderService::foldersChanged: the folder is found at whatever path its disk is mounted now; another disk
// changes nothing. Main thread only.
class PlayGate : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QString state READ state NOTIFY stateChanged FINAL)
    Q_PROPERTY(QString diskName READ diskName NOTIFY stateChanged FINAL)
    Q_PROPERTY(QString expectedPath READ expectedPath NOTIFY stateChanged FINAL)

public:
    struct Options
    {
        std::chrono::milliseconds foundDelay{800}; // how long "Disk found" can be read
    };

    PlayGate(Database &database, FolderService &folders, ScanService &scans, Router &router,
             const FileSystemProbe &probe, Options options, QObject *parent = nullptr);

    [[nodiscard]] QString state() const { return m_state; }
    [[nodiscard]] QString diskName() const { return m_diskName; }
    [[nodiscard]] QString expectedPath() const { return m_expectedPath; }

    // Plays the file from `startSeconds` (0 = from the beginning), now or once its disk is there. false if its folder
    // is not in the library.
    bool play(const PlayableFile &file, double startSeconds);

    // "Try again": looks at the disks again.
    Q_INVOKABLE void retry();
    // Drops the request.
    Q_INVOKABLE void cancel();
    // "Rescan" of the file's folder; drops the request.
    Q_INVOKABLE void rescan();

signals:
    void stateChanged();

private:
    // Brings the pending request to the state its folder is in. `retried`: an offline disk is "stillMissing".
    void evaluate(bool retried);
    void start();
    void setState(const QString &state, const QString &diskName = {}, const QString &expectedPath = {});

    FolderService &m_folders;
    ScanService &m_scans;
    Router &m_router;
    const FileSystemProbe &m_probe;
    LibraryQueries m_queries;
    QTimer m_foundTimer;
    PlayableFile m_file; // fileId 0: nothing pending
    double m_startSeconds = 0.0;
    QString m_state;
    QString m_diskName;
    QString m_expectedPath;
};
