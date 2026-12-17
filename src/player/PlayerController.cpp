// SPDX-License-Identifier: GPL-3.0-or-later
#include "PlayerController.h"

#include "ExternalSubtitleService.h"
#include "PlayerLog.h"
#include "SubtitleEncoding.h"
#include "SubtitleLanguages.h"
#include "TrackNames.h"
#include "platform/SleepInhibitor.h"

#include <QFileInfo>
#include <QGuiApplication>
#include <QLocale>
#include <QMetaObject>
#include <QtTranslation>

#include <algorithm>
#include <cmath>
#include <utility>

namespace {

PlayerController *s_current = nullptr;

const QString kVolumeKey = QStringLiteral("player/volume");
constexpr int kDefaultVolume = 100;
constexpr double kEpsilon = 1e-6;

double rounded(double value, double perUnit)
{
    return std::round(value * perUnit) / perUnit;
}

qsizetype indexOf(const QList<TrackInfo> &tracks, int id) // -1 if there is none
{
    const auto it = std::ranges::find(tracks, id, &TrackInfo::id);
    return it != tracks.cend() ? it - tracks.cbegin() : -1;
}

int selectedId(const QList<TrackInfo> &tracks)
{
    const auto it = std::ranges::find_if(tracks, &TrackInfo::selected);
    return it != tracks.cend() ? it->id : 0;
}

} // namespace

PlayerController::PlayerController(const QString &settingsFile, LanguageManager *languages, QObject *parent)
    : QObject(parent)
    , m_settings(settingsFile, QSettings::IniFormat)
    , m_fmt(languages)
{
    connect(this, &PlayerController::loadedChanged, this, &PlayerController::updateInhibition);
    connect(this, &PlayerController::pausedChanged, this, &PlayerController::updateInhibition);
    bool ok = false;
    const int stored = m_settings.value(kVolumeKey, kDefaultVolume).toInt(&ok);
    m_volume = ok ? std::clamp(stored, 0, 100) : kDefaultVolume;
}

PlayerController::~PlayerController()
{
    if (s_current == this) {
        s_current = nullptr;
    }
    if (m_inhibitor) {
        m_inhibitor->release();
    }
}

PlayerController *PlayerController::current()
{
    return s_current;
}

void PlayerController::setCurrent(PlayerController *player)
{
    s_current = player;
}

void PlayerController::setSleepInhibitor(SleepInhibitor *inhibitor)
{
    m_inhibitor = inhibitor;
    updateInhibition();
}

void PlayerController::updateInhibition()
{
    if (!m_inhibitor) {
        return;
    }
    if (ready() && !m_paused) {
        m_inhibitor->inhibit();
    } else {
        m_inhibitor->release();
    }
}

// ------------------------------------------------------------------------------------------------ engine and file

void PlayerController::attachEngine(PlayerEngine *engine)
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
        connect(m_engine, &PlayerEngine::tracksChanged, this, &PlayerController::onTracks);
        connect(m_engine, &PlayerEngine::fileLoaded, this, &PlayerController::onFileLoaded);
        connect(m_engine, &PlayerEngine::externalSubtitleFailed, this, &PlayerController::onSubtitleFailed);
        connect(m_engine, &PlayerEngine::endOfFile, this, &PlayerController::onEndOfFile);
        connect(m_engine, &PlayerEngine::diagnosticsChanged, this, &PlayerController::onDiagnostics);
        connect(m_engine, &QObject::destroyed, this, [this] {
            resetPlaybackState();
            emit engineChanged();
        });
        onDiagnostics(m_engine->diagnostics());
    } else {
        onDiagnostics(PlaybackDiagnostics{});
    }
    emit engineChanged();
    scheduleLoad();
}

void PlayerController::detachEngine(PlayerEngine *engine)
{
    if (engine == nullptr || m_engine != engine) {
        return;
    }
    m_engine->stop();
    attachEngine(nullptr);
    m_filePath.clear();
    m_fileId = 0;
    m_preferences = {};
    resetFileSettings();
    emit fileChanged();
}

