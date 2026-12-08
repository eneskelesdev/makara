// SPDX-License-Identifier: GPL-3.0-or-later
// T-004 QA: MpvEngine edge cases against real libmpv (vo=null, ao=null).
//  - US-009 / US-010: a normal end of file must never be reported as EndReason::Error (isPrematureEof false
//    positives): short but sound clips played from the start, fast playback, streams without a known duration,
//    seeking to the very end, a short file loaded right after a long one.
//  - US-010: unplayable inputs (truncated, 0 bytes, text, missing path, directory) end with Error + text; the
//    truncated file is told apart from the unsupported one by its message.
//  - NFR-02: an unusable / unknown hwdec value still plays (software fallback, no error).
//  - Teardown: engine destroyed while playing, many create/destroy cycles (thread shutdown order, ASan).
//  - Race: end-of-file arrives on the weak client while time-pos updates still wait on the controller thread
//    (fixed by judging the furthest known position: max(time-pos, load start, seek target)).
// Run time: clips play at 4x-16x (vo=null/ao=null: mpv's clock follows `speed`); the real-time (1x) cases are the
// 0.5 s clip, the truncated file (the <= 5 s criterion) and the resumes near the end. Whole file ~13 s in dev.
#include "MediaFixtures.h"
#include "player/MpvEngine.h"

#include <MpvController>

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QProcess>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QThread>
#include <QtTest>

#include <memory>

#include <mpv/client.h>

namespace {

using EndReason = PlayerEngine::EndReason;

// Same setup / teardown as tst_mpv_engine_headless (and ~MpvAbstractItem, MpvQt 1.1).
class HeadlessMpv
{
public:
    explicit HeadlessMpv(const QString &hwdec = QStringLiteral("no"))
    {
        m_controller = new MpvController;
        m_controller->moveToThread(&m_thread);
        m_thread.start();
        QMetaObject::invokeMethod(m_controller, &MpvController::init, Qt::BlockingQueuedConnection);
        m_engine = std::make_unique<MpvEngine>(m_controller);
        auto options = MpvEngine::startupOptions(hwdec);
        options.append({QStringLiteral("vo"), QStringLiteral("null")});
        options.append({QStringLiteral("ao"), QStringLiteral("null")});
        m_optionsApplied = m_engine->applyOptions(options);
    }

    ~HeadlessMpv()
    {
        m_engine.reset();
        mpv_handle *mpv = m_controller->mpv();
        mpv_set_wakeup_callback(mpv, nullptr, nullptr);
        m_thread.quit();
        m_thread.wait();
        mpv_terminate_destroy(mpv);
        delete static_cast<QObject *>(m_controller);
    }

    HeadlessMpv(const HeadlessMpv &) = delete;
    HeadlessMpv &operator=(const HeadlessMpv &) = delete;

    [[nodiscard]] MpvEngine &engine() const { return *m_engine; }
    [[nodiscard]] MpvController *controller() const { return m_controller; }
    [[nodiscard]] bool optionsApplied() const { return m_optionsApplied; }

private:
    QThread m_thread;
    MpvController *m_controller = nullptr;
    std::unique_ptr<MpvEngine> m_engine;
    bool m_optionsApplied = false;
};

QString fixture(const char *name)
{
    return MediaFixtures::path(QString::fromLatin1(name));
}

QString describe(const QSignalSpy &ended)
{
    QStringList parts;
    for (const auto &args : ended) {
        parts.append(QStringLiteral("%1(%2)").arg(QString::fromLatin1(QMetaEnum::fromType<EndReason>().valueToKey(
                                                      static_cast<int>(args.at(0).value<EndReason>()))),
                                                  args.at(1).toString()));
    }
    return parts.join(QStringLiteral(", "));
}

// Generated media that make_fixtures.sh does not provide (written to a temporary dir, never to the source tree).
class ExtraMedia
{
public:
    ExtraMedia() { m_ffmpeg = QStandardPaths::findExecutable(QStringLiteral("ffmpeg")); }

    [[nodiscard]] bool available() const { return !m_ffmpeg.isEmpty() && m_dir.isValid(); }

