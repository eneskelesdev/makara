// SPDX-License-Identifier: GPL-3.0-or-later
// T-004: MpvEngine against real libmpv without a screen (vo=null, ao=null). The controller runs on its own thread
// exactly as inside MpvAbstractItem; only the render context is missing. Covers US-009 (load, duration, tracks, seek,
// EOF), US-010 (unplayable files end with EndReason::Error, no crash) and the ADR-002 startup options.
#include "MediaFixtures.h"
#include "player/MpvEngine.h"

#include <MpvController>

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QSet>
#include <QSignalSpy>
#include <QThread>
#include <QtTest>

#include <memory>

#include <mpv/client.h>

namespace {

// mpv reports some yes/no choices as flags (keep-open "no" reads back as false): compare them as yes/no.
QString normalized(const QString &value)
{
    if (value == QLatin1String("true")) {
        return QStringLiteral("yes");
    }
    if (value == QLatin1String("false")) {
        return QStringLiteral("no");
    }
    return value;
}

using EndReason = PlayerEngine::EndReason;

// MpvController on a worker thread (as MpvAbstractItem sets it up) + an MpvEngine bound to it.
class HeadlessMpv
{
public:
    HeadlessMpv()
    {
        m_controller = new MpvController;
        m_controller->moveToThread(&m_thread);
        m_thread.start();
        QMetaObject::invokeMethod(m_controller, &MpvController::init, Qt::BlockingQueuedConnection);
        m_engine = std::make_unique<MpvEngine>(m_controller);

        auto options = MpvEngine::startupOptions(QStringLiteral("no"));
        options.append({QStringLiteral("vo"), QStringLiteral("null")});
        options.append({QStringLiteral("ao"), QStringLiteral("null")});
        m_optionsApplied = m_engine->applyOptions(options);
    }

    // Same teardown order as ~MpvAbstractItem (MpvQt 1.1): engine first (it holds a libmpv client of the core), stop
    // the controller's wakeups, stop its thread, then terminate the core.
    ~HeadlessMpv()
    {
        m_engine.reset();
        mpv_handle *mpv = m_controller->mpv();
        mpv_set_wakeup_callback(mpv, nullptr, nullptr);
        m_thread.quit();
        m_thread.wait();
        mpv_terminate_destroy(mpv);
        // MpvController has no out-of-line destructor in its public header (unique_ptr to a private class), so delete
        // it through QObject's virtual destructor. Its thread has finished.
        delete static_cast<QObject *>(m_controller);
    }

    HeadlessMpv(const HeadlessMpv &) = delete;
    HeadlessMpv &operator=(const HeadlessMpv &) = delete;

    [[nodiscard]] MpvEngine &engine() const { return *m_engine; }
    [[nodiscard]] bool optionsApplied() const { return m_optionsApplied; }

private:
    QThread m_thread;
    MpvController *m_controller = nullptr;
    std::unique_ptr<MpvEngine> m_engine;
    bool m_optionsApplied = false;
};

// Every signal of the engine, plus the threads they were emitted on.
struct Recorder
{
    explicit Recorder(MpvEngine &engine)
        : position(&engine, &PlayerEngine::positionChanged)
        , duration(&engine, &PlayerEngine::durationChanged)
        , paused(&engine, &PlayerEngine::pausedChanged)
        , tracks(&engine, &PlayerEngine::tracksChanged)
        , loaded(&engine, &PlayerEngine::fileLoaded)
        , ended(&engine, &PlayerEngine::endOfFile)
        , diagnostics(&engine, &PlayerEngine::diagnosticsChanged)
    {
        const auto note = [this] { threads.insert(QThread::currentThread()); };
        QObject::connect(&engine, &PlayerEngine::positionChanged, &engine, note);
        QObject::connect(&engine, &PlayerEngine::durationChanged, &engine, note);
        QObject::connect(&engine, &PlayerEngine::pausedChanged, &engine, note);
        QObject::connect(&engine, &PlayerEngine::tracksChanged, &engine, note);
        QObject::connect(&engine, &PlayerEngine::fileLoaded, &engine, note);
        QObject::connect(&engine, &PlayerEngine::endOfFile, &engine, note);
        QObject::connect(&engine, &PlayerEngine::diagnosticsChanged, &engine, note);
    }

    [[nodiscard]] QList<TrackInfo> lastTracks() const
    {
        return tracks.isEmpty() ? QList<TrackInfo>() : tracks.last().first().value<QList<TrackInfo>>();
    }

    // True once a position within [low, high] has been reported (from index `from` on).
    [[nodiscard]] bool positionReached(double low, double high, qsizetype from = 0) const
    {
        for (qsizetype i = from; i < position.size(); ++i) {
            const double value = position.at(i).first().toDouble();
            if (value >= low && value <= high) {
                return true;
            }
        }
        return false;
    }

