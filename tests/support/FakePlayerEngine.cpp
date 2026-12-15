// SPDX-License-Identifier: GPL-3.0-or-later
#include "FakePlayerEngine.h"

#include <QMetaProperty>

#include <algorithm>

namespace {

QVariant optionalSeconds(std::optional<double> seconds)
{
    return seconds ? QVariant(*seconds) : QVariant();
}

} // namespace

void FakePlayerEngine::load(const QString &path, double startSeconds)
{
    record(QStringLiteral("load"), {path, startSeconds});
}

void FakePlayerEngine::setPaused(bool paused)
{
    record(QStringLiteral("setPaused"), {paused});
}

void FakePlayerEngine::seek(double seconds, SeekMode mode)
{
    record(QStringLiteral("seek"), {seconds, QVariant::fromValue(mode)});
}

void FakePlayerEngine::setSpeed(double factor)
{
    record(QStringLiteral("setSpeed"), {factor});
}

void FakePlayerEngine::setVolume(int percent)
{
    record(QStringLiteral("setVolume"), {percent});
}

void FakePlayerEngine::setMuted(bool muted)
{
    record(QStringLiteral("setMuted"), {muted});
}

void FakePlayerEngine::setAbLoop(std::optional<double> a, std::optional<double> b)
{
    record(QStringLiteral("setAbLoop"), {optionalSeconds(a), optionalSeconds(b)});
}

void FakePlayerEngine::setSubDelay(double seconds)
{
    record(QStringLiteral("setSubDelay"), {seconds});
}

void FakePlayerEngine::selectAudioTrack(int id)
{
    record(QStringLiteral("selectAudioTrack"), {id});
}

void FakePlayerEngine::selectSubtitleTrack(int id)
{
    record(QStringLiteral("selectSubtitleTrack"), {id});
}

void FakePlayerEngine::addExternalSubtitle(const QString &path, bool select)
{
    record(QStringLiteral("addExternalSubtitle"), {path, select});
}

void FakePlayerEngine::stop()
{
    record(QStringLiteral("stop"), {});
}

const QList<FakePlayerEngine::Call> &FakePlayerEngine::calls() const
{
    return m_calls;
}

QStringList FakePlayerEngine::callNames() const
{
    QStringList names;
    names.reserve(m_calls.size());
    for (const Call &call : m_calls) {
        names.append(call.method);
    }
    return names;
}

std::optional<FakePlayerEngine::Call> FakePlayerEngine::lastCall(const QString &method) const
{
    const auto found =
        std::find_if(m_calls.crbegin(), m_calls.crend(), [&method](const Call &call) { return call.method == method; });
    if (found == m_calls.crend()) {
        return std::nullopt;
    }
    return *found;
}

void FakePlayerEngine::clearCalls()
{
    m_calls.clear();
}

void FakePlayerEngine::emitPosition(double seconds)
{
    emit positionChanged(seconds);
}

void FakePlayerEngine::emitDuration(double seconds)
{
    emit durationChanged(seconds);
}

void FakePlayerEngine::emitPaused(bool paused)
{
    emit pausedChanged(paused);
}

void FakePlayerEngine::emitFileLoaded()
{
    emit fileLoaded();
}

void FakePlayerEngine::emitEof()
{
    emit endOfFile(EndReason::Eof, {});
}

void FakePlayerEngine::emitStopped()
{
    emit endOfFile(EndReason::Stopped, {});
}

void FakePlayerEngine::emitError(const QString &error)
{
    emit endOfFile(EndReason::Error, error);
}

void FakePlayerEngine::setTracks(const QList<TrackInfo> &tracks)
{
    m_tracks = tracks;
    emit tracksChanged(m_tracks);
}

QList<TrackInfo> FakePlayerEngine::tracks() const
{
    return m_tracks;
}

void FakePlayerEngine::setDiagnostics(const PlaybackDiagnostics &diagnostics)
{
    m_diagnostics = diagnostics;
    emit diagnosticsChanged(m_diagnostics);
}

PlaybackDiagnostics FakePlayerEngine::diagnostics() const
{
    return m_diagnostics;
}

void FakePlayerEngine::record(const QString &method, const QVariantList &args)
{
    m_calls.append({.method = method, .args = args});
}

QVariantList FakePlayerEngine::lastCallArgs(const QString &method) const
{
    const auto call = lastCall(method);
    return call ? call->args : QVariantList{};
}

void FakePlayerEngine::setDiagnosticsValues(const QVariantMap &values)
{
    PlaybackDiagnostics next = m_diagnostics;
    const QMetaObject &meta = PlaybackDiagnostics::staticMetaObject;
    for (auto it = values.cbegin(); it != values.cend(); ++it) {
        const int index = meta.indexOfProperty(it.key().toLatin1().constData());
        Q_ASSERT_X(index >= 0, "FakePlayerEngine::setDiagnosticsValues", qPrintable(it.key()));
        if (index >= 0) {
            meta.property(index).writeOnGadget(&next, it.value());
        }
    }
    setDiagnostics(next);
}

void FakePlayerEngine::setSubtitleInsets(double /*bottom*/, double /*side*/)
{
    // Follows the layout, not a request of the user: not recorded.
}

void FakePlayerEngine::setTrackList(const QVariantList &tracks)
{
    QList<TrackInfo> list;
    for (const QVariant &entry : tracks) {
        const QVariantMap map = entry.toMap();
        TrackInfo track;
        track.id = map.value(QStringLiteral("id")).toInt();
        track.type = map.value(QStringLiteral("type")).toString() == QLatin1String("audio") ? TrackInfo::Audio
                                                                                            : TrackInfo::Subtitle;
        track.lang = map.value(QStringLiteral("lang")).toString();
        track.title = map.value(QStringLiteral("title")).toString();
        track.codec = map.value(QStringLiteral("codec")).toString();
        track.channels = map.value(QStringLiteral("channels")).toInt();
        track.external = map.value(QStringLiteral("external")).toBool();
        track.externalPath = map.value(QStringLiteral("externalPath")).toString();
        track.selected = map.value(QStringLiteral("selected")).toBool();
        list.append(track);
    }
    setTracks(list);
}

void FakePlayerEngine::setSubtitleLanguages(const QStringList &languages)
{
    record(QStringLiteral("setSubtitleLanguages"), {languages});
}

void FakePlayerEngine::emitSubtitleFailed(const QString &path)
{
    emit externalSubtitleFailed(path);
}