    // Returns the path, or an empty string if ffmpeg failed.
    QString make(const QString &name, const QStringList &arguments)
    {
        const QString out = m_dir.filePath(name);
        if (QFile::exists(out)) {
            return out;
        }
        QProcess ffmpeg;
        QStringList args{QStringLiteral("-nostdin"), QStringLiteral("-loglevel"), QStringLiteral("error"),
                         QStringLiteral("-y")};
        args << arguments;
        const bool toPipe = arguments.last() == QLatin1String("pipe:1");
        if (toPipe) {
            ffmpeg.setStandardOutputFile(out);
        } else {
            args.last() = out;
        }
        ffmpeg.start(m_ffmpeg, args);
        if (!ffmpeg.waitForFinished(60000) || ffmpeg.exitCode() != 0) {
            qWarning() << "ffmpeg failed for" << name << ffmpeg.readAllStandardError();
            return {};
        }
        return out;
    }

    // H.264 clip of `seconds` (+ AAC audio unless `videoOnly`) in `format`; `output` may be "pipe:1" (no index, no
    // duration in the header: the muxer cannot seek back).
    QString clip(const QString &name, double seconds, const QString &format, bool videoOnly = false,
                 const QString &output = QStringLiteral("OUT"))
    {
        const QString d = QString::number(seconds);
        QStringList args{QStringLiteral("-f"), QStringLiteral("lavfi"), QStringLiteral("-i"),
                         QStringLiteral("testsrc2=size=160x120:rate=24:duration=%1").arg(d)};
        if (!videoOnly) {
            args << QStringLiteral("-f") << QStringLiteral("lavfi") << QStringLiteral("-i")
                 << QStringLiteral("sine=frequency=440:sample_rate=48000:duration=%1").arg(d);
        }
        args << QStringLiteral("-c:v") << QStringLiteral("libx264") << QStringLiteral("-preset")
             << QStringLiteral("veryfast") << QStringLiteral("-pix_fmt") << QStringLiteral("yuv420p");
        if (!videoOnly) {
            args << QStringLiteral("-c:a") << QStringLiteral("aac");
        }
        args << QStringLiteral("-f") << format << output;
        return make(name, args);
    }

    [[nodiscard]] QString dirPath() const { return m_dir.path(); }

private:
    QString m_ffmpeg;
    QTemporaryDir m_dir;
};

} // namespace

class TestMpvEngineQa : public QObject
{
    Q_OBJECT

private:
    ExtraMedia m_media;

    void requireExtraMedia()
    {
        if (!m_media.available()) {
            QSKIP("ffmpeg yok");
        }
    }

    // 20 s H.264 + AAC Matroska clip cut to its first 40 % (like make_fixtures.sh's broken.mkv, but long enough to
    // seek inside the remaining data). Empty if ffmpeg is missing or failed.
    QString truncatedLongClip()
    {
        if (!m_media.available()) {
            return {};
        }
        const QString cut = QDir(m_media.dirPath()).filePath(QStringLiteral("long20_cut.mkv"));
        if (QFile::exists(cut)) {
            return cut;
        }
        const QString whole = m_media.clip(QStringLiteral("long20.mkv"), 20.0, QStringLiteral("matroska"));
        QFile in(whole);
        QFile out(cut);
        if (whole.isEmpty() || !in.open(QIODevice::ReadOnly) || !out.open(QIODevice::WriteOnly)) {
            return {};
        }
        out.write(in.read(in.size() * 2 / 5));
        return cut;
    }

    // Plays `path` from `start` and returns the endOfFile signals seen (waits up to `timeoutMs` for the first one).
    static void playToEnd(const QString &path, double start, double speed, EndReason expected, int timeoutMs)
    {
        HeadlessMpv mpv;
        QSignalSpy ended(&mpv.engine(), &PlayerEngine::endOfFile);
        QSignalSpy loaded(&mpv.engine(), &PlayerEngine::fileLoaded);
        if (speed != 1.0) {
            mpv.engine().setSpeed(speed);
        }
        mpv.engine().load(path, start);
        QTRY_VERIFY_WITH_TIMEOUT(!ended.isEmpty(), timeoutMs);
        QTest::qWait(100); // a second endOfFile would be a bug too
        QVERIFY2(ended.size() == 1, qPrintable(describe(ended)));
        QVERIFY2(ended.first().at(0).value<EndReason>() == expected, qPrintable(describe(ended)));
        if (expected == EndReason::Eof) {
            QVERIFY2(ended.first().at(1).toString().isEmpty(), qPrintable(describe(ended)));
        }
    }

private slots:
    void initTestCase()
    {
        MAKARA_REQUIRE_MEDIA_FIXTURES();
        qunsetenv("MAKARA_HWDEC");
    }

