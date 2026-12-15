// SPDX-License-Identifier: GPL-3.0-or-later
// T-023, T-024 on real libmpv (no screen): files that cannot be played end in Player.failed within 5 s (US-010), the
// end of a file is reported, and choosing a track changes mpv's track within 1 s (US-013).
#include "HeadlessMpv.h"
#include "MediaFixtures.h"
#include "player/PlayerController.h"

#include <QSignalSpy>
#include <QtTest>

class TestPlaybackErrors : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() { MAKARA_REQUIRE_MEDIA_FIXTURES(); }

    void unplayableFileFails_data()
    {
        QTest::addColumn<QString>("file");
        QTest::newRow("0 bytes") << QStringLiteral("empty.mkv");
        QTest::newRow("not a video") << QStringLiteral("not_video.mkv");
        QTest::newRow("missing") << QStringLiteral("does-not-exist.mkv");
    }

    void unplayableFileFails()
    {
        QFETCH(QString, file);
        HeadlessMpv mpv;
        PlayerController player({}, nullptr);
        QSignalSpy finished(&player, &PlayerController::finished);
        player.attachEngine(&mpv.engine());
        player.open(MediaFixtures::path(file), 0);
        QTRY_VERIFY_WITH_TIMEOUT(player.failed(), 5000);
        QVERIFY(!player.loaded());
        QCOMPARE(finished.count(), 0);
        // The next file plays.
        player.open(MediaFixtures::path(QStringLiteral("short_5s.mp4")), 0);
        QTRY_VERIFY_WITH_TIMEOUT(player.loaded(), 5000);
        QVERIFY(!player.failed());
    }

    void endOfFileIsReported()
    {
        HeadlessMpv mpv;
        PlayerController player({}, nullptr);
        QSignalSpy finished(&player, &PlayerController::finished);
        player.attachEngine(&mpv.engine());
        player.open(MediaFixtures::path(QStringLiteral("short_5s.mp4")), 4.0);
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 10000);
        QVERIFY(!player.failed());
    }

    void selectingATrackChangesIt()
    {
        HeadlessMpv mpv;
        PlayerController player({}, nullptr);
        player.attachEngine(&mpv.engine());
        player.open(MediaFixtures::path(QStringLiteral("basic_h264_2audio_sub.mkv")), 0);
        QTRY_VERIFY_WITH_TIMEOUT(player.loaded() && player.audioTracks().size() == 2, 5000);
        QTRY_VERIFY_WITH_TIMEOUT(player.audioTrack() > 0, 5000);
        const int other = player.audioTracks().at(player.audioTracks().at(0).id == player.audioTrack() ? 1 : 0).id;
        player.selectAudio(other);
        QTRY_COMPARE_WITH_TIMEOUT(player.audioTrack(), other, 1000);

        QVERIFY(!player.subtitleTracks().isEmpty());
        const int subtitle = player.subtitleTracks().constFirst().id;
        player.selectSubtitle(subtitle);
        QTRY_COMPARE_WITH_TIMEOUT(player.subtitleTrack(), subtitle, 1000);
        player.selectSubtitle(0);
        QTRY_COMPARE_WITH_TIMEOUT(player.subtitleTrack(), 0, 1000);
    }
};

QTEST_GUILESS_MAIN(TestPlaybackErrors)

#include "tst_playback_errors.moc"
