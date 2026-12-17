// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "library/LibraryQueries.h"

#include <QObject>
#include <QSettings>
#include <QString>
#include <QTimer>

#include <chrono>
#include <optional>

class Database;
class FileSystemProbe;
class FolderService;
class PlayerController;
class PlayGate;

// "Play the next episode automatically" (US-031; QML singleton `NextEpisode`). When an episode of the library has
// played to its end and the next one (LibraryQueries::episodeAfter) is on a connected disk, `waiting` shows the "Up
// next" card and counts down; then that episode plays from its beginning in the open player. Nothing happens when the
// setting is off or there is no such episode: the player closes as after any file (US-009).
//
// The page leaves the decision to this class: after PlayerController::finished either `waiting` becomes true or
// closeRequested() follows (QML handlers of `finished` run before C++ slots, so they cannot ask). `waiting` ends with
// playNow() or the end of the countdown; with cancel() or when the episode's disk goes away, both with
// closeRequested(); and when the player page is left. Main thread only.
class NextEpisodeController : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool autoplay READ autoplay WRITE setAutoplay NOTIFY autoplayChanged FINAL)
    Q_PROPERTY(bool waiting READ waiting NOTIFY waitingChanged FINAL)
    Q_PROPERTY(int secondsLeft READ secondsLeft NOTIFY secondsLeftChanged FINAL)
    Q_PROPERTY(int season READ season NOTIFY waitingChanged FINAL)
    Q_PROPERTY(int episode READ episode NOTIFY waitingChanged FINAL)
    Q_PROPERTY(QString title READ title NOTIFY waitingChanged FINAL) // may be empty
    Q_PROPERTY(QString stillUrl READ stillUrl NOTIFY waitingChanged FINAL)

public:
    struct Options
    {
        int seconds = 10;
        std::chrono::milliseconds tick{1000}; // one second of the countdown
    };

    // Everything must outlive the controller. Create it after the PlaybackSession of `player`, which marks the finished
    // episode as watched first, and before the DiskLossWatch: a finished file has no position to lose.
    NextEpisodeController(Database &database, FolderService &folders, const FileSystemProbe &probe,
                          PlayerController &player, PlayGate &gate, const QString &settingsFile, QString imagesDir,
                          Options options, QObject *parent = nullptr);

    [[nodiscard]] bool autoplay() const { return m_autoplay; }
    void setAutoplay(bool autoplay); // stored; on by default
    [[nodiscard]] bool waiting() const { return m_next.fileId > 0; }
    [[nodiscard]] int secondsLeft() const { return m_secondsLeft; }
    [[nodiscard]] int season() const { return m_next.season; }
    [[nodiscard]] int episode() const { return m_next.episode; }
    [[nodiscard]] QString title() const { return m_next.title; }
    [[nodiscard]] QString stillUrl() const;

    Q_INVOKABLE void playNow();
    Q_INVOKABLE void cancel();

signals:
    void autoplayChanged();
    void waitingChanged();
    void secondsLeftChanged();
    // A file has ended and nothing follows: the player closes.
    void closeRequested();

private:
    void onFinished();
    void onTick();
    [[nodiscard]] std::optional<EpisodeRow> findNext() const; // after the finished file, if it can be played now
    [[nodiscard]] bool isThere(const EpisodeRow &episode) const;
    EpisodeRow clear(); // returns the episode that was waiting

    LibraryQueries m_queries;
    FolderService &m_folders;
    const FileSystemProbe &m_probe;
    PlayerController &m_player;
    PlayGate &m_gate;
    QSettings m_settings;
    QString m_imagesDir;
    Options m_options;
    QTimer m_timer;
    EpisodeRow m_next; // fileId 0: nothing waits
    int m_secondsLeft = 0;
    bool m_autoplay = true;
};
