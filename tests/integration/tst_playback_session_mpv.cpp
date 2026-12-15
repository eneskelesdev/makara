// SPDX-License-Identifier: GPL-3.0-or-later
// T-026 (US-013 - US-016) on real libmpv (no screen): resume at the stored position with the stored tracks and delay,
// and how much is lost when the process is killed.
#include "Clock.h"
#include "Database.h"
#include "HeadlessMpv.h"
#include "LibraryFixtureBuilder.h"
#include "MediaFixtures.h"
#include "TempDataDir.h"
#include "player/ExternalSubtitleService.h"
#include "player/PlaybackSession.h"
#include "player/PlayerController.h"
#include "repositories/PlaybackStateRepository.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QProcess>
#include <QtTest>

#include <algorithm>
#include <cstdio>
#include <memory>

using namespace Qt::StringLiterals;

namespace {

constexpr int kChildIntervalMs = 1000;

// Everything that plays one library file.
struct Player
{
    explicit Player(const QString &dir, int saveIntervalMs = PlaybackSession::Options{}.saveIntervalMs)
        : database(std::move(Database::open(dir + u"/library.sqlite"_s).value()))
        , subtitles(*database, clock, dir + u"/subtitles"_s)
        , controller(dir + u"/makara.conf"_s, nullptr)
        , session(*database, clock, controller, subtitles, {.saveIntervalMs = saveIntervalMs})
    {
        controller.setSubtitleService(&subtitles);
        controller.attachEngine(&mpv.engine());
    }
    ~Player() { controller.detachEngine(&mpv.engine()); }
    Player(const Player &) = delete;
    Player &operator=(const Player &) = delete;

    [[nodiscard]] PlaybackState state(qint64 fileId) const
    {
        const auto stored = PlaybackStateRepository(*database, clock).get(fileId);
        return stored && *stored ? **stored : PlaybackState{};
    }

    ManualClock clock;
    std::unique_ptr<Database> database;
    ExternalSubtitleService subtitles;
    HeadlessMpv mpv;
    PlayerController controller;
    PlaybackSession session;
};

qint64 addFile(Database &database, const QString &relPath)
{
    LibraryFixtureBuilder builder(database);
    LibraryFixtureBuilder::File file;
    file.folderId = builder.addFolder(u"/arsiv"_s);
    file.relPath = relPath;
    return builder.addFile(file);
}

// Child process (--play <dir> <file id> <video>): plays and prints its position until it is killed.
int playUntilKilled(const QStringList &arguments)
{
    Player player(arguments.at(2), kChildIntervalMs);
    QObject::connect(&player.controller, &PlayerController::positionChanged, qApp, [&player] {
        std::printf("%.3f\n", player.controller.position());
        std::fflush(stdout);
    });
    player.controller.open(arguments.at(4), 35.0, arguments.at(3).toLongLong());
    return QCoreApplication::exec();
}

} // namespace