    // ------------------------------------------------------------------ normal EOF is not an error (US-009/US-010)

    void soundClipsPlayedFromTheStartEndWithEof_data()
    {
        QTest::addColumn<QString>("file");
        QTest::addColumn<double>("speed");
        QTest::newRow("Film.mkv 3 s at 8x") << fixture("Film.mkv") << 8.0;
        QTest::newRow("short_5s.mp4 at 8x") << fixture("short_5s.mp4") << 8.0;
        QTest::newRow("basic 10 s at 16x") << fixture("basic_h264_2audio_sub.mkv") << 16.0;
    }

    void soundClipsPlayedFromTheStartEndWithEof()
    {
        QFETCH(QString, file);
        QFETCH(double, speed);
        playToEnd(file, 0, speed, EndReason::Eof, 12000);
    }

    void tinyAndUnknownDurationStreamsEndWithEof_data()
    {
        QTest::addColumn<QString>("name");
        QTest::addColumn<double>("seconds");
        QTest::addColumn<QString>("format");
        QTest::addColumn<bool>("videoOnly");
        QTest::addColumn<bool>("piped");
        QTest::addColumn<double>("speed");
        // 0.5 s: real time. 4 s clips at 16x: still long enough (>= 2 s) for isPrematureEof to misfire, and the
        // coarser time-pos updates at high speed make a stale last position more likely, not less.
        QTest::newRow("0.5 s mkv") << QStringLiteral("tiny.mkv") << 0.5 << QStringLiteral("matroska") << false << false
                                   << 1.0;
        QTest::newRow("1 s mp4") << QStringLiteral("one.mp4") << 1.0 << QStringLiteral("mp4") << false << false << 4.0;
        QTest::newRow("4 s mpegts") << QStringLiteral("clip.ts") << 4.0 << QStringLiteral("mpegts") << false << false
                                    << 16.0;
        QTest::newRow("4 s mkv written to a pipe (no duration/cues)")
            << QStringLiteral("piped.mkv") << 4.0 << QStringLiteral("matroska") << false << true << 16.0;
        QTest::newRow("4 s raw h264 elementary stream (duration unknown)")
            << QStringLiteral("raw.h264") << 4.0 << QStringLiteral("h264") << true << false << 16.0;
        QTest::newRow("4 s mpegts written to a pipe")
            << QStringLiteral("piped.ts") << 4.0 << QStringLiteral("mpegts") << false << true << 16.0;
    }

    void tinyAndUnknownDurationStreamsEndWithEof()
    {
        requireExtraMedia();
        QFETCH(QString, name);
        QFETCH(double, seconds);
        QFETCH(QString, format);
        QFETCH(bool, videoOnly);
        QFETCH(bool, piped);
        QFETCH(double, speed);
        const QString path =
            m_media.clip(name, seconds, format, videoOnly, piped ? QStringLiteral("pipe:1") : QStringLiteral("OUT"));
        QVERIFY(!path.isEmpty());
        playToEnd(path, 0, speed, EndReason::Eof, 10000);
    }

    // Progress bar dragged to the very end (US-009 "ilerleme çubuğu ... sürüklenir") is a normal end, not "Bu dosya
    // oynatılamıyor".
    void seekToTheEndIsANormalEnd_data()
    {
        QTest::addColumn<double>("target");
        QTest::addColumn<int>("mode");
        QTest::newRow("absolute 10.0 (= duration) from 1 s") << 10.0 << int(PlayerEngine::SeekMode::Absolute);
        QTest::newRow("absolute 9.9 from 1 s") << 9.9 << int(PlayerEngine::SeekMode::Absolute);
        QTest::newRow("relative +30 from 1 s (Shift+Right)") << 30.0 << int(PlayerEngine::SeekMode::Relative);
    }

