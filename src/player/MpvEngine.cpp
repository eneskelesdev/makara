// SPDX-License-Identifier: GPL-3.0-or-later
#include "MpvEngine.h"

#include "PlayerLog.h"

#include <MpvController>

#include <QMetaObject>
#include <QVariantList>
#include <QVariantMap>

#include <algorithm>
#include <cmath>
#include <utility>

#include <mpv/client.h>

namespace {

// reply_userdata of our property observations (lets ~MpvEngine remove exactly these).
constexpr uint64_t kObserveId = 0x4d414b41; // "MAKA"

const QString kTimePos = QStringLiteral("time-pos");
const QString kDuration = QStringLiteral("duration");
const QString kPause = QStringLiteral("pause");
const QString kTrackList = QStringLiteral("track-list");
const QString kHwdecCurrent = QStringLiteral("hwdec-current");
const QString kHwdecInterop = QStringLiteral("hwdec-interop");
const QString kVideoCodec = QStringLiteral("video-codec");
const QString kVideoParams = QStringLiteral("video-params");
const QString kContainerFps = QStringLiteral("container-fps");
const QString kEstimatedVfFps = QStringLiteral("estimated-vf-fps");
const QString kFrameDropCount = QStringLiteral("frame-drop-count");
const QString kDecoderFrameDropCount = QStringLiteral("decoder-frame-drop-count");

// Time values go to mpv as strings ("C" locale, fixed precision): mpv parses them like command-line values, which
// also covers properties whose special value is a string (ab-loop-a = "no").
QString timeString(double seconds)
{
    return QString::number(seconds, 'f', 3);
}

bool isError(const QVariant &value)
{
    return !value.isValid() || value.metaType() == QMetaType::fromType<ErrorReturn>();
}

} // namespace

MpvEngine::MpvEngine(MpvController *controller, QObject *parent)
    : PlayerEngine(parent)
    , m_controller(controller)
{
    Q_ASSERT(controller != nullptr && controller->mpv() != nullptr);

    connect(controller, &MpvController::propertyChanged, this, &MpvEngine::onPropertyChanged, Qt::QueuedConnection);
    connect(
        controller, &MpvController::fileLoaded, this,
        [this] {
            if (m_rejected) {
                return;
            }
            m_fileLoaded = true;
            emit fileLoaded();
        },
        Qt::QueuedConnection);
    connect(
        controller, &MpvController::asyncReply, this,
        [this](const QVariant & /*data*/, const mpv_event &event) {
            if (event.event_id == MPV_EVENT_COMMAND_REPLY) {
                onAsyncReply(event.reply_userdata, event.error);
            }
        },
        Qt::QueuedConnection);
    connect(controller, &MpvController::videoReconfig, this, &MpvEngine::onVideoReconfig, Qt::QueuedConnection);

    m_endFileClient = mpv_create_weak_client(controller->mpv(), "makara-end-file");
    if (m_endFileClient == nullptr) {
        qCCritical(lcPlayer) << "could not create the mpv end-file client; end of file will not be reported";
    } else {
        for (int id = MPV_EVENT_NONE + 1; id <= MPV_EVENT_HOOK; ++id) {
            mpv_request_event(m_endFileClient, static_cast<mpv_event_id>(id), id == MPV_EVENT_END_FILE ? 1 : 0);
        }
        mpv_set_wakeup_callback(m_endFileClient, &MpvEngine::onEndFileWakeup, this);
    }

    observe();
}

MpvEngine::~MpvEngine()
{
    destroyEndFileClient();
    if (m_controller) {
        m_controller->unobserveProperty(kObserveId);
    }
}

