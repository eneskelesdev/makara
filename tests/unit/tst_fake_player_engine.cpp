// SPDX-License-Identifier: GPL-3.0-or-later
// T-004: FakePlayerEngine records every PlayerEngine call and emits signals only when the test asks.
#include "FakePlayerEngine.h"

#include <QSignalSpy>
#include <QtTest>

using Call = FakePlayerEngine::Call;

class TestFakePlayerEngine : public QObject
{
    Q_OBJECT

private slots:
    void recordsEveryCallWithArguments()
    {
        FakePlayerEngine engine;
        PlayerEngine &api = engine; // through the interface, as production code uses it
        api.load(QStringLiteral("/media/a.mkv"), 12.5);
        api.setPaused(true);
        api.seek(30.0);
        api.seek(-5.0, PlayerEngine::SeekMode::Relative);
        api.setSpeed(1.25);
        api.setVolume(80);
        api.setMuted(true);
        api.setAbLoop(2.0, std::nullopt);
        api.setSubDelay(-0.3);
        api.selectAudioTrack(2);
        api.selectSubtitleTrack(0);
        api.addExternalSubtitle(QStringLiteral("/tmp/x.srt"), true);
        api.stop();

        const QList<Call> expected{
            {QStringLiteral("load"), {QStringLiteral("/media/a.mkv"), 12.5}},
            {QStringLiteral("setPaused"), {true}},
            {QStringLiteral("seek"), {30.0, QVariant::fromValue(PlayerEngine::SeekMode::Absolute)}},
            {QStringLiteral("seek"), {-5.0, QVariant::fromValue(PlayerEngine::SeekMode::Relative)}},
            {QStringLiteral("setSpeed"), {1.25}},
            {QStringLiteral("setVolume"), {80}},
            {QStringLiteral("setMuted"), {true}},
            {QStringLiteral("setAbLoop"), {2.0, QVariant()}},
            {QStringLiteral("setSubDelay"), {-0.3}},
            {QStringLiteral("selectAudioTrack"), {2}},
            {QStringLiteral("selectSubtitleTrack"), {0}},
            {QStringLiteral("addExternalSubtitle"), {QStringLiteral("/tmp/x.srt"), true}},
            {QStringLiteral("stop"), {}},
        };
        QCOMPARE(engine.calls(), expected);
        QCOMPARE(engine.callNames().size(), expected.size());
        QCOMPARE(engine.callNames().first(), QStringLiteral("load"));
    }

    void lastCallAndClear()
    {
        FakePlayerEngine engine;
        QVERIFY(!engine.lastCall(QStringLiteral("setSpeed")).has_value());
        engine.setSpeed(1.5);
        engine.setVolume(10);
        engine.setSpeed(2.0);
        const auto last = engine.lastCall(QStringLiteral("setSpeed"));
        QVERIFY(last.has_value());
        QCOMPARE(last->args, QVariantList{2.0}); // NOLINT(bugprone-unchecked-optional-access): checked above
        engine.clearCalls();
        QVERIFY(engine.calls().isEmpty());
        QVERIFY(!engine.lastCall(QStringLiteral("setSpeed")).has_value());
    }

    void requestsDoNotEmitSignals()
    {
        FakePlayerEngine engine;
        QSignalSpy paused(&engine, &PlayerEngine::pausedChanged);
        QSignalSpy loaded(&engine, &PlayerEngine::fileLoaded);
        engine.load(QStringLiteral("/a.mkv"), 0);
        engine.setPaused(true);
        QCOMPARE(paused.count(), 0);
        QCOMPARE(loaded.count(), 0);
    }

    void emitsSignalsOnRequest()
    {
        FakePlayerEngine engine;
        QSignalSpy position(&engine, &PlayerEngine::positionChanged);
        QSignalSpy duration(&engine, &PlayerEngine::durationChanged);
        QSignalSpy paused(&engine, &PlayerEngine::pausedChanged);
        QSignalSpy loaded(&engine, &PlayerEngine::fileLoaded);
        QSignalSpy ended(&engine, &PlayerEngine::endOfFile);

        engine.emitPosition(4.5);
        engine.emitDuration(600.0);
        engine.emitPaused(true);
        engine.emitFileLoaded();
        engine.emitEof();
        engine.emitStopped();
        engine.emitError(QStringLiteral("unrecognized file format"));

        QCOMPARE(position.count(), 1);
        QCOMPARE(position.first().first().toDouble(), 4.5);
        QCOMPARE(duration.first().first().toDouble(), 600.0);
        QCOMPARE(paused.first().first().toBool(), true);
        QCOMPARE(loaded.count(), 1);
        QCOMPARE(ended.count(), 3);
        QCOMPARE(ended.at(0).at(0).value<PlayerEngine::EndReason>(), PlayerEngine::EndReason::Eof);
        QVERIFY(ended.at(0).at(1).toString().isEmpty());
        QCOMPARE(ended.at(1).at(0).value<PlayerEngine::EndReason>(), PlayerEngine::EndReason::Stopped);
        QCOMPARE(ended.at(2).at(0).value<PlayerEngine::EndReason>(), PlayerEngine::EndReason::Error);
        QCOMPARE(ended.at(2).at(1).toString(), QStringLiteral("unrecognized file format"));
    }

    void setTracksStoresAndEmits()
    {
        FakePlayerEngine engine;
        QSignalSpy spy(&engine, &PlayerEngine::tracksChanged);
        const QList<TrackInfo> tracks{
            {.id = 1, .type = TrackInfo::Audio, .lang = QStringLiteral("tur")},
            {.id = 1, .type = TrackInfo::Subtitle, .lang = QStringLiteral("eng")},
        };
        engine.setTracks(tracks);
        QCOMPARE(engine.tracks(), tracks);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.first().first().value<QList<TrackInfo>>(), tracks);
    }

    void setDiagnosticsStoresAndEmits()
    {
        FakePlayerEngine engine;
        QSignalSpy spy(&engine, &PlayerEngine::diagnosticsChanged);
        PlaybackDiagnostics diagnostics;
        diagnostics.hwdecCurrent = QStringLiteral("vaapi");
        diagnostics.width = 3840;
        diagnostics.height = 2160;
        engine.setDiagnostics(diagnostics);
        QCOMPARE(engine.diagnostics(), diagnostics);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.first().first().value<PlaybackDiagnostics>(), diagnostics);
    }
};

QTEST_GUILESS_MAIN(TestFakePlayerEngine)
#include "tst_fake_player_engine.moc"