    void seekToTheEndIsANormalEnd()
    {
        QFETCH(double, target);
        QFETCH(int, mode);
        HeadlessMpv mpv;
        QSignalSpy ended(&mpv.engine(), &PlayerEngine::endOfFile);
        QSignalSpy position(&mpv.engine(), &PlayerEngine::positionChanged);
        mpv.engine().load(fixture("basic_h264_2audio_sub.mkv"), 1.0);
        QTRY_VERIFY_WITH_TIMEOUT(!position.isEmpty() && position.last().first().toDouble() >= 1.0, 5000);
        mpv.engine().seek(target, static_cast<PlayerEngine::SeekMode>(mode));
        QTRY_VERIFY_WITH_TIMEOUT(!ended.isEmpty(), 5000);
        QVERIFY2(ended.size() == 1, qPrintable(describe(ended)));
        QVERIFY2(ended.first().at(0).value<EndReason>() == EndReason::Eof, qPrintable(describe(ended)));
    }

    // A long file's late property updates must not leak into the next (short / duration-less) file's EOF check.
    void shortFileAfterLongFileEndsWithEof()
    {
        requireExtraMedia();
        const QString raw = m_media.clip(QStringLiteral("raw.h264"), 4.0, QStringLiteral("h264"), true);
        QVERIFY(!raw.isEmpty());
        HeadlessMpv mpv;
        QSignalSpy ended(&mpv.engine(), &PlayerEngine::endOfFile);
        QSignalSpy position(&mpv.engine(), &PlayerEngine::positionChanged);
        mpv.engine().setSpeed(8.0);
        mpv.engine().load(fixture("basic_h264_2audio_sub.mkv"), 0);
        QTRY_VERIFY_WITH_TIMEOUT(!position.isEmpty(), 5000);
        mpv.engine().load(raw, 0);
        QTRY_VERIFY_WITH_TIMEOUT(ended.size() >= 2, 10000);
        QVERIFY2(ended.size() == 2, qPrintable(describe(ended)));
        QVERIFY2(ended.at(0).at(0).value<EndReason>() == EndReason::Stopped, qPrintable(describe(ended)));
        QVERIFY2(ended.at(1).at(0).value<EndReason>() == EndReason::Eof, qPrintable(describe(ended)));
    }

    // ------------------------------------------------------------------ unplayable inputs (US-010)

    void unplayableInputsEndWithError_data()
    {
        // Subtitle-only Matroska: a valid container mpv cannot play (nothing to decode) = "unsupported".
        const QString subtitleOnly =
            m_media.available() ? m_media.make(QStringLiteral("subtitle_only.mkv"),
                                               {QStringLiteral("-i"), fixture("sub_utf8.srt"), QStringLiteral("-c:s"),
                                                QStringLiteral("srt"), QStringLiteral("-f"), QStringLiteral("matroska"),
                                                QStringLiteral("OUT")})
                                : QString();
        QTest::addColumn<QString>("file");
        QTest::addColumn<QString>("messagePart"); // what tells the cases apart
        QTest::newRow("truncated") << fixture("broken.mkv") << QStringLiteral("truncated");
        QTest::newRow("0 bytes") << fixture("empty.mkv") << QString();
        QTest::newRow("text as .mkv") << fixture("not_video.mkv") << QString();
        QTest::newRow("missing path") << QDir(MediaFixtures::directory()).filePath(QStringLiteral("does-not-exist.mkv"))
                                      << QString();
        if (!subtitleOnly.isEmpty()) {
            QTest::newRow("subtitle-only mkv (unsupported)") << subtitleOnly << QString();
        }
    }

    void unplayableInputsEndWithError()
    {
        QFETCH(QString, file);
        QFETCH(QString, messagePart);
        HeadlessMpv mpv;
        QSignalSpy ended(&mpv.engine(), &PlayerEngine::endOfFile);
        QElapsedTimer timer;
        timer.start();
        mpv.engine().load(file, 0);
        QTRY_VERIFY_WITH_TIMEOUT(!ended.isEmpty(), 5000);
        QVERIFY2(timer.elapsed() <= 5000, qPrintable(QString::number(timer.elapsed())));
        QTest::qWait(100);
        QVERIFY2(ended.size() == 1, qPrintable(describe(ended)));
        QVERIFY2(ended.first().at(0).value<EndReason>() == EndReason::Error, qPrintable(describe(ended)));
        const QString message = ended.first().at(1).toString();
        QVERIFY(!message.isEmpty());
        if (!messagePart.isEmpty()) {
            QVERIFY2(message.contains(messagePart), qPrintable(message));
        } else {
            QVERIFY2(!message.contains(QLatin1String("truncated")), qPrintable(message));
        }
        qInfo() << QTest::currentDataTag() << "->" << message;
    }

