// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QMetaType>
#include <QObject>
#include <QString>
#include <QStringList>

#include <optional>

// One audio or subtitle track of the loaded file (mpv `track-list`; video tracks are not listed). `id` is mpv's
// track number (`aid` / `sid`), stable for a given file.
struct TrackInfo
{
    Q_GADGET
    Q_PROPERTY(int id MEMBER id)
    Q_PROPERTY(Type type MEMBER type)
    Q_PROPERTY(QString lang MEMBER lang)
    Q_PROPERTY(QString title MEMBER title)
    Q_PROPERTY(QString codec MEMBER codec)
    Q_PROPERTY(int channels MEMBER channels)
    Q_PROPERTY(bool external MEMBER external)
    Q_PROPERTY(bool isDefault MEMBER isDefault)
    Q_PROPERTY(QString externalPath MEMBER externalPath)
    Q_PROPERTY(bool selected MEMBER selected)

public:
    enum Type { Audio, Subtitle };
    Q_ENUM(Type)

    int id = 0;
    Type type = Audio;
    QString lang{}; // ISO 639 code as stored in the file ("tur", "eng"); empty if unknown
    QString title{};
    QString codec{};
    int channels = 0; // audio only (`demux-channel-count`); 0 if unknown
    bool external = false;
    bool isDefault = false;
    QString externalPath{}; // external subtitles only
    bool selected = false;  // the track being played; at most one per type

    friend bool operator==(const TrackInfo &, const TrackInfo &) = default;
};

// What the decoder / renderer is actually doing (T-005 diagnostics panel, --diag-run).
struct PlaybackDiagnostics
{
    Q_GADGET
    Q_PROPERTY(QString hwdecRequested MEMBER hwdecRequested)
    Q_PROPERTY(QString hwdecCurrent MEMBER hwdecCurrent)
    Q_PROPERTY(QString hwdecInterop MEMBER hwdecInterop)
    Q_PROPERTY(QString videoCodec MEMBER videoCodec)
    Q_PROPERTY(QString glRenderer MEMBER glRenderer)
    Q_PROPERTY(QString glVendor MEMBER glVendor)
    Q_PROPERTY(int width MEMBER width)
    Q_PROPERTY(int height MEMBER height)
    Q_PROPERTY(double fps MEMBER fps)
    Q_PROPERTY(qint64 droppedFrames MEMBER droppedFrames)
    Q_PROPERTY(qint64 decoderDroppedFrames MEMBER decoderDroppedFrames)
    Q_PROPERTY(qint64 firstFrameMs MEMBER firstFrameMs)

public:
    QString hwdecRequested{};        // mpv `hwdec` option as applied (HwdecConfig)
    QString hwdecCurrent{};          // mpv `hwdec-current` ("no" = software decoding)
    QString hwdecInterop{};          // mpv `hwdec-interop`, empty if unknown
    QString videoCodec{};            // mpv `video-codec`
    QString glRenderer{};            // GL_RENDERER of the Qt Quick render context, read once
    QString glVendor{};              // GL_VENDOR of the Qt Quick render context, read once
    int width = 0;                   // `video-params/w`
    int height = 0;                  // `video-params/h`
    double fps = 0.0;                // `estimated-vf-fps`, falling back to `container-fps`
    qint64 droppedFrames = 0;        // `frame-drop-count` (video output)
    qint64 decoderDroppedFrames = 0; // `decoder-frame-drop-count`
    qint64 firstFrameMs = -1;        // ms from load() to the first video reconfig (frame at the VO); -1 = none

    friend bool operator==(const PlaybackDiagnostics &, const PlaybackDiagnostics &) = default;
};

// The only door to the video engine (ADR-002). Application code (PlayerController, PlaybackSession) talks to this
// interface; MpvEngine implements it with libmpv (MpvQt), tests use tests/support/FakePlayerEngine.
// Every call is asynchronous: results arrive as signals, always on the thread that owns the engine (the GUI thread).
class PlayerEngine : public QObject
{
    Q_OBJECT

public:
    enum class SeekMode {
        Absolute, // seconds from the start of the file
        Relative, // seconds from the current position (negative = backwards)
    };
    Q_ENUM(SeekMode)

    enum class EndReason {
        Eof,     // played to the end
        Stopped, // stop(), or replaced by another load()
        Error,   // could not be opened or decoded; the signal carries mpv's error text
    };
    Q_ENUM(EndReason)

    using QObject::QObject;
    ~PlayerEngine() override;

    // Opens `path` and starts playing at `startSeconds` (0 = from the beginning). Replaces the current file.
    // Signals are asynchronous: after load() returns, the previous file may still deliver late positionChanged /
    // durationChanged (and other property) signals, and endOfFile(Stopped) for the replaced file. Consumers
    // (PlaybackSession, T-022) should ignore position/duration until the new file's fileLoaded and must not treat
    // that Stopped as the end of the new session.
    virtual void load(const QString &path, double startSeconds) = 0;
    virtual void setPaused(bool paused) = 0;
    virtual void seek(double seconds, SeekMode mode = SeekMode::Absolute) = 0;
    virtual void setSpeed(double factor) = 0;
    virtual void setVolume(int percent) = 0;
    virtual void setMuted(bool muted) = 0;
    // A-B loop points in seconds; std::nullopt clears a point.
    virtual void setAbLoop(std::optional<double> a, std::optional<double> b) = 0;
    virtual void setSubDelay(double seconds) = 0;
    // Keeps subtitles clear of the player's controls, in fractions of the picture's height: `bottom` lifts them, `side`
    // is the width left free on both sides (their lines wrap before it). 0 / 0 = their normal place.
    virtual void setSubtitleInsets(double bottom, double side) = 0;
    virtual void selectAudioTrack(int id) = 0;
    virtual void selectSubtitleTrack(int id) = 0; // 0 = subtitles off
    // externalSubtitleFailed(path) if the file cannot be read as a subtitle.
    virtual void addExternalSubtitle(const QString &path, bool select) = 0;
    // Subtitle languages ("tr", "en") in order of preference for the files loaded from now on; a file without a
    // subtitle in one of them starts with subtitles off.
    virtual void setSubtitleLanguages(const QStringList &languages) = 0;
    virtual void stop() = 0;

    // The current diagnostics (the last value diagnosticsChanged carried): lets late observers (panel, --diag-run)
    // start from what was emitted before they connected (e.g. hwdecRequested, set at construction).
    [[nodiscard]] virtual PlaybackDiagnostics diagnostics() const = 0;

signals:
    void positionChanged(double seconds);
    void durationChanged(double seconds);
    void pausedChanged(bool paused);
    void tracksChanged(const QList<TrackInfo> &tracks);
    void fileLoaded();
    void externalSubtitleFailed(const QString &path);
    void endOfFile(PlayerEngine::EndReason reason, const QString &error);
    void diagnosticsChanged(const PlaybackDiagnostics &diagnostics);
};