void PlayerController::open(const QString &filePath, double startSeconds, qint64 fileId)
{
    resetPlaybackState();
    m_filePath = filePath;
    m_fileId = fileId;
    m_preferences = {};
    m_addedSubtitle.clear();
    m_addedMessage.clear();
    m_startSeconds = startSeconds;
    emit fileChanged();
    scheduleLoad();
}

void PlayerController::setFilePreferences(const FilePreferences &preferences)
{
    m_preferences = preferences;
}

void PlayerController::scheduleLoad()
{
    if (m_loadPending || !m_engine || m_filePath.isEmpty()) {
        return;
    }
    m_loadPending = true;
    QMetaObject::invokeMethod(this, &PlayerController::loadNow, Qt::QueuedConnection);
}

void PlayerController::loadNow()
{
    m_loadPending = false;
    if (!m_engine || m_filePath.isEmpty()) {
        return;
    }
    qCInfo(lcPlayer) << "player opens" << m_filePath;
    resetFileSettings();
    changeSubDelay(m_preferences.subDelay);
    m_engine->setVolume(m_volume);
    m_engine->setMuted(m_muted);
    m_engine->setPaused(false);
    m_subtitleLanguages = SubtitleLanguages::load(m_settings); // edited in Settings > Subtitles
    m_engine->setSubtitleLanguages(m_subtitleLanguages);
    m_defaultSubtitle = !m_preferences.subtitleTrack && m_preferences.subtitlePath.isEmpty();
    m_engine->load(m_filePath, m_startSeconds);
}

void PlayerController::resetPlaybackState()
{
    if (m_loaded) {
        emit fileClosing();
    }
    const bool wasLoaded = m_loaded;
    const bool wasFailed = m_failed;
    m_loaded = false;
    m_position = 0.0;
    m_failed = false;
    m_errorText.clear();
    onTracks({});
    if (wasLoaded) {
        emit loadedChanged();
        emit positionChanged();
        emit durationChanged();
    }
    if (wasFailed) {
        emit failedChanged();
    }
}

void PlayerController::resetFileSettings()
{
    m_ab.clear();
    applyAbLoop();
    changeSpeed(1.0);
    changeSubDelay(0.0);
}

bool PlayerController::ready() const
{
    return m_engine && m_loaded && !m_failed;
}

void PlayerController::onFileLoaded()
{
    if (m_loaded || m_failed) {
        return;
    }
    m_loaded = true;
    m_storedSubtitles = m_subtitleFiles && m_fileId != 0 ? m_subtitleFiles->pathsFor(m_fileId) : QStringList();
    for (const QString &path : std::as_const(m_storedSubtitles)) {
        m_engine->addExternalSubtitle(path, path == m_preferences.subtitlePath);
    }
    restoreTracks();
    checkDefaultSubtitle();
    emit loadedChanged();
    emit durationChanged();
    emit positionChanged();
}

void PlayerController::onEndOfFile(PlayerEngine::EndReason reason, const QString &error)
{
    switch (reason) {
    case PlayerEngine::EndReason::Stopped: // replaced by another file, or the page closes
        return;
    case PlayerEngine::EndReason::Eof:
        if (m_loaded) {
            emit finished();
        }
        return;
    case PlayerEngine::EndReason::Error:
        break;
    }
    if (m_failed) {
        return;
    }
    m_failed = true;
    m_errorText = error;
    if (m_loaded) {
        m_loaded = false;
        emit loadedChanged();
    }
    emit failedChanged();
}