    // Finding (outside T-004's criteria, relevant to T-044 drag & drop / command line): mpv expands a directory into a
    // playlist and plays the files in it, so the engine reports no Error for a directory path.
    void directoryPathIsNotPlayedAsAPlaylist()
    {
        HeadlessMpv mpv;
        QSignalSpy ended(&mpv.engine(), &PlayerEngine::endOfFile);
        QSignalSpy loaded(&mpv.engine(), &PlayerEngine::fileLoaded);
        mpv.engine().load(MediaFixtures::directory(), 0);
        // Either an Error (wanted) or the first fileLoaded of a playlist entry (the finding) settles it.
        (void)QTest::qWaitFor([&] { return !loaded.isEmpty() || !ended.isEmpty(); }, 5000);
        QEXPECT_FAIL("", "mpv plays the directory's files as a playlist (QA finding, T-004)", Continue);
        QVERIFY2(loaded.isEmpty() && !ended.isEmpty() && ended.first().at(0).value<EndReason>() == EndReason::Error,
                 qPrintable(QStringLiteral("fileLoaded x%1, ended: %2").arg(loaded.count()).arg(describe(ended))));
        mpv.engine().stop();
    }

    // Resume position close to the end (PlaybackSession resumes where the user stopped) is a normal end.
    void resumeNearTheEndEndsWithEof_data()
    {
        QTest::addColumn<double>("start");
        QTest::newRow("9.5 of 10") << 9.5;
        QTest::newRow("9.9 of 10") << 9.9;
        QTest::newRow("9.99 of 10") << 9.99;
    }

    void resumeNearTheEndEndsWithEof()
    {
        QFETCH(double, start);
        playToEnd(fixture("basic_h264_2audio_sub.mkv"), start, 1.0, EndReason::Eof, 5000);
    }

    // A resume position beyond the end (file replaced by a shorter one) is a normal end, not "cannot play".
    void resumeBeyondTheEndIsNotAnError()
    {
        HeadlessMpv mpv;
        QSignalSpy ended(&mpv.engine(), &PlayerEngine::endOfFile);
        mpv.engine().load(fixture("basic_h264_2audio_sub.mkv"), 12.0);
        QTRY_VERIFY_WITH_TIMEOUT(!ended.isEmpty(), 5000);
        QVERIFY2(ended.first().at(0).value<EndReason>() == EndReason::Eof, qPrintable(describe(ended)));
    }

    // Truncated file opened at a resume position is still an error.
    void truncatedFileFromAResumePositionIsAnError()
    {
        playToEnd(fixture("broken.mkv"), 1.0, 4.0, EndReason::Error, 5000);
    }

    // The seek target counts as the furthest position (T-004 fix round 1), but a seek past the cut that stays well
    // before the end of the header's duration (50 % of 5 s) is still a truncated file.
    void seekToTheMiddleOfATruncatedFileIsAnError()
    {
        HeadlessMpv mpv;
        QSignalSpy ended(&mpv.engine(), &PlayerEngine::endOfFile);
        QSignalSpy duration(&mpv.engine(), &PlayerEngine::durationChanged);
        mpv.engine().load(fixture("broken.mkv"), 0);
        QTRY_VERIFY_WITH_TIMEOUT(!duration.isEmpty() && duration.last().first().toDouble() > 0.0, 5000);
        const double half = duration.last().first().toDouble() * 0.5;
        mpv.engine().seek(half, PlayerEngine::SeekMode::Absolute);
        QTRY_VERIFY_WITH_TIMEOUT(!ended.isEmpty(), 5000);
        QTest::qWait(100);
        QVERIFY2(ended.size() == 1, qPrintable(describe(ended)));
        QVERIFY2(ended.first().at(0).value<EndReason>() == EndReason::Error, qPrintable(describe(ended)));
        QVERIFY2(ended.first().at(1).toString().contains(QLatin1String("truncated")), qPrintable(describe(ended)));
    }

