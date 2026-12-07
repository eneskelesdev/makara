// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "player/PlayerEngine.h"

#include <QList>
#include <QString>
#include <QStringList>
#include <QVariantList>

#include <optional>

// Scriptable PlayerEngine for tests (ADR-002, ADR-005). It never plays anything: every request is recorded in
// calls(), and the test makes the "engine" answer by calling the emit*/set* helpers. No signal is emitted on its own,
// so the test decides the order and timing of every event.
//
//     FakePlayerEngine engine;
//     controller.open(&engine, path);                       // code under test
//     QCOMPARE(engine.lastCall("load")->args, (QVariantList{path, 0.0}));
//     engine.emitDuration(600); engine.emitFileLoaded(); engine.emitEof();
class FakePlayerEngine final : public PlayerEngine
{
    Q_OBJECT

public:
    // One recorded request. `args` hold the arguments in declaration order; std::nullopt (setAbLoop) is an invalid
    // QVariant, SeekMode is stored as QVariant::fromValue(mode).
    struct Call
    {
        QString method;
        QVariantList args;

        friend bool operator==(const Call &, const Call &) = default;
    };

    using PlayerEngine::PlayerEngine;

    void load(const QString &path, double startSeconds) override;
    void setPaused(bool paused) override;
    void seek(double seconds, SeekMode mode = SeekMode::Absolute) override;
    void setSpeed(double factor) override;
    void setVolume(int percent) override;
    void setMuted(bool muted) override;
    void setAbLoop(std::optional<double> a, std::optional<double> b) override;
    void setSubDelay(double seconds) override;
    void selectAudioTrack(int id) override;
    void selectSubtitleTrack(int id) override;
    void addExternalSubtitle(const QString &path, bool select) override;
    void stop() override;

    [[nodiscard]] const QList<Call> &calls() const;
    [[nodiscard]] QStringList callNames() const;
    // The most recent call of `method`, if any.
    [[nodiscard]] std::optional<Call> lastCall(const QString &method) const;
    void clearCalls();

    // Test-driven events (emitted synchronously on the calling thread).
    void emitPosition(double seconds);
    void emitDuration(double seconds);
    void emitPaused(bool paused);
    void emitFileLoaded();
    void emitEof();
    void emitStopped();
    void emitError(const QString &error);
    // Stores the tracks (tracks()) and emits tracksChanged.
    void setTracks(const QList<TrackInfo> &tracks);
    [[nodiscard]] QList<TrackInfo> tracks() const;
    // Stores the diagnostics (diagnostics()) and emits diagnosticsChanged.
    void setDiagnostics(const PlaybackDiagnostics &diagnostics);
    [[nodiscard]] PlaybackDiagnostics diagnostics() const;

private:
    void record(const QString &method, const QVariantList &args);

    QList<Call> m_calls;
    QList<TrackInfo> m_tracks;
    PlaybackDiagnostics m_diagnostics;
};