void PlayerController::onTracks(const QList<TrackInfo> &tracks)
{
    QList<TrackInfo> audio;
    QList<TrackInfo> subtitles;
    for (const TrackInfo &track : tracks) {
        (track.type == TrackInfo::Audio ? audio : subtitles).append(track);
    }
    const int audioTrack = selectedId(audio);
    const int subtitleTrack = selectedId(subtitles);
    if (audio == m_audio && subtitles == m_subtitles && audioTrack == m_audioTrack &&
        subtitleTrack == m_subtitleTrack) {
        return;
    }
    m_audio = audio;
    m_subtitles = subtitles;
    m_audioTrack = audioTrack;
    m_subtitleTrack = subtitleTrack;
    restoreTracks();
    checkDefaultSubtitle();
    emit tracksChanged();
    if (!m_addedSubtitle.isEmpty()) {
        const auto shown = std::ranges::find(m_subtitles, m_subtitleTrack, &TrackInfo::id);
        if (shown != m_subtitles.cend() && shown->externalPath == m_addedSubtitle) {
            m_addedSubtitle.clear();
            emit subtitleChosen(shown->id, shown->externalPath);
            if (const QString message = std::exchange(m_addedMessage, {}); !message.isEmpty()) {
                info(message);
            }
        }
    }
}

// The stored tracks, as soon as the loaded file's list has them (it may arrive after fileLoaded).
void PlayerController::restoreTracks()
{
    if (!m_loaded) {
        return;
    }
    if (m_preferences.audioTrack > 0 && indexOf(m_audio, m_preferences.audioTrack) >= 0) {
        m_engine->selectAudioTrack(std::exchange(m_preferences.audioTrack, 0));
    }
    if (m_preferences.subtitleTrack) {
        const int id = *m_preferences.subtitleTrack;
        const auto track = std::ranges::find(m_subtitles, id, &TrackInfo::id);
        if (id == 0 || (track != m_subtitles.cend() && !m_storedSubtitles.contains(track->externalPath))) {
            m_preferences.subtitleTrack.reset();
            m_engine->selectSubtitleTrack(id);
        }
    }
}

// mpv shows a subtitle file next to the video whatever its language. One in a language the user did not ask for starts
// off, like an embedded one (US-013); a file that does not name its language ("Film.srt") stays.
void PlayerController::checkDefaultSubtitle()
{
    if (!m_loaded || !m_defaultSubtitle || m_subtitleTrack == 0) {
        return;
    }
    m_defaultSubtitle = false;
    const auto track = std::ranges::find(m_subtitles, m_subtitleTrack, &TrackInfo::id);
    if (track == m_subtitles.cend() || !track->external || track->lang.isEmpty()) {
        return;
    }
    const auto language = QLocale::codeToLanguage(track->lang);
    const bool wanted = std::ranges::any_of(
        m_subtitleLanguages, [&](const QString &code) { return QLocale::codeToLanguage(code) == language; });
    if (!wanted) {
        m_engine->selectSubtitleTrack(0);
    }
}

void PlayerController::onDiagnostics(const PlaybackDiagnostics &diagnostics)
{
    if (m_diagnostics != diagnostics) {
        m_diagnostics = diagnostics;
        emit diagnosticsChanged();
    }
}

// ------------------------------------------------------------------------------------------------ play and seek

void PlayerController::togglePause()
{
    if (!ready()) {
        return;
    }
    m_engine->setPaused(!m_paused);
    //% "Playing"
    const QString playing = qtTrId("osd_playing");
    //% "Paused"
    const QString paused = qtTrId("osd_paused");
    info(m_paused ? playing : paused);
}

void PlayerController::seekToFraction(double fraction)
{
    if (ready() && m_duration > 0.0) {
        const double target = std::clamp(fraction, 0.0, 1.0) * m_duration;
        m_engine->seek(target, PlayerEngine::SeekMode::Absolute);
        noteSeek(target, {});
    }
}

void PlayerController::seekBy(double seconds)
{
    if (!ready()) {
        return;
    }
    m_engine->seek(seconds, PlayerEngine::SeekMode::Relative);
    const QString amount = QString::number(std::abs(std::lround(seconds)));
    //% "+%1 s"
    const QString forward = qtTrId("osd_fwd");
    //% "−%1 s"
    const QString back = qtTrId("osd_back");
    noteSeek(m_position + seconds, (seconds < 0.0 ? back : forward).arg(amount));
}

void PlayerController::noteSeek(double target, const QString &message)
{
    if (m_ab.seekTo(target)) {
        applyAbLoop();
        //% "Loop ended"
        info(qtTrId("osd_loop_closed"));
    } else if (!message.isEmpty()) {
        info(message);
    }
}

