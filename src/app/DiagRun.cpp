// SPDX-License-Identifier: GPL-3.0-or-later
#include "DiagRun.h"

#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>
#include <utility>

DiagRun::DiagRun(std::chrono::milliseconds playFor, QString platform, QObject *parent,
                 std::chrono::milliseconds loadTimeout)
    : QObject(parent)
    , m_playFor(playFor)
    , m_platform(std::move(platform))
{
    m_loadTimer.setSingleShot(true);
    m_loadTimer.setInterval(loadTimeout);
    connect(&m_loadTimer, &QTimer::timeout, this,
            [this] { finish(1, QStringLiteral("timeout"), QStringLiteral("file not loaded in time")); });
    m_playTimer.setSingleShot(true);
    m_playTimer.setInterval(m_playFor);
    connect(&m_playTimer, &QTimer::timeout, this, [this] { finish(0, QStringLiteral("timer")); });
    m_loadTimer.start(); // also covers a page that never attaches its engine
}

void DiagRun::attach(PlayerEngine *engine)
{
    if (m_engine || engine == nullptr || m_finished) {
        return;
    }
    m_engine = engine;
    m_diagnostics = engine->diagnostics();
    connect(engine, &PlayerEngine::diagnosticsChanged, this,
            [this](const PlaybackDiagnostics &next) { m_diagnostics = merge(m_diagnostics, next); });
    connect(engine, &PlayerEngine::positionChanged, this, [this](double seconds) { m_position = seconds; });
    connect(engine, &PlayerEngine::fileLoaded, this, [this] {
        if (!m_playTimer.isActive() && !m_finished) {
            m_loadTimer.stop();
            m_playTimer.start();
        }
    });
    connect(engine, &PlayerEngine::endOfFile, this, [this](PlayerEngine::EndReason reason, const QString &error) {
        switch (reason) {
        case PlayerEngine::EndReason::Eof:
            finish(0, QStringLiteral("eof"));
            break;
        case PlayerEngine::EndReason::Error:
            finish(1, QStringLiteral("error"), error);
            break;
        case PlayerEngine::EndReason::Stopped:
            break;
        }
    });
}

PlaybackDiagnostics DiagRun::merge(const PlaybackDiagnostics &known, const PlaybackDiagnostics &next)
{
    PlaybackDiagnostics merged = known;
    const auto text = [](QString &target, const QString &value) {
        if (!value.isEmpty()) {
            target = value;
        }
    };
    text(merged.hwdecRequested, next.hwdecRequested);
    text(merged.hwdecCurrent, next.hwdecCurrent);
    text(merged.hwdecInterop, next.hwdecInterop);
    text(merged.videoCodec, next.videoCodec);
    text(merged.glRenderer, next.glRenderer);
    text(merged.glVendor, next.glVendor);
    if (next.width > 0 && next.height > 0) {
        merged.width = next.width;
        merged.height = next.height;
    }
    if (next.fps > 0.0) {
        merged.fps = next.fps;
    }
    merged.droppedFrames = std::max(known.droppedFrames, next.droppedFrames);
    merged.decoderDroppedFrames = std::max(known.decoderDroppedFrames, next.decoderDroppedFrames);
    if (merged.firstFrameMs < 0) {
        merged.firstFrameMs = next.firstFrameMs;
    }
    return merged;
}

QByteArray DiagRun::toJson(const PlaybackDiagnostics &diagnostics, const QString &platform, double position,
                           const QString &end, const QString &error)
{
    const QJsonObject object{
        {QStringLiteral("hwdecRequested"), diagnostics.hwdecRequested},
        {QStringLiteral("hwdecCurrent"), diagnostics.hwdecCurrent},
        {QStringLiteral("interop"), diagnostics.hwdecInterop},
        {QStringLiteral("glRenderer"), diagnostics.glRenderer},
        {QStringLiteral("glVendor"), diagnostics.glVendor},
        {QStringLiteral("codec"), diagnostics.videoCodec},
        {QStringLiteral("width"), diagnostics.width},
        {QStringLiteral("height"), diagnostics.height},
        {QStringLiteral("fps"), diagnostics.fps},
        {QStringLiteral("droppedFrames"), diagnostics.droppedFrames},
        {QStringLiteral("decoderDroppedFrames"), diagnostics.decoderDroppedFrames},
        {QStringLiteral("firstFrameMs"), diagnostics.firstFrameMs},
        {QStringLiteral("platform"), platform},
        {QStringLiteral("position"), position},
        {QStringLiteral("end"), end},
        {QStringLiteral("error"), error},
    };
    return QJsonDocument(object).toJson(QJsonDocument::Compact);
}

void DiagRun::finish(int exitCode, const QString &end, const QString &error)
{
    if (m_finished) {
        return;
    }
    m_finished = true;
    m_loadTimer.stop();
    m_playTimer.stop();
    emit finished(exitCode, toJson(m_diagnostics, m_platform, m_position, end, error));
}