QList<MpvEngine::Option> MpvEngine::startupOptions(const QString &hwdec)
{
    return {
        {QStringLiteral("hwdec"), hwdec},
        {QStringLiteral("keep-open"), QStringLiteral("no")},
        {QStringLiteral("audio-pitch-correction"), QStringLiteral("yes")},
        {QStringLiteral("sub-auto"), QStringLiteral("exact")},
        {QStringLiteral("sub-codepage"), QStringLiteral("cp1254")},
        {QStringLiteral("subs-fallback"), QStringLiteral("no")},
        {QStringLiteral("input-default-bindings"), QStringLiteral("no")},
        {QStringLiteral("osc"), QStringLiteral("no")},
        {QStringLiteral("ytdl"), QStringLiteral("no")},
        {QStringLiteral("load-scripts"), QStringLiteral("no")},
    };
}

bool MpvEngine::applyOptions(const QList<Option> &options)
{
    if (!m_controller) {
        return false;
    }
    bool allApplied = true;
    for (const auto &[name, value] : options) {
        const int result = m_controller->setProperty(name, value);
        if (result < 0) {
            allApplied = false;
            qCWarning(lcPlayer) << "mpv rejected option" << name << "=" << value << ":" << mpv_error_string(result);
            continue;
        }
        if (name == QLatin1String("hwdec")) {
            PlaybackDiagnostics next = m_diagnostics;
            next.hwdecRequested = value;
            updateDiagnostics(next);
        }
    }
    return allApplied;
}

bool MpvEngine::isPrematureEof(double lastPosition, double duration)
{
    return duration > 0.0 && duration - lastPosition >= kPrematureEofSeconds &&
           lastPosition < duration * kPrematureEofRatio;
}

QList<TrackInfo> MpvEngine::tracksFromNode(const QVariant &trackList)
{
    QList<TrackInfo> tracks;
    const QVariantList entries = trackList.toList();
    for (const QVariant &entry : entries) {
        const QVariantMap map = entry.toMap();
        const QString type = map.value(QStringLiteral("type")).toString();
        TrackInfo track;
        if (type == QLatin1String("audio")) {
            track.type = TrackInfo::Audio;
        } else if (type == QLatin1String("sub")) {
            track.type = TrackInfo::Subtitle;
        } else {
            continue; // video (and future) tracks are not selectable in the player
        }
        track.id = map.value(QStringLiteral("id")).toInt();
        track.lang = map.value(QStringLiteral("lang")).toString();
        track.title = map.value(QStringLiteral("title")).toString();
        track.codec = map.value(QStringLiteral("codec")).toString();
        track.channels = map.value(QStringLiteral("demux-channel-count")).toInt();
        track.external = map.value(QStringLiteral("external")).toBool();
        track.isDefault = map.value(QStringLiteral("default")).toBool();
        track.externalPath = map.value(QStringLiteral("external-filename")).toString();
        track.selected = map.value(QStringLiteral("selected")).toBool();
        tracks.append(track);
    }
    return tracks;
}

void MpvEngine::setRenderReady(bool ready)
{
    m_renderReady = ready;
    if (ready && m_pendingLoad) {
        const PendingLoad pending = *std::exchange(m_pendingLoad, std::nullopt);
        load(pending.path, pending.startSeconds);
    }
}

void MpvEngine::load(const QString &path, double startSeconds)
{
    if (!m_renderReady) {
        qCDebug(lcPlayer) << "load waits for the render context:" << path;
        m_pendingLoad = PendingLoad{.path = path, .startSeconds = startSeconds};
        return;
    }
    // A new file: forget the previous file's stream facts (GL info and the requested hwdec stay).
    PlaybackDiagnostics next;
    next.hwdecRequested = m_diagnostics.hwdecRequested;
    next.glRenderer = m_diagnostics.glRenderer;
    next.glVendor = m_diagnostics.glVendor;
    m_lastPosition = 0.0;
    m_furthestPosition = std::max(0.0, startSeconds);
    m_duration = 0.0;
    m_containerFps = 0.0;
    m_estimatedFps = 0.0;
    m_fileLoaded = false;
    m_rejected = false;
    m_sinceLoad.start();
    updateDiagnostics(next);

    QVariantList arguments{QStringLiteral("loadfile"), path, QStringLiteral("replace")};
    if (startSeconds > 0.0) {
        // loadfile <url> <flags> <index> <options>: per-file option, does not leak into the next load.
        arguments << QStringLiteral("-1") << QStringLiteral("start=%1").arg(timeString(startSeconds));
    }
    qCInfo(lcPlayer) << "load" << path << "start" << startSeconds;
    commandAsync(arguments);
}

