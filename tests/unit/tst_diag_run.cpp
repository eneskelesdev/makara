// SPDX-License-Identifier: GPL-3.0-or-later
// T-005: --diag-run (DiagRun) with FakePlayerEngine and shortened timers.
#include "DiagRun.h"
#include "FakePlayerEngine.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QtTest>

using namespace std::chrono_literals;

namespace {

QJsonObject parse(const QByteArray &json)
{
    QJsonParseError error{};
    const QJsonDocument document = QJsonDocument::fromJson(json, &error);
    if (error.error != QJsonParseError::NoError || !document.isObject()) {
        qWarning() << "invalid JSON:" << json << error.errorString();
        return {};
    }
    return document.object();
}

} // namespace

class TestDiagRun : public QObject
{
    Q_OBJECT

private slots:
    void jsonHasEveryField()
    {
        PlaybackDiagnostics d;
        d.hwdecRequested = QStringLiteral("auto-safe");
        d.hwdecCurrent = QStringLiteral("vaapi");
        d.hwdecInterop = QStringLiteral("vaapi");
        d.glRenderer = QStringLiteral("Mesa Intel(R) UHD Graphics (CML GT2)");
        d.glVendor = QStringLiteral("Intel");
        d.videoCodec = QStringLiteral("HEVC (High Efficiency Video Coding)");
        d.width = 3840;
        d.height = 2160;
        d.fps = 23.976;
        d.droppedFrames = 3;
        d.decoderDroppedFrames = 1;
        d.firstFrameMs = 412;

        const QByteArray json = DiagRun::toJson(d, QStringLiteral("wayland"), 59.9, QStringLiteral("timer"));
        QVERIFY2(!json.contains('\n'), "must be a single line");
        const QJsonObject o = parse(json);
        QCOMPARE(o.value(u"hwdecRequested").toString(), QStringLiteral("auto-safe"));
        QCOMPARE(o.value(u"hwdecCurrent").toString(), QStringLiteral("vaapi"));
        QCOMPARE(o.value(u"interop").toString(), QStringLiteral("vaapi"));
        QCOMPARE(o.value(u"glRenderer").toString(), d.glRenderer);
        QCOMPARE(o.value(u"glVendor").toString(), QStringLiteral("Intel"));
        QCOMPARE(o.value(u"codec").toString(), d.videoCodec);
        QCOMPARE(o.value(u"width").toInt(), 3840);
        QCOMPARE(o.value(u"height").toInt(), 2160);
        QCOMPARE(o.value(u"fps").toDouble(), 23.976);
        QCOMPARE(o.value(u"droppedFrames").toInteger(), 3);
        QCOMPARE(o.value(u"decoderDroppedFrames").toInteger(), 1);
        QCOMPARE(o.value(u"firstFrameMs").toInteger(), 412);
        QCOMPARE(o.value(u"platform").toString(), QStringLiteral("wayland"));
        QCOMPARE(o.value(u"position").toDouble(), 59.9);
        QCOMPARE(o.value(u"end").toString(), QStringLiteral("timer"));
        QCOMPARE(o.value(u"error").toString(), QString());
    }

    // Plays for N (here 100 ms) after fileLoaded, then reports the engine's diagnostics and asks for exit code 0.
    void finishesAfterThePlayTime()
    {
        FakePlayerEngine engine;
        engine.setDiagnosticsValues({{QStringLiteral("hwdecRequested"), QStringLiteral("auto-safe")}});
        DiagRun run(100ms, QStringLiteral("wayland"));
        QSignalSpy spy(&run, &DiagRun::finished);
        run.attach(&engine);

        QTest::qWait(150);
        QCOMPARE(spy.count(), 0); // the clock starts at fileLoaded

        engine.emitFileLoaded();
        engine.setDiagnosticsValues(
            {{QStringLiteral("hwdecCurrent"), QStringLiteral("nvdec")}, {QStringLiteral("firstFrameMs"), 250}});
        engine.emitPosition(0.09);
        QTRY_COMPARE_WITH_TIMEOUT(spy.count(), 1, 1000);
        QCOMPARE(spy.constFirst().at(0).toInt(), 0);
        const QJsonObject o = parse(spy.constFirst().at(1).toByteArray());
        QCOMPARE(o.value(u"hwdecRequested").toString(), QStringLiteral("auto-safe"));
        QCOMPARE(o.value(u"hwdecCurrent").toString(), QStringLiteral("nvdec"));
        QCOMPARE(o.value(u"firstFrameMs").toInteger(), 250);
        QCOMPARE(o.value(u"position").toDouble(), 0.09);
        QCOMPARE(o.value(u"end").toString(), QStringLiteral("timer"));

        // Only once.
        engine.emitEof();
        QTest::qWait(150);
        QCOMPARE(spy.count(), 1);
    }