// ------------------------------------------------------------------------------------------------ speed

void PlayerController::setSpeed(double factor)
{
    changeSpeed(rounded(std::clamp(factor, kMinSpeed, kMaxSpeed), 100.0));
    //% "Speed: %1"
    info(qtTrId("osd_speed").arg(m_fmt.speed(m_speed)));
}

void PlayerController::speedStep(int direction)
{
    // The next tenth in that direction (1.25 -> 1.3 / 1.2), computed on integers.
    const double tenths = m_speed * 10.0;
    const double next = direction > 0 ? std::floor(tenths + kEpsilon) + 1.0 : std::ceil(tenths - kEpsilon) - 1.0;
    setSpeed(next / 10.0);
}

void PlayerController::resetSpeed()
{
    setSpeed(1.0);
}

void PlayerController::changeSpeed(double factor)
{
    if (m_engine) {
        m_engine->setSpeed(factor);
    }
    if (m_speed != factor) {
        m_speed = factor;
        emit speedChanged();
    }
}

// ------------------------------------------------------------------------------------------------ A-B repeat

void PlayerController::abPress()
{
    if (!ready()) {
        return;
    }
    const AbLoopState::Result result = m_ab.press(m_position);
    if (result != AbLoopState::Result::BRejected) {
        applyAbLoop();
    }
    switch (result) {
    case AbLoopState::Result::ASet:
        //% "A: %1"
        info(qtTrId("ab_a_set").arg(m_fmt.clock(*m_ab.a())));
        break;
    case AbLoopState::Result::BSet:
        // B is (just) behind the real position by now, and mpv loops only from before B: start the first round.
        m_engine->seek(*m_ab.a(), PlayerEngine::SeekMode::Absolute);
        //% "A-B loop: %1 – %2"
        info(qtTrId("ab_b_set").arg(m_fmt.clock(*m_ab.a()), m_fmt.clock(*m_ab.b())));
        break;
    case AbLoopState::Result::BRejected:
        //% "B must be after A"
        warn(qtTrId("ab_b_before_a"));
        break;
    case AbLoopState::Result::Cleared:
        //% "A-B loop cleared"
        info(qtTrId("ab_cleared"));
        break;
    }
}

void PlayerController::applyAbLoop()
{
    if (m_engine) {
        m_engine->setAbLoop(m_ab.a(), m_ab.b());
    }
    emit abLoopChanged();
}

// ------------------------------------------------------------------------------------------------ tracks

void PlayerController::cycleAudio()
{
    if (!ready() || m_audio.isEmpty()) {
        return;
    }
    selectAudio(m_audio.at((indexOf(m_audio, m_audioTrack) + 1) % m_audio.size()).id); // none selected: the first
}

void PlayerController::cycleSubtitle()
{
    if (!ready()) {
        return;
    }
    if (m_subtitles.isEmpty()) {
        //% "No subtitles"
        warn(qtTrId("osd_no_sub"));
        return;
    }
    if (m_subtitleTrack == 0) {
        selectSubtitle(m_subtitles.constFirst().id);
        return;
    }
    const qsizetype next = indexOf(m_subtitles, m_subtitleTrack) + 1;
    selectSubtitle(next < m_subtitles.size() ? m_subtitles.at(next).id : 0);
}

void PlayerController::selectAudio(int id)
{
    const auto track = std::ranges::find(m_audio, id, &TrackInfo::id);
    if (!ready() || track == m_audio.cend()) {
        return;
    }
    m_preferences.audioTrack = 0;
    m_engine->selectAudioTrack(id);
    // Shown at once; the engine's next tracksChanged confirms it.
    m_audioTrack = id;
    emit tracksChanged();
    emit audioChosen(id);
    //% "Audio: %1"
    info(qtTrId("osd_audio").arg(TrackNames::fullName(*track)));
}