void MpvEngine::setPaused(bool paused)
{
    setPropertyAsync(kPause, paused);
}

void MpvEngine::seek(double seconds, SeekMode mode)
{
    // The target counts as reached for the truncated-file check: mpv may jump to the end without publishing a
    // time-pos near it (see isPrematureEof). A late m_lastPosition only underestimates a relative target.
    const double target = mode == SeekMode::Absolute ? seconds : m_lastPosition + seconds;
    m_furthestPosition = std::max(m_furthestPosition, target);
    commandAsync({QStringLiteral("seek"), timeString(seconds),
                  mode == SeekMode::Absolute ? QStringLiteral("absolute") : QStringLiteral("relative")});
}

void MpvEngine::setSpeed(double factor)
{
    setPropertyAsync(QStringLiteral("speed"), factor);
}

void MpvEngine::setVolume(int percent)
{
    setPropertyAsync(QStringLiteral("volume"), qint64{percent});
}

void MpvEngine::setMuted(bool muted)
{
    setPropertyAsync(QStringLiteral("mute"), muted);
}

void MpvEngine::setAbLoop(std::optional<double> a, std::optional<double> b)
{
    const auto point = [](std::optional<double> seconds) {
        return seconds ? timeString(*seconds) : QStringLiteral("no");
    };
    setPropertyAsync(QStringLiteral("ab-loop-a"), point(a));
    setPropertyAsync(QStringLiteral("ab-loop-b"), point(b));
}

void MpvEngine::setSubDelay(double seconds)
{
    setPropertyAsync(QStringLiteral("sub-delay"), timeString(seconds));
}

void MpvEngine::setSubtitleInsets(double bottom, double side)
{
    // sub-pos: percent of the height (100 = at the bottom); sub-margin-x: pixels of a 720 px high picture.
    constexpr double kReferenceHeight = 720.0;
    constexpr double kDefaultMargin = 19.0;
    setPropertyAsync(QStringLiteral("sub-pos"), 100.0 * (1.0 - std::clamp(bottom, 0.0, 1.0)));
    setPropertyAsync(QStringLiteral("sub-margin-x"),
                     qint64{std::lround(std::clamp(side * kReferenceHeight, kDefaultMargin, 300.0))});
}

void MpvEngine::selectAudioTrack(int id)
{
    setPropertyAsync(QStringLiteral("aid"), id > 0 ? QVariant(qint64{id}) : QVariant(QStringLiteral("no")));
}

void MpvEngine::selectSubtitleTrack(int id)
{
    setPropertyAsync(QStringLiteral("sid"), id > 0 ? QVariant(qint64{id}) : QVariant(QStringLiteral("no")));
}

void MpvEngine::addExternalSubtitle(const QString &path, bool select)
{
    const int replyId = ++m_lastReplyId;
    m_pendingSubtitles.insert(static_cast<quint64>(replyId), path);
    commandAsync({QStringLiteral("sub-add"), path, select ? QStringLiteral("select") : QStringLiteral("auto")},
                 replyId);
}

void MpvEngine::onAsyncReply(quint64 replyId, int error)
{
    const QString path = m_pendingSubtitles.take(replyId);
    if (!path.isEmpty() && error < 0) {
        qCWarning(lcPlayer) << "mpv could not load the subtitle" << path << ":" << mpv_error_string(error);
        emit externalSubtitleFailed(path);
    }
}

void MpvEngine::setSubtitleLanguages(const QStringList &languages)
{
    setPropertyAsync(QStringLiteral("slang"), languages.join(QLatin1Char(',')));
}

