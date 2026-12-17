// SPDX-License-Identifier: GPL-3.0-or-later
#include "PlaybackSession.h"

#include "ExternalSubtitleService.h"
#include "PlayerController.h"
#include "PlayerLog.h"
#include "ProgressPolicy.h"

#include <QCoreApplication>

#include <cmath>
#include <utility>

namespace {

// A larger step between two reported positions is a jump.
constexpr double kMaxPlayedStep = 2.0;

const QString kAudioPrefix = QStringLiteral("aid:");
const QString kSubtitlePrefix = QStringLiteral("sid:");
const QString kExternalPrefix = QStringLiteral("ext:");
const QString kSubtitlesOff = QStringLiteral("off");

// The number behind `prefix`; 0 if `value` is something else.
qint64 numberAfter(const QString &prefix, const QString &value)
{
    return value.startsWith(prefix) ? value.sliced(prefix.size()).toLongLong() : 0;
}

} // namespace

PlaybackSession::PlaybackSession(Database &database, const Clock &clock, PlayerController &player,
                                 ExternalSubtitleService &subtitles, Options options, QObject *parent)
    : QObject(parent)
    , m_states(database, clock)
    , m_externalStates(database, clock)
    , m_player(player)
    , m_subtitles(subtitles)
{
    m_saveTimer.setInterval(options.saveIntervalMs);
    connect(&m_saveTimer, &QTimer::timeout, this, &PlaybackSession::save);
    connect(&player, &PlayerController::fileChanged, this, &PlaybackSession::begin);
    connect(&player, &PlayerController::positionChanged, this, &PlaybackSession::onPosition);
    connect(&player, &PlayerController::fileClosing, this, &PlaybackSession::end);
    connect(&player, &PlayerController::finished, this, &PlaybackSession::end);
    // Failed: the last periodic save stays as it is.
    connect(&player, &PlayerController::failedChanged, this, [this] {
        if (m_player.failed()) {
            end();
        }
    });
    connect(&player, &PlayerController::audioChosen, this, &PlaybackSession::onAudioChosen);
    connect(&player, &PlayerController::subtitleChosen, this, &PlaybackSession::onSubtitleChosen);
    connect(&player, &PlayerController::subDelayChosen, this, &PlaybackSession::onSubDelayChosen);
    if (const QCoreApplication *app = QCoreApplication::instance()) {
        connect(app, &QCoreApplication::aboutToQuit, this, &PlaybackSession::save);
    }
}

PlaybackSession::~PlaybackSession() = default;

void PlaybackSession::begin()
{
    m_saveTimer.stop();
    m_state = {};
    m_lastPosition = 0;
    m_played = 0;
    m_saved = -1;
    m_markedWatched = false;
    m_changed = false;
    const qint64 fileId = m_player.fileId();
    if (fileId == 0) {
        return;
    }
    const auto stored =
        ExternalPlaybackRepository::isExternal(fileId) ? m_externalStates.get(-fileId) : m_states.get(fileId);
    if (!stored) {
        qCWarning(lcPlayer) << "cannot read the progress of file" << fileId << ":" << stored.error().detail;
    } else if (*stored) {
        m_state = **stored;
    }
    m_state.fileId = fileId;

    PlayerController::FilePreferences preferences;
    preferences.audioTrack = static_cast<int>(numberAfter(kAudioPrefix, m_state.audioTrack));
    if (m_state.subtitleTrack == kSubtitlesOff) {
        preferences.subtitleTrack = 0;
    } else if (const qint64 sid = numberAfter(kSubtitlePrefix, m_state.subtitleTrack); sid > 0) {
        preferences.subtitleTrack = static_cast<int>(sid);
    } else if (const qint64 external = numberAfter(kExternalPrefix, m_state.subtitleTrack); external > 0) {
        preferences.subtitlePath = m_subtitles.pathOf(fileId, external);
    }
    preferences.subDelay = m_state.subDelayMs / 1000.0;
    m_player.setFilePreferences(preferences);
    m_saveTimer.start();
}

