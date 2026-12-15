// SPDX-License-Identifier: GPL-3.0-or-later
// T-005: the Launch singleton (LaunchContext).
#include "FakePlayerEngine.h"
#include "ui/LaunchContext.h"

#include <QSignalSpy>
#include <QUrl>
#include <QtTest>

class TestLaunchContext : public QObject
{
    Q_OBJECT

private slots:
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

QTEST_MAIN(TestLaunchContext)
#include "tst_launch_context.moc"