class TestPlaybackSessionMpv : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() { MAKARA_REQUIRE_MEDIA_FIXTURES(); }

    void restoresTracksDelayAndAddedSubtitle()
    {
        const TempDataDir dir;
        const QString video = MediaFixtures::path(u"basic_h264_2audio_sub.mkv"_s);
        Player player(dir.path());
        PlayerController &controller = player.controller;
        const qint64 file = addFile(*player.database, u"video.mkv"_s);
        const auto openVideo = [&] {
            controller.open(video, 1.0, file);
            QTRY_VERIFY_WITH_TIMEOUT(
                controller.loaded() && controller.audioTracks().size() == 2 && controller.position() > 0.9, 10000);
        };
        openVideo();
        QCOMPARE(controller.audioTrack(), 1);
        controller.selectAudio(2);
        controller.selectSubtitle(2);
        controller.setSubDelay(0.4);
        openVideo();
        QTRY_COMPARE_WITH_TIMEOUT(controller.audioTrack(), 2, 3000);
        QTRY_COMPARE_WITH_TIMEOUT(controller.subtitleTrack(), 2, 3000);
        // mpv keeps it as a float.
        QTRY_VERIFY_WITH_TIMEOUT(qAbs(player.mpv.engine().property(u"sub-delay"_s).toDouble() - 0.4) < 0.001, 3000);

        controller.loadSubtitle(QUrl::fromLocalFile(MediaFixtures::path(u"Film.tr.srt"_s)));
        QTRY_VERIFY_WITH_TIMEOUT(player.state(file).subtitleTrack.startsWith(u"ext:"), 3000);
        openVideo();
        QTRY_VERIFY_WITH_TIMEOUT(std::ranges::any_of(controller.subtitleTracks(),
                                                     [](const TrackInfo &track) {
                                                         return track.selected &&
                                                                track.externalPath.endsWith(u"/Film.tr.srt");
                                                     }),
                                 3000);
        controller.selectSubtitle(0);
        openVideo();
        QTRY_COMPARE_WITH_TIMEOUT(controller.subtitleTrack(), 0, 3000);
    }

    void resumesWhereItWasLeft()
    {
        const TempDataDir dir;
        const QString video = MediaFixtures::path(u"long_60s.mkv"_s);
        Player player(dir.path());
        PlayerController &controller = player.controller;
        const qint64 file = addFile(*player.database, u"video.mkv"_s);
        controller.open(video, 40.0, file);
        QTRY_VERIFY_WITH_TIMEOUT(controller.position() > 40.5, 10000);
        const double left = controller.position();
        controller.detachEngine(&player.mpv.engine());
        const std::optional<double> stored = player.state(file).positionS;
        QVERIFY(stored.has_value());
        QVERIFY2(qAbs(*stored - left) <= 1.0, qPrintable(QString::number(*stored)));

        controller.attachEngine(&player.mpv.engine());
        controller.open(video, *stored, file);
        QTRY_VERIFY_WITH_TIMEOUT(controller.position() > 0.0, 10000);
        QVERIFY2(qAbs(controller.position() - left) <= 1.0, qPrintable(QString::number(controller.position())));
    }

    void killedProcessLosesAtMostOneInterval()
    {
        const TempDataDir dir;
        qint64 file = 0;
        {
            auto database = Database::open(dir.path() + u"/library.sqlite"_s);
            QVERIFY(database.has_value());
            file = addFile(**database, u"video.mkv"_s);
        }
        QProcess child;
        child.start(QCoreApplication::applicationFilePath(),
                    {u"--play"_s, dir.path(), QString::number(file), MediaFixtures::path(u"long_60s.mkv"_s)});
        double position = 0.0;
        QElapsedTimer waiting;
        waiting.start();
        while (position < 38.5 && waiting.elapsed() < 30000 && child.state() != QProcess::NotRunning) {
            child.waitForReadyRead(1000);
            while (child.canReadLine()) {
                position = child.readLine().trimmed().toDouble();
            }
        }
        child.kill(); // SIGKILL
        QVERIFY(child.waitForFinished(5000));
        QVERIFY2(position >= 38.5, qPrintable(QString::fromLocal8Bit(child.readAllStandardError())));

        auto database = Database::open(dir.path() + u"/library.sqlite"_s);
        QVERIFY(database.has_value());
        const ManualClock clock;
        const auto state = PlaybackStateRepository(**database, clock).get(file);
        QVERIFY(state.has_value() && state->has_value());
        const double lost = position - (*state)->positionS.value_or(0.0);
        // One interval plus slack for a busy machine; the application's interval is 5 s, the limit 10 s.
        QVERIFY2(lost <= kChildIntervalMs / 1000.0 + 1.0, qPrintable(QString::number(lost)));
    }
};

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    if (argc == 5 && qstrcmp(argv[1], "--play") == 0) {
        return playUntilKilled(QCoreApplication::arguments());
    }
    TestPlaybackSessionMpv test;
    QTEST_SET_MAIN_SOURCE_PATH
    return QTest::qExec(&test, argc, argv);
}

#include "tst_playback_session_mpv.moc"