void MpvEngine::stop()
{
    m_pendingLoad.reset();
    commandAsync({QStringLiteral("stop")});
}

QVariant MpvEngine::property(const QString &name) const
{
    if (!m_controller) {
        return {};
    }
    const QVariant value = m_controller->getProperty(name);
    return isError(value) ? QVariant() : value;
}

PlaybackDiagnostics MpvEngine::diagnostics() const
{
    return m_diagnostics;
}

void MpvEngine::setGlInfo(const QString &renderer, const QString &vendor)
{
    qCInfo(lcPlayer) << "GL renderer:" << renderer << "vendor:" << vendor;
    PlaybackDiagnostics next = m_diagnostics;
    next.glRenderer = renderer;
    next.glVendor = vendor;
    updateDiagnostics(next);
}

void MpvEngine::observe()
{
    const std::pair<const QString &, mpv_format> properties[] = {
        {kTimePos, MPV_FORMAT_DOUBLE},       {kDuration, MPV_FORMAT_DOUBLE},
        {kPause, MPV_FORMAT_FLAG},           {kTrackList, MPV_FORMAT_NODE},
        {kHwdecCurrent, MPV_FORMAT_STRING},  {kHwdecInterop, MPV_FORMAT_STRING},
        {kVideoCodec, MPV_FORMAT_STRING},    {kVideoParams, MPV_FORMAT_NODE},
        {kContainerFps, MPV_FORMAT_DOUBLE},  {kEstimatedVfFps, MPV_FORMAT_DOUBLE},
        {kFrameDropCount, MPV_FORMAT_INT64}, {kDecoderFrameDropCount, MPV_FORMAT_INT64},
    };
    for (const auto &[name, format] : properties) {
        m_controller->observeProperty(name, format, kObserveId);
    }
}

void MpvEngine::onPropertyChanged(const QString &name, const QVariant &value)
{
    if (name == kTimePos) {
        if (value.isValid()) {
            m_lastPosition = value.toDouble();
            m_furthestPosition = std::max(m_furthestPosition, m_lastPosition);
            emit positionChanged(m_lastPosition);
        }
        return;
    }
    if (name == kDuration) {
        if (value.isValid()) {
            m_duration = value.toDouble();
            emit durationChanged(m_duration);
        }
        return;
    }
    if (name == kPause) {
        emit pausedChanged(value.toBool());
        return;
    }
    if (name == kTrackList) {
        emit tracksChanged(tracksFromNode(value));
        return;
    }

    PlaybackDiagnostics next = m_diagnostics;
    if (name == kHwdecCurrent) {
        next.hwdecCurrent = value.toString();
    } else if (name == kHwdecInterop) {
        next.hwdecInterop = value.toString();
    } else if (name == kVideoCodec) {
        next.videoCodec = value.toString();
    } else if (name == kVideoParams) {
        const QVariantMap params = value.toMap();
        next.width = params.value(QStringLiteral("w")).toInt();
        next.height = params.value(QStringLiteral("h")).toInt();
    } else if (name == kContainerFps || name == kEstimatedVfFps) {
        (name == kContainerFps ? m_containerFps : m_estimatedFps) = value.toDouble();
        next.fps = m_estimatedFps > 0.0 ? m_estimatedFps : m_containerFps;
    } else if (name == kFrameDropCount) {
        next.droppedFrames = value.toLongLong();
    } else if (name == kDecoderFrameDropCount) {
        next.decoderDroppedFrames = value.toLongLong();
    } else {
        return; // observed by someone else on the same controller
    }
    updateDiagnostics(next);
}