    QSignalSpy position;
    QSignalSpy duration;
    QSignalSpy paused;
    QSignalSpy tracks;
    QSignalSpy loaded;
    QSignalSpy ended;
    QSignalSpy diagnostics;
    QSet<QThread *> threads;
};

QString fixture(const char *name)
{
    return MediaFixtures::path(QString::fromLatin1(name));
}

const char *const kBasic = "basic_h264_2audio_sub.mkv";

} // namespace

class TestMpvEngineHeadless : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        MAKARA_REQUIRE_MEDIA_FIXTURES();
        qunsetenv("MAKARA_HWDEC");
    }

    void startupOptionsAreApplied()
    {
        HeadlessMpv mpv;
        QVERIFY(mpv.optionsApplied());
        const MpvEngine &engine = mpv.engine();
        const QList<std::pair<QString, QString>> expected{
            {QStringLiteral("hwdec"), QStringLiteral("no")},
            {QStringLiteral("keep-open"), QStringLiteral("no")},
            {QStringLiteral("audio-pitch-correction"), QStringLiteral("true")},
            {QStringLiteral("sub-auto"), QStringLiteral("exact")},
            {QStringLiteral("sub-codepage"), QStringLiteral("cp1254")},
            {QStringLiteral("subs-fallback"), QStringLiteral("no")},
            {QStringLiteral("input-default-bindings"), QStringLiteral("false")},
            {QStringLiteral("osc"), QStringLiteral("false")},
            {QStringLiteral("ytdl"), QStringLiteral("false")},
            {QStringLiteral("load-scripts"), QStringLiteral("false")},
            {QStringLiteral("vo"), QStringLiteral("null")},
            {QStringLiteral("ao"), QStringLiteral("null")},
        };
        for (const auto &[name, value] : expected) {
            QVariant actual = engine.property(name);
            if (actual.typeId() == QMetaType::QVariantList) { // string lists (hwdec), object lists (vo: [{name}])
                QStringList names;
                for (const QVariant &entry : actual.toList()) {
                    names.append(entry.typeId() == QMetaType::QVariantMap
                                     ? entry.toMap().value(QStringLiteral("name")).toString()
                                     : entry.toString());
                }
                actual = names.join(u',');
            }
            QVERIFY2(normalized(actual.toString()) == normalized(value),
                     qPrintable(QStringLiteral("%1 = %2, expected %3").arg(name, actual.toString(), value)));
        }
        QCOMPARE(engine.diagnostics().hwdecRequested, QStringLiteral("no"));
    }

    void loadReportsDurationAndTracks()
    {
        HeadlessMpv mpv;
        Recorder record(mpv.engine());
        QElapsedTimer timer;
        timer.start();
        mpv.engine().load(fixture(kBasic), 0);

        QTRY_VERIFY_WITH_TIMEOUT(record.loaded.count() > 0, 3000);
        QVERIFY2(timer.elapsed() <= 3000, qPrintable(QString::number(timer.elapsed())));
        QTRY_VERIFY_WITH_TIMEOUT(!record.duration.isEmpty(), 3000);
        const double duration = record.duration.last().first().toDouble();
        QVERIFY2(qAbs(duration - 10.0) <= 0.1, qPrintable(QString::number(duration)));

        QTRY_COMPARE_WITH_TIMEOUT(record.lastTracks().size(), 4, 3000);
        const QList<TrackInfo> tracks = record.lastTracks();
        QStringList audio;
        QStringList subtitles;
        for (const TrackInfo &track : tracks) {
            (track.type == TrackInfo::Audio ? audio : subtitles).append(track.lang);
        }
        QCOMPARE(audio, (QStringList{QStringLiteral("tur"), QStringLiteral("eng")}));
        QCOMPARE(subtitles, (QStringList{QStringLiteral("tur"), QStringLiteral("eng")}));
        QCOMPARE(tracks.at(0).title, QStringLiteral("Türkçe"));
        QVERIFY(tracks.at(0).channels > 0);
        QVERIFY(!tracks.at(0).codec.isEmpty());
    }

    void diagnosticsDescribeTheStream()
    {
        HeadlessMpv mpv;
        Recorder record(mpv.engine());
        mpv.engine().load(fixture(kBasic), 0);
        QTRY_VERIFY_WITH_TIMEOUT(record.loaded.count() > 0, 3000);

        QTRY_COMPARE_WITH_TIMEOUT(mpv.engine().diagnostics().width, 320, 3000);
        QTRY_COMPARE_WITH_TIMEOUT(mpv.engine().diagnostics().height, 240, 3000);
        QTRY_VERIFY_WITH_TIMEOUT(qAbs(mpv.engine().diagnostics().fps - 24.0) < 0.5, 3000);
        // `video-codec` is the decoder's description, e.g. "H.264 / AVC / MPEG-4 AVC / MPEG-4 part 10".
        QTRY_VERIFY_WITH_TIMEOUT(mpv.engine().diagnostics().videoCodec.contains(QLatin1String("H.264")), 3000);
        QTRY_COMPARE_WITH_TIMEOUT(mpv.engine().diagnostics().hwdecCurrent, QStringLiteral("no"), 3000);
        const PlaybackDiagnostics diagnostics = mpv.engine().diagnostics();
        QCOMPARE(diagnostics.hwdecRequested, QStringLiteral("no"));
        QVERIFY(diagnostics.droppedFrames >= 0);
        QVERIFY(!record.diagnostics.isEmpty());
        QCOMPARE(record.diagnostics.last().first().value<PlaybackDiagnostics>(), diagnostics);
    }

    // T-005: firstFrameMs = load() -> first video reconfig; reset by the next load().
    void firstFrameIsMeasuredPerLoad()
    {
        HeadlessMpv mpv;
        Recorder record(mpv.engine());
        QCOMPARE(mpv.engine().diagnostics().firstFrameMs, -1);
        mpv.engine().load(fixture(kBasic), 0);
        QTRY_VERIFY_WITH_TIMEOUT(mpv.engine().diagnostics().firstFrameMs >= 0, 3000);
        QVERIFY(mpv.engine().diagnostics().firstFrameMs < 3000);

        mpv.engine().load(fixture(kBasic), 0);
        QCOMPARE(mpv.engine().diagnostics().firstFrameMs, -1);
        QTRY_VERIFY_WITH_TIMEOUT(mpv.engine().diagnostics().firstFrameMs >= 0, 3000);
    }

    void seekMovesThePosition()
    {
        HeadlessMpv mpv;
        Recorder record(mpv.engine());
        mpv.engine().load(fixture(kBasic), 0);
        QTRY_VERIFY_WITH_TIMEOUT(record.loaded.count() > 0, 3000);
        mpv.engine().setPaused(true);
        QTRY_VERIFY_WITH_TIMEOUT(!record.paused.isEmpty() && record.paused.last().first().toBool(), 3000);

        const qsizetype before = record.position.size();
        mpv.engine().seek(5.0);
        QTRY_VERIFY_WITH_TIMEOUT(record.positionReached(4.5, 5.5, before), 3000);

        const qsizetype beforeRelative = record.position.size();
        mpv.engine().seek(-3.0, PlayerEngine::SeekMode::Relative);
        QTRY_VERIFY_WITH_TIMEOUT(record.positionReached(1.5, 2.5, beforeRelative), 3000);
    }

    void playsToEndOfFile()
    {
        HeadlessMpv mpv;
        Recorder record(mpv.engine());
        mpv.engine().load(fixture(kBasic), 8.5); // start position honoured; 1.5 s left
        QTRY_VERIFY_WITH_TIMEOUT(record.loaded.count() > 0, 3000);
        QTRY_VERIFY_WITH_TIMEOUT(!record.position.isEmpty(), 3000);
        QVERIFY2(record.position.first().first().toDouble() >= 8.0,
                 qPrintable(QString::number(record.position.first().first().toDouble())));

        QTRY_VERIFY_WITH_TIMEOUT(!record.ended.isEmpty(), 5000);
        QCOMPARE(record.ended.size(), 1);
        QCOMPARE(record.ended.first().at(0).value<EndReason>(), EndReason::Eof);
        QVERIFY(record.ended.first().at(1).toString().isEmpty());
    }

    void stopEndsWithStopped()
    {
        HeadlessMpv mpv;
        Recorder record(mpv.engine());
        mpv.engine().load(fixture(kBasic), 0);
        QTRY_VERIFY_WITH_TIMEOUT(record.loaded.count() > 0, 3000);
        mpv.engine().stop();
        QTRY_VERIFY_WITH_TIMEOUT(!record.ended.isEmpty(), 3000);
        QCOMPARE(record.ended.first().at(0).value<EndReason>(), EndReason::Stopped);
    }

    void unplayableFilesEndWithError_data()
    {
        QTest::addColumn<QString>("file");
        QTest::newRow("broken.mkv (valid header, truncated body)") << fixture("broken.mkv");
        QTest::newRow("empty.mkv (0 bytes)") << fixture("empty.mkv");
        QTest::newRow("not_video.mkv (text)") << fixture("not_video.mkv");
    }

    void unplayableFilesEndWithError()
    {
        QFETCH(QString, file);
        HeadlessMpv mpv;
        Recorder record(mpv.engine());
        QElapsedTimer timer;
        timer.start();
        mpv.engine().load(file, 0);

        QTRY_VERIFY_WITH_TIMEOUT(!record.ended.isEmpty(), 5000);
        QVERIFY2(timer.elapsed() <= 5000, qPrintable(QString::number(timer.elapsed())));
        QCOMPARE(record.ended.size(), 1);
        QCOMPARE(record.ended.first().at(0).value<EndReason>(), EndReason::Error);
        const QString error = record.ended.first().at(1).toString();
        QVERIFY2(!error.isEmpty(), "endOfFile(Error) carries mpv's error text");

        // The same engine still plays a good file afterwards (no crash, no stuck state).
        record.loaded.clear();
        mpv.engine().load(fixture(kBasic), 0);
        QTRY_VERIFY_WITH_TIMEOUT(record.loaded.count() > 0, 3000);
    }

    void settersReachMpvProperties()
    {
        HeadlessMpv mpv;
        Recorder record(mpv.engine());
        MpvEngine &engine = mpv.engine();
        engine.load(fixture(kBasic), 0);
        QTRY_VERIFY_WITH_TIMEOUT(record.loaded.count() > 0, 3000);

        engine.setSpeed(1.5);
        engine.setSubDelay(0.3);
        engine.setAbLoop(2.0, 4.0);
        engine.setVolume(42);
        engine.setMuted(true);
        engine.selectAudioTrack(2);
        engine.selectSubtitleTrack(2);

        QTRY_COMPARE_WITH_TIMEOUT(engine.property(QStringLiteral("speed")).toDouble(), 1.5, 2000);
        QTRY_VERIFY_WITH_TIMEOUT(qAbs(engine.property(QStringLiteral("sub-delay")).toDouble() - 0.3) < 1e-6, 2000);
        QTRY_COMPARE_WITH_TIMEOUT(engine.property(QStringLiteral("ab-loop-a")).toDouble(), 2.0, 2000);
        QTRY_COMPARE_WITH_TIMEOUT(engine.property(QStringLiteral("ab-loop-b")).toDouble(), 4.0, 2000);
        QTRY_COMPARE_WITH_TIMEOUT(engine.property(QStringLiteral("volume")).toDouble(), 42.0, 2000);
        QTRY_COMPARE_WITH_TIMEOUT(engine.property(QStringLiteral("mute")).toBool(), true, 2000);
        QTRY_COMPARE_WITH_TIMEOUT(engine.property(QStringLiteral("aid")).toInt(), 2, 2000);
        QTRY_COMPARE_WITH_TIMEOUT(engine.property(QStringLiteral("sid")).toInt(), 2, 2000);

        engine.setAbLoop(std::nullopt, std::nullopt);
        engine.selectSubtitleTrack(0);
        QTRY_COMPARE_WITH_TIMEOUT(engine.property(QStringLiteral("ab-loop-a")).toString(), QStringLiteral("no"), 2000);
        QTRY_COMPARE_WITH_TIMEOUT(engine.property(QStringLiteral("ab-loop-b")).toString(), QStringLiteral("no"), 2000);
        // "no" reads back as a false flag.
        QTRY_COMPARE_WITH_TIMEOUT(normalized(engine.property(QStringLiteral("sid")).toString()), QStringLiteral("no"),
                                  2000);
    }

    void externalSubtitleIsAdded()
    {
        HeadlessMpv mpv;
        Recorder record(mpv.engine());
        mpv.engine().load(fixture(kBasic), 0);
        QTRY_COMPARE_WITH_TIMEOUT(record.lastTracks().size(), 4, 3000);

        mpv.engine().addExternalSubtitle(fixture("sub_utf8.srt"), true);
        QTRY_COMPARE_WITH_TIMEOUT(record.lastTracks().size(), 5, 3000);
        const TrackInfo added = record.lastTracks().last();
        QCOMPARE(added.type, TrackInfo::Subtitle);
        QVERIFY(added.external);
        QCOMPARE(added.externalPath, fixture("sub_utf8.srt"));
        QTRY_COMPARE_WITH_TIMEOUT(mpv.engine().property(QStringLiteral("sid")).toInt(), added.id, 2000);
    }

    void signalsArriveOnTheMainThread()
    {
        HeadlessMpv mpv;
        Recorder record(mpv.engine());
        mpv.engine().load(fixture(kBasic), 9.0);
        QTRY_VERIFY_WITH_TIMEOUT(!record.ended.isEmpty(), 5000);

        QVERIFY(record.loaded.count() > 0);
        QVERIFY(!record.position.isEmpty());
        QVERIFY(!record.tracks.isEmpty());
        QVERIFY(!record.diagnostics.isEmpty());
        QCOMPARE(record.threads, (QSet<QThread *>{QCoreApplication::instance()->thread()}));
        QCOMPARE(QThread::currentThread(), QCoreApplication::instance()->thread());
    }
};

QTEST_GUILESS_MAIN(TestMpvEngineHeadless)
#include "tst_mpv_engine_headless.moc"