    // Re-QA of fix round 1: m_furthestPosition = max(time-pos, load start, seek target) must not hide a truncated file.
    // `broken` = broken.mkv (5 s header, data ends at ~2 s); `long` = 20 s clip cut to its first 40 % (~8 s of data).
    // Steps run in order: wait until a position is reported at or past `waitFor`, then seek(`target`, `mode`).
    // `waitFor` must be reached right after the previous seek, not by playing on (4x: the cut may come first).
    // An empty `target` list means: just play to the end.
    void truncatedFileWithSeeksIsAnError_data()
    {
        QTest::addColumn<QString>("file");
        QTest::addColumn<double>("start");
        QTest::addColumn<double>("speed");
        QTest::addColumn<QList<double>>("waitFor");
        QTest::addColumn<QList<double>>("targets");
        QTest::addColumn<QList<int>>("modes");
        constexpr int abs = int(PlayerEngine::SeekMode::Absolute);
        constexpr int rel = int(PlayerEngine::SeekMode::Relative);
        QTest::newRow("broken: relative +1 from start")
            << "broken" << 0.0 << 1.0 << QList<double>{0.1} << QList<double>{1.0} << QList<int>{rel};
        QTest::newRow("broken: relative -1 after 1.2 s")
            << "broken" << 0.0 << 1.0 << QList<double>{1.2} << QList<double>{-1.0} << QList<int>{rel};
        QTest::newRow("broken: absolute 1.5 then back to 0.2")
            << "broken" << 0.0 << 1.0 << QList<double>{0.1, 1.5} << QList<double>{1.5, 0.2} << QList<int>{abs, abs};
        QTest::newRow("long: play from start at 4x")
            << "long" << 0.0 << 4.0 << QList<double>{} << QList<double>{} << QList<int>{};
        QTest::newRow("long: absolute 6 then back to 1 (4x)")
            << "long" << 0.0 << 4.0 << QList<double>{0.1, 6.0} << QList<double>{6.0, 1.0} << QList<int>{abs, abs};
        QTest::newRow("long: relative +5 then -5 (4x)")
            << "long" << 0.0 << 4.0 << QList<double>{0.5, 5.0} << QList<double>{5.0, -5.0} << QList<int>{rel, rel};
        QTest::newRow("long: absolute 15 (past the cut, 75 %)")
            << "long" << 0.0 << 1.0 << QList<double>{0.1} << QList<double>{15.0} << QList<int>{abs};
        QTest::newRow("long: resume at 15 (past the cut, 75 %)")
            << "long" << 15.0 << 1.0 << QList<double>{} << QList<double>{} << QList<int>{};
        QTest::newRow("long: resume at 5 then seek back to 0 (4x)")
            << "long" << 5.0 << 4.0 << QList<double>{5.0} << QList<double>{0.0} << QList<int>{abs};
    }

    void truncatedFileWithSeeksIsAnError()
    {
        QFETCH(QString, file);
        QFETCH(double, start);
        QFETCH(double, speed);
        QFETCH(QList<double>, waitFor);
        QFETCH(QList<double>, targets);
        QFETCH(QList<int>, modes);
        if (file == QLatin1String("long")) {
            requireExtraMedia();
        }
        const QString path = file == QLatin1String("broken") ? fixture("broken.mkv") : truncatedLongClip();
        QVERIFY(!path.isEmpty());
        HeadlessMpv mpv;
        QSignalSpy ended(&mpv.engine(), &PlayerEngine::endOfFile);
        QSignalSpy position(&mpv.engine(), &PlayerEngine::positionChanged);
        QSignalSpy duration(&mpv.engine(), &PlayerEngine::durationChanged);
        if (speed != 1.0) {
            mpv.engine().setSpeed(speed);
        }
        mpv.engine().load(path, start);
        for (qsizetype i = 0; i < targets.size(); ++i) {
            const double at = waitFor.at(i);
            QTRY_VERIFY_WITH_TIMEOUT(
                !duration.isEmpty() && !position.isEmpty() && position.last().first().toDouble() >= at, 10000);
            QVERIFY2(ended.isEmpty(), qPrintable(describe(ended)));
            mpv.engine().seek(targets.at(i), static_cast<PlayerEngine::SeekMode>(modes.at(i)));
        }
        QTRY_VERIFY_WITH_TIMEOUT(!ended.isEmpty(), 15000);
        QTest::qWait(100);
        QVERIFY2(ended.size() == 1, qPrintable(describe(ended)));
        QVERIFY2(ended.first().at(0).value<EndReason>() == EndReason::Error, qPrintable(describe(ended)));
        QVERIFY2(ended.first().at(1).toString().contains(QLatin1String("truncated")), qPrintable(describe(ended)));
    }