void MpvEngine::onVideoReconfig()
{
    // MPV_EVENT_VIDEO_RECONFIG: the first decoded frame has reached the video output (later ones: size/format
    // changes). Only the first after load() counts; it arrives queued, so the value includes the hop to this thread.
    // Before the new file's file-loaded it is a late event of the replaced file.
    if (!m_sinceLoad.isValid() || !m_fileLoaded || m_diagnostics.firstFrameMs >= 0) {
        return;
    }
    PlaybackDiagnostics next = m_diagnostics;
    next.firstFrameMs = m_sinceLoad.elapsed();
    qCInfo(lcPlayer) << "first frame after" << next.firstFrameMs << "ms";
    updateDiagnostics(next);
}

void MpvEngine::setPropertyAsync(const QString &name, const QVariant &value)
{
    if (!m_controller) {
        return;
    }
    if (const int result = m_controller->setPropertyAsync(name, value); result < 0) {
        qCWarning(lcPlayer) << "could not set" << name << ":" << mpv_error_string(result);
    }
}

void MpvEngine::commandAsync(const QVariantList &arguments, int replyId)
{
    if (!m_controller) {
        return;
    }
    if (const int result = m_controller->commandAsync(arguments, replyId); result < 0) {
        qCWarning(lcPlayer) << "mpv command failed" << arguments << ":" << mpv_error_string(result);
    }
}

void MpvEngine::updateDiagnostics(const PlaybackDiagnostics &next)
{
    if (next == m_diagnostics) {
        return;
    }
    m_diagnostics = next;
    emit diagnosticsChanged(m_diagnostics);
}

void MpvEngine::onEndFileWakeup(void *context)
{
    // Called on an arbitrary libmpv thread: only hop to the engine's thread here.
    QMetaObject::invokeMethod(static_cast<MpvEngine *>(context), &MpvEngine::drainEndFileEvents, Qt::QueuedConnection);
}

void MpvEngine::drainEndFileEvents()
{
    while (m_endFileClient != nullptr) {
        const mpv_event *event = mpv_wait_event(m_endFileClient, 0);
        if (event->event_id == MPV_EVENT_NONE) {
            return;
        }
        if (event->event_id == MPV_EVENT_SHUTDOWN) {
            destroyEndFileClient(); // the core is going away; let mpv_terminate_destroy finish
            return;
        }
        if (event->event_id != MPV_EVENT_END_FILE) {
            continue;
        }
        const auto *endFile = static_cast<const mpv_event_end_file *>(event->data);
        switch (endFile->reason) {
        case MPV_END_FILE_REASON_EOF:
            if (isPrematureEof(m_furthestPosition, m_duration)) {
                const QString error = QStringLiteral("file ended at %1 s of %2 s (truncated?)")
                                          .arg(m_furthestPosition, 0, 'f', 1)
                                          .arg(m_duration, 0, 'f', 1);
                qCWarning(lcPlayer) << "playback failed:" << error;
                emit endOfFile(EndReason::Error, error);
            } else {
                emit endOfFile(EndReason::Eof, {});
            }
            break;
        case MPV_END_FILE_REASON_STOP:
        case MPV_END_FILE_REASON_QUIT:
            emit endOfFile(EndReason::Stopped, {});
            break;
        case MPV_END_FILE_REASON_ERROR: {
            const QString error = QString::fromUtf8(mpv_error_string(endFile->error));
            qCWarning(lcPlayer) << "playback failed:" << error;
            emit endOfFile(EndReason::Error, error);
            break;
        }
        case MPV_END_FILE_REASON_REDIRECT:
            // A directory or a playlist (.m3u, ...): mpv would go on with its entries. Makara plays single files.
            qCWarning(lcPlayer) << "playback failed: not a video file but a list of files";
            m_rejected = true;
            stop();
            emit endOfFile(EndReason::Error, QStringLiteral("not a single video file"));
            break;
        }
    }
}

void MpvEngine::destroyEndFileClient()
{
    if (m_endFileClient == nullptr) {
        return;
    }
    // After this returns no wakeup callback can be running (libmpv holds the same lock while calling it).
    mpv_set_wakeup_callback(m_endFileClient, nullptr, nullptr);
    mpv_destroy(m_endFileClient);
    m_endFileClient = nullptr;
}