void PlayerController::selectSubtitle(int id)
{
    const auto track = std::ranges::find(m_subtitles, id, &TrackInfo::id);
    if (!ready() || (id != 0 && track == m_subtitles.cend())) {
        return;
    }
    m_defaultSubtitle = false;
    m_preferences.subtitleTrack.reset();
    m_engine->selectSubtitleTrack(id);
    m_subtitleTrack = id;
    emit tracksChanged();
    emit subtitleChosen(id, id == 0 ? QString() : track->externalPath);
    //% "Off"
    const QString name = id == 0 ? qtTrId("off") : TrackNames::fullName(*track);
    //% "Subtitles: %1"
    info(qtTrId("osd_sub").arg(name));
}

// ------------------------------------------------------------------------------------------------ subtitle delay

void PlayerController::setSubDelay(double seconds)
{
    if (!ready() || m_subtitleTrack == 0) {
        if (ready()) {
            warn(qtTrId("osd_no_sub"));
        }
        return;
    }
    changeSubDelay(rounded(std::clamp(seconds, -kMaxSubDelay, kMaxSubDelay), 10.0));
    emit subDelayChosen(m_subDelay);
    //% "Subtitle delay: %1"
    info(qtTrId("osd_delay").arg(m_fmt.signedSeconds(m_subDelay)));
}

void PlayerController::setSubtitleService(ExternalSubtitleService *subtitles)
{
    m_subtitleFiles = subtitles;
}

bool PlayerController::persistent() const
{
    return m_subtitleFiles != nullptr;
}

bool PlayerController::isSubtitleFile(const QUrl &file)
{
    return file.isLocalFile() && SubtitleEncoding::hasSubtitleSuffix(file.fileName());
}

void PlayerController::loadSubtitle(const QUrl &file)
{
    if (!ready()) {
        return;
    }
    const QString source = file.toLocalFile();
    if (!isSubtitleFile(file)) {
        emit subtitleLoadFailed(file.fileName());
        return;
    }
    QString path = source;
    if (m_subtitleFiles && m_fileId != 0) {
        const auto copy = m_subtitleFiles->import(m_fileId, source);
        if (!copy) {
            qCWarning(lcPlayer) << "subtitle" << source << "not added:" << copy.error().detail;
            emit subtitleLoadFailed(file.fileName());
            return;
        }
        path = *copy;
    }
    addSubtitle(path, {});
}

void PlayerController::showSubtitleCopy(const QString &path, const QString &message)
{
    if (!ready()) {
        return; // in the list when the file is opened again
    }
    if (const auto track = std::ranges::find(m_subtitles, path, &TrackInfo::externalPath);
        track != m_subtitles.cend()) {
        selectSubtitle(track->id);
        if (!message.isEmpty()) {
            info(message);
        }
        return;
    }
    addSubtitle(path, message);
}

bool PlayerController::isDownloadedSubtitle(const QString &path) const
{
    return m_subtitleFiles && m_fileId != 0 && m_subtitleFiles->isDownloaded(m_fileId, path);
}

void PlayerController::addSubtitle(const QString &path, const QString &message)
{
    m_addedSubtitle = path;
    m_addedMessage = message;
    m_preferences.subtitleTrack.reset();
    m_defaultSubtitle = false;
    m_engine->addExternalSubtitle(path, true);
}

void PlayerController::onSubtitleFailed(const QString &path)
{
    if (path != m_addedSubtitle) {
        return; // a stored copy at the start of the file: the engine has logged it
    }
    m_addedSubtitle.clear();
    m_addedMessage.clear();
    if (m_subtitleFiles && m_fileId != 0) {
        m_subtitleFiles->discard(m_fileId, path);
    }
    emit subtitleLoadFailed(QFileInfo(path).fileName());
}

bool PlayerController::setSubDelayText(const QString &text)
{
    QString number = text.trimmed();
    number.replace(QLatin1Char(','), QLatin1Char('.')).replace(QChar(0x2212), QLatin1Char('-'));
    bool ok = false;
    const double seconds = number.toDouble(&ok);
    if (ok && std::isfinite(seconds)) {
        setSubDelay(seconds);
        return true;
    }
    return false;
}

