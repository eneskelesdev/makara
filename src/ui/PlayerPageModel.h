// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "player/PlayerEngine.h"

#include <QObject>
#include <QPointer>
#include <QString>

// View-model of the spike player page (T-005, qml/player/PlayerPage.qml; QML type `PlayerPageModel`). Opens
// `filePath` on `engine` and turns the engine's signals into bindable state. T-022's PlayerController takes over the
// player rules; this class only keeps what the spike page shows.
//
// Loading: once both `engine` and `filePath` are set, the file is loaded from the event loop (queued), so whoever
// observes the engine (Launch.attachPlayer -> --diag-run) is connected before the first engine signal.
// Stale signals (PlayerEngine::load note): position/duration/pause before the new file's fileLoaded and
// endOfFile(Stopped) of a replaced file are ignored.
class PlayerPageModel : public QObject
{
    Q_OBJECT
    Q_PROPERTY(PlayerEngine *engine READ engine WRITE setEngine NOTIFY engineChanged FINAL)
    Q_PROPERTY(QString filePath READ filePath WRITE setFilePath NOTIFY filePathChanged FINAL)
    // Where the file starts, in seconds; set together with filePath (read when the queued load runs).
    Q_PROPERTY(double startPosition MEMBER m_startPosition NOTIFY startPositionChanged FINAL)
    Q_PROPERTY(bool loaded READ loaded NOTIFY loadedChanged FINAL)
    Q_PROPERTY(bool paused READ paused NOTIFY pausedChanged FINAL)
    Q_PROPERTY(double position READ position NOTIFY positionChanged FINAL)
    Q_PROPERTY(double duration READ duration NOTIFY durationChanged FINAL)
    Q_PROPERTY(bool failed READ failed NOTIFY failedChanged FINAL)
    Q_PROPERTY(QString errorText READ errorText NOTIFY failedChanged FINAL)
    Q_PROPERTY(PlaybackDiagnostics diagnostics READ diagnostics NOTIFY diagnosticsChanged FINAL)
    // QPA platform of this process ("wayland", "xcb", "offscreen").
    Q_PROPERTY(QString platform READ platform CONSTANT FINAL)

public:
    explicit PlayerPageModel(QObject *parent = nullptr);

    [[nodiscard]] PlayerEngine *engine() const;
    void setEngine(PlayerEngine *engine);
    [[nodiscard]] QString filePath() const;
    void setFilePath(const QString &path);

    [[nodiscard]] bool loaded() const;
    [[nodiscard]] bool paused() const;
    [[nodiscard]] double position() const;
    [[nodiscard]] double duration() const;
    [[nodiscard]] bool failed() const;
    [[nodiscard]] QString errorText() const;
    [[nodiscard]] PlaybackDiagnostics diagnostics() const;
    [[nodiscard]] static QString platform();

    Q_INVOKABLE void togglePause();
    // Jumps to `fraction` (clamped to 0..1) of the duration; ignored until the duration is known.
    Q_INVOKABLE void seekToFraction(double fraction);
    // Relative seek in seconds (keyboard on the seek bar).
    Q_INVOKABLE void seekBy(double seconds);

signals:
    void engineChanged();
    void filePathChanged();
    void startPositionChanged();
    void loadedChanged();
    void pausedChanged();
    void positionChanged();
    void durationChanged();
    void failedChanged();
    void diagnosticsChanged();

private:
    void scheduleLoad();
    void loadNow();
    void resetPlaybackState();
    void onFileLoaded();
    void onEndOfFile(PlayerEngine::EndReason reason, const QString &error);
    void onDiagnostics(const PlaybackDiagnostics &diagnostics);

    QPointer<PlayerEngine> m_engine;
    QString m_filePath;
    double m_startPosition = 0.0;
    bool m_loadPending = false;
    bool m_loaded = false;
    bool m_paused = false;
    double m_position = 0.0;
    double m_duration = 0.0;
    bool m_failed = false;
    QString m_errorText;
    PlaybackDiagnostics m_diagnostics;
};
