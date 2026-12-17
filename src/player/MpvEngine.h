// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "PlayerEngine.h"

#include <QElapsedTimer>
#include <QHash>
#include <QList>
#include <QPointer>
#include <QString>
#include <QVariant>

#include <optional>
#include <utility>

class MpvController;
struct mpv_handle;

// PlayerEngine on top of libmpv through MpvQt's MpvController (ADR-002).
//
// Threading: MpvController lives on its own thread (MpvQt). Property changes and `file-loaded` reach this object
// through Qt::QueuedConnection, so every PlayerEngine signal is emitted on the thread that owns the engine (the GUI
// thread). Requests (load, seek, set*) use libmpv's thread-safe asynchronous API and never block the caller.
//
// End-of-file: MpvController::endFile only reports "eof"/"error" without the error code, so the engine keeps a weak
// libmpv client of its own that receives nothing but MPV_EVENT_END_FILE (reason + error code). It is drained on the
// engine's thread; the weak client is destroyed in ~MpvEngine, which must run before the controller is destroyed
// (mpv_terminate_destroy waits for every client).
//
// The engine does not own the controller: MpvVideoItem (QML `VideoSurface`) passes the one of its MpvAbstractItem;
// the headless integration test passes a controller with vo=null / ao=null.
class MpvEngine final : public PlayerEngine
{
    Q_OBJECT

public:
    using Option = std::pair<QString, QString>;

    explicit MpvEngine(MpvController *controller, QObject *parent = nullptr);
    ~MpvEngine() override;

    // Options applied before the first load (ADR-002), in order.
    [[nodiscard]] static QList<Option> startupOptions(const QString &hwdec);
    // Sets each option synchronously; failures are logged. Returns false if any option was rejected.
    bool applyOptions(const QList<Option> &options);

    // US-010: mpv reports a truncated file ("valid header, cut body") as a normal end of file. An EOF this far before
    // the duration from the header is reported as EndReason::Error instead. Conservative on purpose (false positives
    // would turn a finished film into an error): at least kPrematureEofSeconds short AND before kPrematureEofRatio.
    //
    // The position judged is the furthest one the engine knows of, not the last observed time-pos:
    // max(observed time-pos, load() start, seek() target; relative target = last position + delta), reset by load().
    // The observed time-pos alone is unreliable at EOF: it arrives through the controller thread while end-file comes
    // from the weak client (two unordered queues), libmpv coalesces property changes behind other events, and a seek to
    // the end may reach EOF without publishing a time-pos near it. Remaining risk: in natural playback the controller
    // thread lagging >= kPrematureEofSeconds AND more than (1 - kPrematureEofRatio) of the file, i.e. only clips
    // shorter than ~20 s played fast on a stalled machine.
    static constexpr double kPrematureEofSeconds = 2.0;
    static constexpr double kPrematureEofRatio = 0.9;
    [[nodiscard]] static bool isPrematureEof(double lastPosition, double duration);

    // mpv `track-list` (MPV_FORMAT_NODE as QVariantList of QVariantMap) -> audio and subtitle tracks, in mpv order.
    [[nodiscard]] static QList<TrackInfo> tracksFromNode(const QVariant &trackList);

    // false: there is no render context yet (MpvVideoItem, until MpvQt's `ready`). A file loaded then would play its
    // sound only, so load() is kept (the last one) and runs when the context is ready. Headless engines are ready.
    void setRenderReady(bool ready);

    void load(const QString &path, double startSeconds) override;
    void setPaused(bool paused) override;
    void seek(double seconds, SeekMode mode = SeekMode::Absolute) override;
    void setSpeed(double factor) override;
    void setVolume(int percent) override;
    void setMuted(bool muted) override;
    void setAbLoop(std::optional<double> a, std::optional<double> b) override;
    void setSubDelay(double seconds) override;
    void setSubtitleInsets(double bottom, double side) override;
    void selectAudioTrack(int id) override;
    void selectSubtitleTrack(int id) override;
    void addExternalSubtitle(const QString &path, bool select) override;
    void setSubtitleLanguages(const QStringList &languages) override;
    void stop() override;

    // Synchronous mpv property read (diagnostics, tests). Invalid QVariant if unavailable.
    [[nodiscard]] QVariant property(const QString &name) const;
    [[nodiscard]] PlaybackDiagnostics diagnostics() const override;
    // GL_RENDERER / GL_VENDOR of the render context (MpvVideoItem reads them once on the render thread).
    void setGlInfo(const QString &renderer, const QString &vendor);

private:
    struct PendingLoad
    {
        QString path;
        double startSeconds = 0.0;
    };

    void observe();
    void onPropertyChanged(const QString &name, const QVariant &value);
    void onVideoReconfig();
    void setPropertyAsync(const QString &name, const QVariant &value);
    void commandAsync(const QVariantList &arguments, int replyId = 0);
    void onAsyncReply(quint64 replyId, int error);
    void updateDiagnostics(const PlaybackDiagnostics &next);

    static void onEndFileWakeup(void *context);
    void drainEndFileEvents();
    void destroyEndFileClient();

    QPointer<MpvController> m_controller;
    mpv_handle *m_endFileClient = nullptr;
    PlaybackDiagnostics m_diagnostics;
    double m_lastPosition = 0.0;
    double m_furthestPosition = 0.0; // see isPrematureEof
    double m_duration = 0.0;
    double m_containerFps = 0.0;
    double m_estimatedFps = 0.0;
    QHash<quint64, QString> m_pendingSubtitles; // reply id of a `sub-add` -> path
    int m_lastReplyId = 0;
    bool m_renderReady = true;
    std::optional<PendingLoad> m_pendingLoad;
    bool m_fileLoaded = false; // since the last load()
    bool m_rejected = false;   // the last load() was a list of files: nothing of its entries is reported
    QElapsedTimer m_sinceLoad; // firstFrameMs: started by load(), read at the first video-reconfig after it
};