    // mpv clears the stream properties at the end of the file: the report keeps what was seen while playing.
    void reportKeepsValuesSeenWhilePlaying()
    {
        FakePlayerEngine engine;
        DiagRun run(10s, QStringLiteral("wayland"));
        QSignalSpy spy(&run, &DiagRun::finished);
        run.attach(&engine);
        engine.emitFileLoaded();
        engine.setDiagnosticsValues({{QStringLiteral("hwdecCurrent"), QStringLiteral("nvdec")},
                                     {QStringLiteral("videoCodec"), QStringLiteral("hevc")},
                                     {QStringLiteral("width"), 3840},
                                     {QStringLiteral("height"), 2160},
                                     {QStringLiteral("fps"), 24.0},
                                     {QStringLiteral("droppedFrames"), 7},
                                     {QStringLiteral("firstFrameMs"), 300}});
        engine.setDiagnosticsValues({{QStringLiteral("hwdecCurrent"), QString()},
                                     {QStringLiteral("videoCodec"), QString()},
                                     {QStringLiteral("width"), 0},
                                     {QStringLiteral("height"), 0},
                                     {QStringLiteral("fps"), 0.0},
                                     {QStringLiteral("droppedFrames"), 0},
                                     {QStringLiteral("firstFrameMs"), -1}});
        engine.emitEof();
        QCOMPARE(spy.count(), 1);
        const QJsonObject o = parse(spy.constFirst().at(1).toByteArray());
        QCOMPARE(o.value(u"hwdecCurrent").toString(), QStringLiteral("nvdec"));
        QCOMPARE(o.value(u"codec").toString(), QStringLiteral("hevc"));
        QCOMPARE(o.value(u"width").toInt(), 3840);
        QCOMPARE(o.value(u"height").toInt(), 2160);
        QCOMPARE(o.value(u"fps").toDouble(), 24.0);
        QCOMPARE(o.value(u"droppedFrames").toInteger(), 7);
        QCOMPARE(o.value(u"firstFrameMs").toInteger(), 300);
    }

    void endOfFileFinishesEarlyWithZero()
    {
        FakePlayerEngine engine;
        DiagRun run(10s, QStringLiteral("xcb"));
        QSignalSpy spy(&run, &DiagRun::finished);
        run.attach(&engine);
        engine.emitFileLoaded();
        engine.emitStopped(); // not an end of the run
        QCOMPARE(spy.count(), 0);
        engine.emitEof();
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.constFirst().at(0).toInt(), 0);
        QCOMPARE(parse(spy.constFirst().at(1).toByteArray()).value(u"end").toString(), QStringLiteral("eof"));
    }

    void playbackErrorFinishesWithOne()
    {
        FakePlayerEngine engine;
        DiagRun run(10s, QStringLiteral("wayland"));
        QSignalSpy spy(&run, &DiagRun::finished);
        run.attach(&engine);
        engine.emitError(QStringLiteral("unrecognized file format"));
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.constFirst().at(0).toInt(), 1);
        const QJsonObject o = parse(spy.constFirst().at(1).toByteArray());
        QCOMPARE(o.value(u"end").toString(), QStringLiteral("error"));
        QCOMPARE(o.value(u"error").toString(), QStringLiteral("unrecognized file format"));
    }

    void notLoadedInTimeFinishesWithOne()
    {
        DiagRun run(10s, QStringLiteral("wayland"), nullptr, 100ms);
        QSignalSpy spy(&run, &DiagRun::finished);
        QTRY_COMPARE_WITH_TIMEOUT(spy.count(), 1, 1000); // no engine attached at all
        QCOMPARE(spy.constFirst().at(0).toInt(), 1);
        QCOMPARE(parse(spy.constFirst().at(1).toByteArray()).value(u"end").toString(), QStringLiteral("timeout"));
    }

    void secondEngineIsIgnored()
    {
        FakePlayerEngine first;
        FakePlayerEngine second;
        DiagRun run(10s, QStringLiteral("wayland"));
        QSignalSpy spy(&run, &DiagRun::finished);
        run.attach(&first);
        run.attach(&second);
        second.emitEof();
        QCOMPARE(spy.count(), 0);
        first.emitEof();
        QCOMPARE(spy.count(), 1);
    }
};

QTEST_GUILESS_MAIN(TestDiagRun)
#include "tst_diag_run.moc"
