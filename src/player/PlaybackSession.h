// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "Error.h"
#include "repositories/ExternalPlaybackRepository.h"
#include "repositories/PlaybackStateRepository.h"

#include <QObject>
#include <QString>
#include <QTimer>

#include <expected>

class Clock;
class Database;
class ExternalSubtitleService;
class PlayerController;

// The memory of the playing file (US-013 - US-017): follows PlayerController and keeps playback_state, or
// external_playback_state for a file that is not in the library (US-032), up to date. On open() it hands the file's
// stored tracks and subtitle delay to the player; while the file plays it stores the position every saveIntervalMs and
// once more when the file is left (page closed, another file, application quits, end of file). ProgressPolicy decides
// what a position means. A playback that fails stores nothing more (US-010).
//
// Library files are known by their id (media_files), so progress survives a disk that is mounted elsewhere (US-033);
// other files by their path (ExternalPlaybackRepository); nothing is remembered about a file with id 0. The start
// position is the caller's (Router::play).
// Main thread only.
class PlaybackSession : public QObject
{
    Q_OBJECT

public:
    struct Options
    {
        int saveIntervalMs = 5000; // at most 10 s may be lost (US-016)
    };

    // Everything must outlive the session.
    PlaybackSession(Database &database, const Clock &clock, PlayerController &player,
                    ExternalSubtitleService &subtitles, Options options, QObject *parent = nullptr);
    ~PlaybackSession() override;

    PlaybackSession(const PlaybackSession &) = delete;
    PlaybackSession &operator=(const PlaybackSession &) = delete;

    // Stores the current position now (also called when the application quits).
    void save();

signals:
    // A file was left and its stored progress may have changed.
    void progressChanged(qint64 fileId);

private:
    void begin();
    void end();
    void onPosition();
    void onAudioChosen(int id);
    void onSubtitleChosen(int id, const QString &externalPath);
    void onSubDelayChosen(double seconds);
    void store(std::expected<void, Error> result, const char *what);

    [[nodiscard]] bool external() const { return ExternalPlaybackRepository::isExternal(m_state.fileId); }
    void storeTracks(const char *what);

    PlaybackStateRepository m_states;
    ExternalPlaybackRepository m_externalStates;
    PlayerController &m_player;
    ExternalSubtitleService &m_subtitles;
    QTimer m_saveTimer;
    PlaybackState m_state;     // of the open file; fileId 0: nothing is remembered
    double m_lastPosition = 0; // last position the player reported
    double m_played = 0;       // last position reached by playing, not by a jump
    double m_saved = -1;       // position of the last save(), -1 = none
    bool m_markedWatched = false;
    bool m_changed = false;
};