void PlaybackSession::end()
{
    if (m_state.fileId == 0) {
        return;
    }
    save();
    m_saveTimer.stop();
    const qint64 fileId = std::exchange(m_state, {}).fileId;
    if (m_changed) {
        emit progressChanged(fileId);
    }
}

void PlaybackSession::onPosition()
{
    const double position = m_player.position();
    const double step = position - m_lastPosition;
    if (step > 0.0 && step <= kMaxPlayedStep) {
        m_played = position;
    }
    m_lastPosition = position;
}

void PlaybackSession::save()
{
    if (m_state.fileId == 0 || !m_player.loaded()) {
        return;
    }
    double position = m_player.position();
    const double duration = m_player.duration();
    ProgressPolicy::Action action = ProgressPolicy::actionFor(position, duration);
    if (action == ProgressPolicy::Action::MarkWatched && m_played != position) {
        // Jumped there and nothing has played since. In a truncated file that can be past the last picture, and the
        // engine reports a normal end: only what was really played counts.
        position = m_played;
        action = ProgressPolicy::actionFor(position, duration);
    }
    if (position == m_saved) {
        return;
    }
    switch (action) {
    case ProgressPolicy::Action::Keep:
        return;
    case ProgressPolicy::Action::Save: {
        const std::optional<double> known = duration > 0.0 ? std::optional<double>(duration) : std::nullopt;
        store(external() ? m_externalStates.savePosition(-m_state.fileId, position, known)
                         : m_states.savePosition(m_state.fileId, position, known),
              "position");
        m_markedWatched = false;
        break;
    }
    case ProgressPolicy::Action::MarkWatched:
        if (m_markedWatched) {
            return;
        }
        store(external() ? m_externalStates.finish(-m_state.fileId, duration)
                         : m_states.finish(m_state.fileId, duration),
              "watched mark");
        m_markedWatched = true;
        break;
    }
    m_saved = position;
    if (m_state.hiddenFromContinue) {
        store(m_states.setHiddenFromContinue(m_state.fileId, false), "list entry");
        m_state.hiddenFromContinue = false;
    }
}

void PlaybackSession::onAudioChosen(int id)
{
    if (m_state.fileId != 0) {
        m_state.audioTrack = kAudioPrefix + QString::number(id);
        storeTracks("audio track");
    }
}

void PlaybackSession::onSubtitleChosen(int id, const QString &externalPath)
{
    if (m_state.fileId == 0) {
        return;
    }
    // Track numbers of added files depend on how many there are: those are known by their row. A file next to the
    // video has no row and keeps its number.
    const auto external = externalPath.isEmpty() ? std::nullopt : m_subtitles.idOf(m_state.fileId, externalPath);
    if (id == 0) {
        m_state.subtitleTrack = kSubtitlesOff;
    } else if (external) {
        m_state.subtitleTrack = kExternalPrefix + QString::number(*external);
    } else {
        m_state.subtitleTrack = kSubtitlePrefix + QString::number(id);
    }
    storeTracks("subtitle track");
}

void PlaybackSession::onSubDelayChosen(double seconds)
{
    if (m_state.fileId != 0) {
        m_state.subDelayMs = static_cast<int>(std::lround(seconds * 1000.0));
        store(external() ? m_externalStates.setSubDelay(-m_state.fileId, m_state.subDelayMs)
                         : m_states.setSubDelay(m_state.fileId, m_state.subDelayMs),
              "subtitle delay");
    }
}

void PlaybackSession::storeTracks(const char *what)
{
    store(external() ? m_externalStates.setTracks(-m_state.fileId, m_state.audioTrack, m_state.subtitleTrack)
                     : m_states.setTracks(m_state.fileId, m_state.audioTrack, m_state.subtitleTrack),
          what);
}

void PlaybackSession::store(std::expected<void, Error> result, const char *what)
{
    if (!result) {
        qCWarning(lcPlayer) << "cannot store the" << what << "of file" << m_state.fileId << ":"
                            << result.error().detail;
        return;
    }
    m_changed = true;
}
