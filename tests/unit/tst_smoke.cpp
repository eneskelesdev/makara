// SPDX-License-Identifier: GPL-3.0-or-later
// Smoke test of the test harness itself (makara_add_test): links makara_core, runs headless and isolated.
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QtTest>

class TestSmoke : public QObject
{
    Q_OBJECT

private slots:
    void qtCoreWorks()
    {
        QCOMPARE(QString::fromUtf8("çğıİöşü").size(), 7);
        QCOMPARE(QStringLiteral("Makara").toLower(), QStringLiteral("makara"));
    }

    void runsHeadless()
    {
        // A direct run (MAKARA_TEST_DIRECT, support/DirectRunIsolation.cpp) is sandboxed but keeps the user's platform.
        if (!qEnvironmentVariableIsSet("MAKARA_TEST_ISOLATED") || qEnvironmentVariableIsSet("MAKARA_TEST_DIRECT")) {
            QSKIP("not started by ctest (makara_add_test)");
        }
        QCOMPARE(qEnvironmentVariable("QT_QPA_PLATFORM"), QStringLiteral("offscreen"));
    }

    void hasPrivateWritableDataAndConfigDirs()
    {
        if (!qEnvironmentVariableIsSet("MAKARA_TEST_ISOLATED")) {
            QSKIP("not started by ctest (makara_add_test)");
        }
        const QString data = qEnvironmentVariable("MAKARA_DATA_DIR");
        const QString config = qEnvironmentVariable("MAKARA_CONFIG_DIR");
        QVERIFY(!data.isEmpty());
        QVERIFY(!config.isEmpty());
        QVERIFY(data != config);
        for (const QString &dir : {data, config}) {
            QVERIFY2(QFileInfo(dir).isDir(), qPrintable(dir));
            QVERIFY2(QFileInfo(dir).isWritable(), qPrintable(dir));
            // One directory per test run: the name carries the test name, and it is not the real profile.
            QVERIFY2(dir.contains(QStringLiteral("makara-tst_smoke.")), qPrintable(dir));
            QVERIFY(!dir.startsWith(QDir::homePath() + QStringLiteral("/.local/share/makara")));
            QVERIFY(!dir.startsWith(QDir::homePath() + QStringLiteral("/.config/makara")));
        }
        // XDG locations are redirected as well, so a stray QStandardPaths lookup stays inside the sandbox.
        const QString appData = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
        QVERIFY2(appData.startsWith(qEnvironmentVariable("MAKARA_TEST_ROOT")), qPrintable(appData));
        QVERIFY(QDir::tempPath().startsWith(qEnvironmentVariable("MAKARA_TEST_ROOT")));

        QFile probe(QDir(data).filePath(QStringLiteral("probe.txt")));
        QVERIFY(probe.open(QIODevice::WriteOnly));
        QCOMPARE(probe.write("ok"), 2);
    }
};

QTEST_GUILESS_MAIN(TestSmoke)
#include "tst_smoke.moc"
