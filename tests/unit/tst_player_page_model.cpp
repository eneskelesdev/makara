// SPDX-License-Identifier: GPL-3.0-or-later
// T-005: spike player page view-model (PlayerPageModel) and the Launch singleton (LaunchContext), with
// FakePlayerEngine.
#include "FakePlayerEngine.h"
#include "ui/LaunchContext.h"
#include "ui/PlayerPageModel.h"

#include <QGuiApplication>
#include <QSignalSpy>
#include <QtTest>

class TestPlayerPageModel : public QObject
{
    Q_OBJECT

private slots:
    // The file is loaded once both engine and path are known, from the event loop (observers connect first).
    void loadsQueuedOnceEngineAndPathAreSet()
    {
        FakePlayerEngine engine;
        PlayerPageModel model;
        model.setFilePath(QStringLiteral("/x/film.mkv"));
        QCoreApplication::processEvents();
        QVERIFY(engine.calls().isEmpty());

        model.setEngine(&engine);
        QVERIFY2(engine.calls().isEmpty(), "load must not be synchronous");
        QTRY_COMPARE(engine.callNames(), QStringList{QStringLiteral("load")});
        QCOMPARE(engine.lastCall(QStringLiteral("load"))->args, (QVariantList{QStringLiteral("/x/film.mkv"), 0.0}));

        // A different file reloads; the same one does not.
        model.setFilePath(QStringLiteral("/x/film.mkv"));
        QCoreApplication::processEvents();
        QCOMPARE(engine.calls().size(), 1);
        model.setFilePath(QStringLiteral("/x/other.mkv"));
        QTRY_COMPARE(engine.calls().size(), 2);
        QCOMPARE(engine.lastCall(QStringLiteral("load"))->args.constFirst().toString(), QStringLiteral("/x/other.mkv"));
    }

    void reportsPositionAndDurationAfterFileLoaded()
    {
        FakePlayerEngine engine;
        PlayerPageModel model;
        model.setEngine(&engine);
        model.setFilePath(QStringLiteral("/x/film.mkv"));
        QTRY_COMPARE(engine.calls().size(), 1);

        // Late signals of the previous file (PlayerEngine::load note) are not shown before fileLoaded.
        engine.emitPosition(42.0);
        engine.emitDuration(600.0);
        QCOMPARE(model.position(), 0.0);
        QCOMPARE(model.duration(), 0.0);
        QVERIFY(!model.loaded());

        QSignalSpy loadedSpy(&model, &PlayerPageModel::loadedChanged);
        engine.emitDuration(120.0); // the new file's duration may come before fileLoaded
        engine.emitFileLoaded();
        QCOMPARE(loadedSpy.count(), 1);
        QVERIFY(model.loaded());
        QCOMPARE(model.duration(), 120.0);
        QCOMPARE(model.position(), 0.0);

        QSignalSpy positionSpy(&model, &PlayerPageModel::positionChanged);
        engine.emitPosition(12.5);
        QCOMPARE(model.position(), 12.5);
        QCOMPARE(positionSpy.count(), 1);
    }

    void togglePauseAndSeek()
    {
        FakePlayerEngine engine;
        PlayerPageModel model;
        model.setEngine(&engine);
        model.setFilePath(QStringLiteral("/x/film.mkv"));
        QTRY_COMPARE(engine.calls().size(), 1);

        // Nothing to control before the file is loaded.
        model.togglePause();
        model.seekToFraction(0.5);
        QCOMPARE(engine.calls().size(), 1);

        engine.emitDuration(200.0);
        engine.emitFileLoaded();
        model.togglePause();
        QCOMPARE(engine.lastCall(QStringLiteral("setPaused"))->args, QVariantList{true});
        engine.emitPaused(true);
        QVERIFY(model.paused());
        model.togglePause();
        QCOMPARE(engine.lastCall(QStringLiteral("setPaused"))->args, QVariantList{false});

        model.seekToFraction(0.25);
        QCOMPARE(engine.lastCall(QStringLiteral("seek"))->args,
                 (QVariantList{50.0, QVariant::fromValue(PlayerEngine::SeekMode::Absolute)}));
        model.seekToFraction(1.7); // clamped
        QCOMPARE(engine.lastCall(QStringLiteral("seek"))->args.constFirst().toDouble(), 200.0);
        model.seekToFraction(-1.0);
        QCOMPARE(engine.lastCall(QStringLiteral("seek"))->args.constFirst().toDouble(), 0.0);
        model.seekBy(-5.0);
        QCOMPARE(engine.lastCall(QStringLiteral("seek"))->args,
                 (QVariantList{-5.0, QVariant::fromValue(PlayerEngine::SeekMode::Relative)}));
    }

