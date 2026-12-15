// SPDX-License-Identifier: GPL-3.0-or-later
// T-022: PlayerController on real libmpv (no screen): the A-B loop returns to A at B (deviation <= 0.5 s, US-012), and
// load() before the render context exists waits for it.
#include "HeadlessMpv.h"
#include "MediaFixtures.h"
#include "TempDataDir.h"
#include "player/PlayerController.h"

#include <QSignalSpy>
#include <QtTest>

#include <algorithm>
#include <cmath>

class TestAbLoopMpv : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() { MAKARA_REQUIRE_MEDIA_FIXTURES(); }

    void loopReturnsToA()
    {
        TempDataDir dir;
        HeadlessMpv mpv;
        PlayerController player(dir.configFilePath(QStringLiteral("makara.conf")), nullptr);
        player.attachEngine(&mpv.engine());
        player.open(MediaFixtures::path(QStringLiteral("basic_h264_2audio_sub.mkv")), 2.0);
        QTRY_VERIFY_WITH_TIMEOUT(player.loaded() && player.position() >= 2.2, 10000);
        player.abPress();
        const double a = player.abA();
        QTRY_VERIFY_WITH_TIMEOUT(player.position() >= a + 1.0, 5000);
        player.abPress();
        const double b = player.abB();
        QVERIFY(b > a);

        // Two rounds: every position stays within the loop, and it falls back to A from close to B.
        int rounds = 0;
        double last = a;
        double lowest = b;
        double highest = a;
        connect(&player, &PlayerController::positionChanged, this, [&] {
            const double now = player.position();
            if (now < last - 0.5) {
                ++rounds;
            }
            last = now;
            lowest = std::min(lowest, now);
            highest = std::max(highest, now);
        });
        QTRY_VERIFY_WITH_TIMEOUT(rounds >= 3, 10000);
        QVERIFY2(std::abs(lowest - a) <= 0.5, qPrintable(QString::number(lowest)));
        QVERIFY2(std::abs(highest - b) <= 0.5, qPrintable(QString::number(highest)));
        QVERIFY(!player.failed());
    }

    void loadWaitsForTheRenderContext()
    {
        HeadlessMpv mpv;
        QSignalSpy loaded(&mpv.engine(), &PlayerEngine::fileLoaded);
        mpv.engine().setRenderReady(false);
        mpv.engine().load(QStringLiteral("/nonexistent.mkv"), 0.0);
        mpv.engine().load(MediaFixtures::path(QStringLiteral("short_5s.mp4")), 0.0); // the last one counts
        QVERIFY(!loaded.wait(300));
        mpv.engine().setRenderReady(true);
        QVERIFY(loaded.wait(10000));
    }
};

QTEST_GUILESS_MAIN(TestAbLoopMpv)
#include "tst_ab_loop_mpv.moc"