    // Known false negatives of the furthest-position rule (accepted, safe direction: a truncated file plays to its cut
    // and ends like a normal file instead of showing "cannot play"). Recorded so a later change is noticed.
    void truncatedFileFalseNegativesAreKnown_data()
    {
        QTest::addColumn<double>("start");
        QTest::addColumn<QList<double>>("targets");
        QTest::newRow("resume at 19 of 20 (past the cut, >= 90 %)") << 19.0 << QList<double>{};
        QTest::newRow("seek to 19 of 20 (past the cut, >= 90 %)") << 0.0 << QList<double>{19.0};
        QTest::newRow("seek to 19 and straight back to 1") << 0.0 << QList<double>{19.0, 1.0};
    }

    void truncatedFileFalseNegativesAreKnown()
    {
        QFETCH(double, start);
        QFETCH(QList<double>, targets);
        requireExtraMedia();
        const QString path = truncatedLongClip();
        QVERIFY(!path.isEmpty());
        HeadlessMpv mpv;
        QSignalSpy ended(&mpv.engine(), &PlayerEngine::endOfFile);
        QSignalSpy duration(&mpv.engine(), &PlayerEngine::durationChanged);
        mpv.engine().setSpeed(4.0);
        mpv.engine().load(path, start);
        if (!targets.isEmpty()) {
            QTRY_VERIFY_WITH_TIMEOUT(!duration.isEmpty(), 5000);
            for (const double target : targets) {
                mpv.engine().seek(target, PlayerEngine::SeekMode::Absolute);
            }
        }
        QTRY_VERIFY_WITH_TIMEOUT(!ended.isEmpty(), 15000);
        QTest::qWait(100);
        QVERIFY2(ended.size() == 1, qPrintable(describe(ended)));
        qInfo() << "observed:" << describe(ended);
        QVERIFY2(ended.first().at(0).value<EndReason>() == EndReason::Eof, qPrintable(describe(ended)));
    }

    // The truncated file's error must be attributed to it, not to the file it replaced, and vice versa.
    void replacingWithBrokenFileReportsStoppedThenError()
    {
        HeadlessMpv mpv;
        QSignalSpy ended(&mpv.engine(), &PlayerEngine::endOfFile);
        QSignalSpy loaded(&mpv.engine(), &PlayerEngine::fileLoaded);
        mpv.engine().load(fixture("basic_h264_2audio_sub.mkv"), 0);
        QTRY_VERIFY_WITH_TIMEOUT(loaded.count() > 0, 3000);
        mpv.engine().load(fixture("not_video.mkv"), 0);
        QTRY_VERIFY_WITH_TIMEOUT(ended.size() >= 2, 5000);
        QVERIFY2(ended.at(0).at(0).value<EndReason>() == EndReason::Stopped, qPrintable(describe(ended)));
        QVERIFY2(ended.at(1).at(0).value<EndReason>() == EndReason::Error, qPrintable(describe(ended)));
    }

    // ------------------------------------------------------------------ race: EOF vs late time-pos (US-009/US-010)

    // MpvEngine takes time-pos/duration from the MpvController thread (queued) but end-file from its own weak client
    // (wakeup -> queued straight to the GUI thread). The two queues are not ordered against each other. When the
    // controller thread is a little behind (busy machine, HDD wake-up, ASan), the user drags the progress bar to the
    // end and end-file is judged with the position from before the seek.
    void seekToTheEndWhileTimePosLagsIsANormalEnd_data()
    {
        QTest::addColumn<int>("lagMs");
        QTest::newRow("no artificial lag") << 0;
        QTest::newRow("controller thread 50 ms behind") << 50;
        QTest::newRow("controller thread 500 ms behind") << 500;
    }