void PlayerController::subDelayStep(int direction)
{
    setSubDelay(m_subDelay + (direction > 0 ? 0.1 : -0.1));
}

void PlayerController::resetSubDelay()
{
    setSubDelay(0.0);
}

void PlayerController::changeSubDelay(double seconds)
{
    if (m_engine) {
        m_engine->setSubDelay(seconds);
    }
    if (m_subDelay != seconds) {
        m_subDelay = seconds;
        emit subDelayChanged();
    }
}

// ------------------------------------------------------------------------------------------------ volume

void PlayerController::setSubtitleInsets(double bottom, double side)
{
    if (m_engine) {
        m_engine->setSubtitleInsets(bottom, side);
    }
}

void PlayerController::setVolume(int percent)
{
    changeMuted(false);
    changeVolume(std::clamp(percent, 0, 100));
}

void PlayerController::volumeStep(int delta)
{
    setVolume(m_volume + delta);
    //% "Volume: %1%"
    info(qtTrId("osd_volume").arg(m_volume));
}

void PlayerController::toggleMute()
{
    changeMuted(!m_muted);
    //% "Muted"
    const QString muted = qtTrId("osd_muted");
    info(m_muted ? muted : qtTrId("osd_volume").arg(m_volume));
}

void PlayerController::changeVolume(int percent)
{
    if (m_volume == percent) {
        return;
    }
    m_volume = percent;
    if (m_engine) {
        m_engine->setVolume(percent);
    }
    // A settings file that cannot be written only means the next run starts with the old value.
    m_settings.setValue(kVolumeKey, percent);
    emit volumeChanged();
}

void PlayerController::changeMuted(bool muted)
{
    if (m_muted == muted) {
        return;
    }
    m_muted = muted;
    if (m_engine) {
        m_engine->setMuted(muted);
    }
    emit mutedChanged();
}

void PlayerController::info(const QString &text)
{
    emit osdRequested(text, QStringLiteral("info"));
}

void PlayerController::warn(const QString &text)
{
    emit osdRequested(text, QStringLiteral("warning"));
}

// ------------------------------------------------------------------------------------------------ getters

PlayerEngine *PlayerController::engine() const
{
    return m_engine;
}

QString PlayerController::filePath() const
{
    return m_filePath;
}

qint64 PlayerController::fileId() const
{
    return m_fileId;
}

bool PlayerController::loaded() const
{
    return m_loaded;
}

bool PlayerController::paused() const
{
    return m_paused;
}

double PlayerController::position() const
{
    return m_loaded ? m_position : 0.0;
}

double PlayerController::duration() const
{
    return m_loaded ? m_duration : 0.0;
}

bool PlayerController::failed() const
{
    return m_failed;
}

QString PlayerController::errorText() const
{
    return m_errorText;
}

double PlayerController::speed() const
{
    return m_speed;
}

bool PlayerController::speedChipVisible() const
{
    return m_speed != 1.0;
}

int PlayerController::volume() const
{
    return m_volume;
}

bool PlayerController::muted() const
{
    return m_muted;
}

double PlayerController::abA() const
{
    return m_ab.a().value_or(-1.0);
}

double PlayerController::abB() const
{
    return m_ab.b().value_or(-1.0);
}

QString PlayerController::abChipText() const
{
    if (m_ab.b()) {
        return QStringLiteral("A–B");
    }
    return m_ab.a() ? QStringLiteral("A") : QString();
}

double PlayerController::subDelay() const
{
    return m_subDelay;
}

QList<TrackInfo> PlayerController::audioTracks() const
{
    return m_audio;
}

QList<TrackInfo> PlayerController::subtitleTracks() const
{
    return m_subtitles;
}

int PlayerController::audioTrack() const
{
    return m_audioTrack;
}

int PlayerController::subtitleTrack() const
{
    return m_subtitleTrack;
}

PlaybackDiagnostics PlayerController::diagnostics() const
{
    return m_diagnostics;
}

QString PlayerController::platform()
{
    return QGuiApplication::platformName();
}
