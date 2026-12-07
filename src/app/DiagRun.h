// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "player/PlayerEngine.h"

#include <QByteArray>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QTimer>

#include <chrono>

// --diag-run=<seconds> (T-005, spike measurements and `gpu` tests): plays the file in the normal window, then reports
// the engine's diagnostics as one line of JSON and asks main() to exit.
//
// The play time is counted from the file's fileLoaded. The run also ends early on end of file (exit 0), on a playback
// error (exit 1) and when no file is loaded within `loadTimeout` of construction (exit 1). `end` in the JSON says
// which.
class DiagRun : public QObject
{
    Q_OBJECT

public:
    DiagRun(std::chrono::milliseconds playFor, QString platform, QObject *parent = nullptr,
            std::chrono::milliseconds loadTimeout = std::chrono::seconds(30));

    // Watches `engine` (call before it loads the file). Later calls (a second page) are ignored.
    void attach(PlayerEngine *engine);

    // One-line JSON (no trailing newline): hwdecRequested, hwdecCurrent, interop, glRenderer, glVendor, codec, width,
    // height, fps, droppedFrames, decoderDroppedFrames, firstFrameMs, platform, plus position (seconds played),
    // end ("timer" | "eof" | "error" | "timeout") and error (empty unless end is "error").
    // Diagnostics as last seen while playing: mpv clears the stream properties when the file ends, so empty / zero
    // values in `next` do not overwrite known ones; drop counters only grow; firstFrameMs keeps the first value.
    [[nodiscard]] static PlaybackDiagnostics merge(const PlaybackDiagnostics &known, const PlaybackDiagnostics &next);

    [[nodiscard]] static QByteArray toJson(const PlaybackDiagnostics &diagnostics, const QString &platform,
                                           double position, const QString &end, const QString &error = {});

signals:
    // Emitted once; main() prints `json` to stdout and exits with `exitCode`.
    void finished(int exitCode, const QByteArray &json);

private:
    void finish(int exitCode, const QString &end, const QString &error = {});

    std::chrono::milliseconds m_playFor;
    QString m_platform;
    QPointer<PlayerEngine> m_engine;
    PlaybackDiagnostics m_diagnostics;
    QTimer m_loadTimer;
    QTimer m_playTimer;
    double m_position = 0.0;
    bool m_finished = false;
};