    void seekToTheEndWhileTimePosLagsIsANormalEnd()
    {
        QFETCH(int, lagMs);
        HeadlessMpv mpv;
        QSignalSpy ended(&mpv.engine(), &PlayerEngine::endOfFile);
        QSignalSpy position(&mpv.engine(), &PlayerEngine::positionChanged);
        QSignalSpy duration(&mpv.engine(), &PlayerEngine::durationChanged);
        mpv.engine().load(fixture("basic_h264_2audio_sub.mkv"), 1.0);
        QTRY_VERIFY_WITH_TIMEOUT(!duration.isEmpty() && !position.isEmpty(), 5000);
        if (lagMs > 0) {
            QMetaObject::invokeMethod(mpv.controller(), [lagMs] { QThread::msleep(lagMs); }, Qt::QueuedConnection);
        }
        mpv.engine().seek(10.0, PlayerEngine::SeekMode::Absolute);
        QTRY_VERIFY_WITH_TIMEOUT(!ended.isEmpty(), 5000);
        QVERIFY2(ended.first().at(0).value<EndReason>() == EndReason::Eof, qPrintable(describe(ended)));
    }

    // ------------------------------------------------------------------ hwdec fallback (NFR-02)

    void unusableHwdecStillPlays_data()
    {
        QTest::addColumn<QString>("hwdec");
        QTest::newRow("auto-safe") << QStringLiteral("auto-safe");
        QTest::newRow("vaapi") << QStringLiteral("vaapi");
        QTest::newRow("nvdec") << QStringLiteral("nvdec");
        QTest::newRow("unknown value") << QStringLiteral("bogus-decoder");
    }

    void unusableHwdecStillPlays()
    {
        QFETCH(QString, hwdec);
        HeadlessMpv mpv(hwdec);
        QSignalSpy ended(&mpv.engine(), &PlayerEngine::endOfFile);
        QSignalSpy loaded(&mpv.engine(), &PlayerEngine::fileLoaded);
        mpv.engine().setSpeed(4.0);
        mpv.engine().load(fixture("basic_h264_2audio_sub.mkv"), 9.0);
        // Hardware decoder probing (CUDA / VA-API init) is slow under ASan (~19 s seen; ~0.6 s in dev): generous
        // timeouts. The ≤3 s criterion is checked with hwdec=no in tst_mpv_engine_headless.
        QTRY_VERIFY_WITH_TIMEOUT(loaded.count() > 0, 60000);
        QTRY_VERIFY_WITH_TIMEOUT(!ended.isEmpty(), 15000);
        QVERIFY2(ended.first().at(0).value<EndReason>() == EndReason::Eof, qPrintable(describe(ended)));
        qInfo() << hwdec << "applied:" << mpv.optionsApplied()
                << "hwdecRequested:" << mpv.engine().diagnostics().hwdecRequested;
    }

    // ------------------------------------------------------------------ teardown (thread order, ASan)

    void destroyWhilePlaying()
    {
        for (int i = 0; i < 5; ++i) {
            HeadlessMpv mpv;
            QSignalSpy position(&mpv.engine(), &PlayerEngine::positionChanged);
            mpv.engine().load(fixture("basic_h264_2audio_sub.mkv"), 0);
            QTRY_VERIFY_WITH_TIMEOUT(!position.isEmpty(), 5000);
        }
    }

    void destroyRightAfterLoadAndDuringError()
    {
        for (int i = 0; i < 10; ++i) {
            HeadlessMpv mpv;
            mpv.engine().load(fixture(i % 2 == 0 ? "basic_h264_2audio_sub.mkv" : "broken.mkv"), 0);
            QCoreApplication::processEvents();
        }
    }

    void pendingEndFileWakeupAfterDestructionIsHarmless()
    {
        // End-of-file queued to the GUI thread, engine destroyed before the event loop runs it.
        for (int i = 0; i < 3; ++i) {
            auto mpv = std::make_unique<HeadlessMpv>();
            mpv->engine().load(fixture("not_video.mkv"), 0);
            QThread::msleep(150); // let mpv fail (~50 ms) and post the wakeup, without spinning the event loop
            mpv.reset();
            QCoreApplication::processEvents();
            QCoreApplication::sendPostedEvents();
        }
    }
};

QTEST_GUILESS_MAIN(TestMpvEngineQa)
#include "tst_mpv_engine_qa.moc"