    // US-010: an error end shows the "can't be played" view; Stopped (replaced file) and Eof do not.
    void errorEndFails()
    {
        FakePlayerEngine engine;
        PlayerPageModel model;
        model.setEngine(&engine);
        model.setFilePath(QStringLiteral("/x/broken.mkv"));
        QTRY_COMPARE(engine.calls().size(), 1);

        engine.emitStopped();
        QVERIFY(!model.failed());

        QSignalSpy failedSpy(&model, &PlayerPageModel::failedChanged);
        engine.emitError(QStringLiteral("unrecognized file format"));
        QCOMPARE(failedSpy.count(), 1);
        QVERIFY(model.failed());
        QCOMPARE(model.errorText(), QStringLiteral("unrecognized file format"));

        // No controls on a failed file.
        engine.clearCalls();
        model.togglePause();
        model.seekToFraction(0.5);
        QVERIFY(engine.calls().isEmpty());

        // Opening another file clears the error.
        model.setFilePath(QStringLiteral("/x/film.mkv"));
        QVERIFY(!model.failed());
        QCOMPARE(failedSpy.count(), 2);
    }

    void errorAfterPlaybackStartedFails()
    {
        FakePlayerEngine engine;
        PlayerPageModel model;
        model.setEngine(&engine);
        model.setFilePath(QStringLiteral("/x/truncated.mkv"));
        QTRY_COMPARE(engine.calls().size(), 1);
        engine.emitDuration(5.0);
        engine.emitFileLoaded();
        engine.emitPosition(2.0);
        engine.emitError(QStringLiteral("file ended at 2.0 s of 5.0 s (truncated?)"));
        QVERIFY(model.failed());
        QVERIFY(!model.loaded());

        engine.emitEof();
        QVERIFY(model.failed());
    }

    void eofKeepsThePage()
    {
        FakePlayerEngine engine;
        PlayerPageModel model;
        model.setEngine(&engine);
        model.setFilePath(QStringLiteral("/x/film.mkv"));
        QTRY_COMPARE(engine.calls().size(), 1);
        engine.emitFileLoaded();
        engine.emitEof();
        QVERIFY(!model.failed());
    }

    // The panel starts from the engine's current diagnostics (hwdecRequested is set before anyone connects).
    void diagnosticsFollowTheEngine()
    {
        FakePlayerEngine engine;
        PlaybackDiagnostics initial;
        initial.hwdecRequested = QStringLiteral("auto-safe");
        engine.setDiagnostics(initial);

        PlayerPageModel model;
        QSignalSpy spy(&model, &PlayerPageModel::diagnosticsChanged);
        model.setEngine(&engine);
        QCOMPARE(model.diagnostics().hwdecRequested, QStringLiteral("auto-safe"));
        QCOMPARE(spy.count(), 1);

        engine.setDiagnosticsValues({{QStringLiteral("hwdecCurrent"), QStringLiteral("vaapi")},
                                     {QStringLiteral("width"), 3840},
                                     {QStringLiteral("firstFrameMs"), 321}});
        QCOMPARE(model.diagnostics().hwdecCurrent, QStringLiteral("vaapi"));
        QCOMPARE(model.diagnostics().width, 3840);
        QCOMPARE(model.diagnostics().firstFrameMs, 321);
        QCOMPARE(model.diagnostics().hwdecRequested, QStringLiteral("auto-safe"));
        QCOMPARE(spy.count(), 2);

        model.setEngine(nullptr);
        QCOMPARE(model.diagnostics(), PlaybackDiagnostics{});
    }

    void platformIsTheQpaPlatform() { QCOMPARE(PlayerPageModel::platform(), QGuiApplication::platformName()); }

    void engineDestroyedIsForgotten()
    {
        PlayerPageModel model;
        {
            FakePlayerEngine engine;
            model.setEngine(&engine);
            model.setFilePath(QStringLiteral("/x/film.mkv"));
        }
        QCoreApplication::processEvents(); // the queued load finds no engine
        QCOMPARE(model.engine(), nullptr);
        model.togglePause();
    }

    // ---------------------------------------------------------------- LaunchContext (`Launch`)
    void launchContextCarriesTheInitialFileAndAttachesPlayers()
    {
        QVERIFY(LaunchContext::current() == nullptr);
        {
            LaunchContext launch(QStringLiteral("/x/film.mkv"));
            LaunchContext::setCurrent(&launch);
            QCOMPARE(LaunchContext::current(), &launch);
            QCOMPARE(launch.initialFile(), QStringLiteral("/x/film.mkv"));

            QSignalSpy spy(&launch, &LaunchContext::playerAttached);
            FakePlayerEngine engine;
            launch.attachPlayer(&engine);
            launch.attachPlayer(nullptr);
            QCOMPARE(spy.count(), 1);
            QCOMPARE(spy.constFirst().constFirst().value<PlayerEngine *>(), &engine);
        }
        QVERIFY2(LaunchContext::current() == nullptr, "the destroyed context must unregister");
    }

    void localFileFromUrl()
    {
        QCOMPARE(LaunchContext::localFile(QUrl(QStringLiteral("file:///home/u/Filmler/Kış%20Uykusu.mkv"))),
                 QStringLiteral("/home/u/Filmler/Kış Uykusu.mkv"));
        QCOMPARE(LaunchContext::localFile(QUrl(QStringLiteral("https://example.org/a.mkv"))), QString());
        QCOMPARE(LaunchContext::localFile(QUrl()), QString());
    }
};

QTEST_MAIN(TestPlayerPageModel)
#include "tst_player_page_model.moc"
