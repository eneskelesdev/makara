// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "repositories/MediaFileRepository.h"
#include "repositories/PlaybackStateRepository.h"

#include <QObject>
#include <QString>

class Clock;
class Database;
class FolderService;
class PlayerController;

// The disk of the playing library file goes away (US-024; QML singleton `DiskLoss`): playback is ended
// (PlayerController::detachEngine(), which makes PlaybackSession store the position) and `lost` asks the player's page
// for the "Disk disconnected" dialog. Lost means: the file's folder went Offline while its page is open, or the engine
// reported an error and the folder cannot be read or is at another path by now. An engine error alone is "can't be
// played"; it turns into this one if the disk is reported gone a moment later. A cloned disk that is connected during
// playback (DuplicateUuid) does not stop it.
//
// `lost` ends with dismiss() (the page is left) or the next file. Never waits for the engine or the disk. Main thread
// only.
class DiskLossWatch : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool lost READ lost NOTIFY lostChanged FINAL)
    Q_PROPERTY(QString diskName READ diskName NOTIFY lostChanged FINAL)
    // Where "Resume" will continue (seconds); -1 = no position is stored (just started, or watched).
    Q_PROPERTY(double savedPosition READ savedPosition NOTIFY lostChanged FINAL)

public:
    // Everything must outlive the watch. Create it after the PlaybackSession of `player`, which stores first.
    DiskLossWatch(Database &database, const Clock &clock, FolderService &folders, PlayerController &player,
                  QObject *parent = nullptr);

    [[nodiscard]] bool lost() const { return m_lost; }
    [[nodiscard]] QString diskName() const { return m_diskName; }
    [[nodiscard]] double savedPosition() const { return m_savedPosition; }

    Q_INVOKABLE void dismiss();

signals:
    void lostChanged();

private:
    void onFileChanged();
    void check();

    MediaFileRepository m_files;
    PlaybackStateRepository m_states;
    FolderService &m_folders;
    PlayerController &m_player;
    qint64 m_folderId = 0; // of the open library file; 0: nothing to watch
    QString m_folderPath;  // when the file was opened
    bool m_lost = false;
    QString m_diskName;
    double m_savedPosition = -1.0;
};
