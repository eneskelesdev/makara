// SPDX-License-Identifier: GPL-3.0-or-later
// T-004: hwdec priority --hwdec= > MAKARA_HWDEC > auto-safe (ADR-002).
#include "player/HwdecConfig.h"

#include <QtTest>

class TestHwdecConfig : public QObject
{
    Q_OBJECT

private slots:
    void cleanup()
    {
        HwdecConfig::setCommandLineValue({});
        qunsetenv("MAKARA_HWDEC");
    }

    void resolve_data()
    {
        QTest::addColumn<QString>("commandLine");
        QTest::addColumn<QString>("environment");
        QTest::addColumn<QString>("expected");
        QTest::newRow("nothing -> default") << QString() << QString() << QStringLiteral("auto-safe");
        QTest::newRow("environment only") << QString() << QStringLiteral("vaapi") << QStringLiteral("vaapi");
        QTest::newRow("command line only") << QStringLiteral("nvdec") << QString() << QStringLiteral("nvdec");
        QTest::newRow("command line beats environment")
            << QStringLiteral("nvdec-copy") << QStringLiteral("vaapi") << QStringLiteral("nvdec-copy");
        QTest::newRow("blank command line falls through")
            << QStringLiteral("  ") << QStringLiteral("no") << QStringLiteral("no");
        QTest::newRow("blank environment falls through")
            << QString() << QStringLiteral(" ") << QStringLiteral("auto-safe");
        QTest::newRow("values are trimmed") << QStringLiteral(" vaapi ") << QString() << QStringLiteral("vaapi");
    }

    void resolve()
    {
        QFETCH(QString, commandLine);
        QFETCH(QString, environment);
        QFETCH(QString, expected);
        QCOMPARE(HwdecConfig::resolve(commandLine, environment), expected);
    }

    void effectiveReadsEnvironmentAndCommandLine()
    {
        QCOMPARE(HwdecConfig::effective(), QStringLiteral("auto-safe"));

        qputenv("MAKARA_HWDEC", "vaapi");
        QCOMPARE(HwdecConfig::effective(), QStringLiteral("vaapi"));

        HwdecConfig::setCommandLineValue(QStringLiteral("nvdec"));
        QCOMPARE(HwdecConfig::commandLineValue(), QStringLiteral("nvdec"));
        QCOMPARE(HwdecConfig::effective(), QStringLiteral("nvdec"));

        HwdecConfig::setCommandLineValue({});
        QCOMPARE(HwdecConfig::effective(), QStringLiteral("vaapi"));
    }
};

QTEST_GUILESS_MAIN(TestHwdecConfig)
#include "tst_hwdec_config.moc"
