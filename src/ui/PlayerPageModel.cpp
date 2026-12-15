// SPDX-License-Identifier: GPL-3.0-or-later
#include "PlayerPageModel.h"

#include "player/PlayerLog.h"

#include <QGuiApplication>
#include <QMetaObject>

#include <algorithm>

PlayerPageModel::PlayerPageModel(QObject *parent)
    : QObject(parent)
{}

PlayerEngine *PlayerPageModel::engine() const
{
    return m_engine;
}

void PlayerPageModel::setEngine(PlayerEngine *engine)
{
    if (m_engine == engine) {
        return;
    }
    if (m_engine) {
        disconnect(m_engine, nullptr, this, nullptr);
    }
    m_engine = engine;
    resetPlaybackState();
    if (m_engine) {
        connect(m_engine, &PlayerEngine::positionChanged, this, [this](double seconds) {
            if (m_loaded && m_position != seconds) {
                m_position = seconds;
                emit positionChanged();
            }
        });
        connect(m_engine, &PlayerEngine::durationChanged, this, [this](double seconds) {
            // Kept even before fileLoaded: mpv may publish the new file's duration first. A stale value of the
            // replaced file can only arrive earlier on the same queue, so the last one received is the right one.
            if (m_duration != seconds) {
                m_duration = seconds;
                if (m_loaded) {
                    emit durationChanged();
                }
            }
        });
        connect(m_engine, &PlayerEngine::pausedChanged, this, [this](bool paused) {
            if (m_paused != paused) {
                m_paused = paused;
                emit pausedChanged();
            }
        });
        connect(m_engine, &PlayerEngine::fileLoaded, this, &PlayerPageModel::onFileLoaded);
        connect(m_engine, &PlayerEngine::endOfFile, this, &PlayerPageModel::onEndOfFile);
        connect(m_engine, &PlayerEngine::diagnosticsChanged, this, &PlayerPageModel::onDiagnostics);
        onDiagnostics(m_engine->diagnostics());
    } else {
        onDiagnostics(PlaybackDiagnostics{});
    }
    emit engineChanged();
    scheduleLoad();
}

QString PlayerPageModel::filePath() const
{
    return m_filePath;
}

void PlayerPageModel::setFilePath(const QString &path)
{
    if (m_filePath == path) {
        return;
    }
    m_filePath = path;
    emit filePathChanged();
    resetPlaybackState();
    scheduleLoad();
}

bool PlayerPageModel::loaded() const
{
    return m_loaded;
}

bool PlayerPageModel::paused() const
{
    return m_paused;
}

double PlayerPageModel::position() const
{
    return m_loaded ? m_position : 0.0;
}

double PlayerPageModel::duration() const
{
    return m_loaded ? m_duration : 0.0;
}

bool PlayerPageModel::failed() const
{
    return m_failed;
}

QString PlayerPageModel::errorText() const
{
    return m_errorText;
}

PlaybackDiagnostics PlayerPageModel::diagnostics() const
{
    return m_diagnostics;
}

QString PlayerPageModel::platform()
{
    return QGuiApplication::platformName();
}

void PlayerPageModel::togglePause()
{
    if (m_engine && m_loaded && !m_failed) {
        m_engine->setPaused(!m_paused);
    }
}

void PlayerPageModel::seekToFraction(double fraction)
{
    if (m_engine && m_loaded && !m_failed && m_duration > 0.0) {
        m_engine->seek(std::clamp(fraction, 0.0, 1.0) * m_duration, PlayerEngine::SeekMode::Absolute);
    }
}

void PlayerPageModel::seekBy(double seconds)
{
    if (m_engine && m_loaded && !m_failed) {
        m_engine->seek(seconds, PlayerEngine::SeekMode::Relative);
    }
}

void PlayerPageModel::scheduleLoad()
{
    if (m_loadPending || !m_engine || m_filePath.isEmpty()) {
        return;
    }
    m_loadPending = true;
    QMetaObject::invokeMethod(this, &PlayerPageModel::loadNow, Qt::QueuedConnection);
}

void PlayerPageModel::loadNow()
{
    m_loadPending = false;
    if (!m_engine || m_filePath.isEmpty()) {
        return;
    }
    qCInfo(lcPlayer) << "player page opens" << m_filePath;
    m_engine->load(m_filePath, m_startPosition);
}

void PlayerPageModel::resetPlaybackState()
{
    const bool wasLoaded = m_loaded;
    const bool wasFailed = m_failed;
    m_loaded = false;
    m_position = 0.0;
    m_failed = false;
    m_errorText.clear();
    if (wasLoaded) {
        emit loadedChanged();
        emit positionChanged();
        emit durationChanged();
    }
    if (wasFailed) {
        emit failedChanged();
    }
}

void PlayerPageModel::onFileLoaded()
{
    if (m_loaded || m_failed) {
        return;
    }
    m_loaded = true;
    emit loadedChanged();
    emit durationChanged();
    emit positionChanged();
}

void PlayerPageModel::onEndOfFile(PlayerEngine::EndReason reason, const QString &error)
{
    if (reason != PlayerEngine::EndReason::Error || m_failed) {
        return; // Eof: the spike page stays on the last state (T-023 returns to the previous page); Stopped: replaced
    }
    m_failed = true;
    m_errorText = error;
    if (m_loaded) {
        m_loaded = false;
        emit loadedChanged();
    }
    emit failedChanged();
}

void PlayerPageModel::onDiagnostics(const PlaybackDiagnostics &diagnostics)
{
    if (m_diagnostics == diagnostics) {
        return;
    }
    m_diagnostics = diagnostics;
    emit diagnosticsChanged();
}
