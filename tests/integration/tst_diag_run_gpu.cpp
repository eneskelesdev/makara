// SPDX-License-Identifier: GPL-3.0-or-later
// T-005 (`gpu`, excluded from the default run): the real application with --diag-run in the graphical session.
// Run with: ctest --test-dir build/dev -L gpu --output-on-failure
#include "MediaFixtures.h"

#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QtTest>

class TestDiagRunGpu : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        const QString platform = QGuiApplication::platformName();
        if (platform == u"offscreen" || platform == u"minimal") {
            QSKIP("gpu tests need a graphical session (WAYLAND_DISPLAY or DISPLAY)");
        }
        MAKARA_REQUIRE_MEDIA_FIXTURES();
    }

    // short_5s.mp4, --diag-run=3: exit code 0, one JSON line, first frame within 1.5 s (NFR-01), GL info present.
    void diagRunReportsFirstFrameWithinBudget()
    {
        QProcess process;
        process.setProcessChannelMode(QProcess::SeparateChannels);
        process.start(QStringLiteral(MAKARA_EXECUTABLE),
                      {QStringLiteral("--diag-run=3"), MediaFixtures::path(QStringLiteral("short_5s.mp4"))});
        QVERIFY2(process.waitForStarted(5000), qPrintable(process.errorString()));
        QVERIFY2(process.waitForFinished(30000), "makara --diag-run=3 did not exit within 30 s");
        const QByteArray stderrText = process.readAllStandardError();
        QCOMPARE(process.exitStatus(), QProcess::NormalExit);
        QVERIFY2(process.exitCode() == 0, stderrText.constData());

        const QList<QByteArray> lines = process.readAllStandardOutput().trimmed().split('\n');
        QJsonParseError error{};
        const QJsonDocument document = QJsonDocument::fromJson(lines.constLast(), &error);
        QVERIFY2(error.error == QJsonParseError::NoError && document.isObject(), lines.constLast().constData());
        const QJsonObject json = document.object();
        qInfo().noquote() << "diag-run:" << lines.constLast();

        const qint64 firstFrameMs = json.value(u"firstFrameMs").toInteger(-1);
        QVERIFY2(firstFrameMs >= 0, "no first frame measured");
        QVERIFY2(firstFrameMs <= 1500, qPrintable(QStringLiteral("firstFrameMs = %1").arg(firstFrameMs)));
        QCOMPARE(json.value(u"end").toString(), QStringLiteral("timer"));
        QCOMPARE(json.value(u"width").toInt(), 320);
        QCOMPARE(json.value(u"height").toInt(), 240);
        QVERIFY(!json.value(u"glVendor").toString().isEmpty());
        QVERIFY(!json.value(u"glRenderer").toString().isEmpty());
        QVERIFY(!json.value(u"hwdecCurrent").toString().isEmpty());
        QCOMPARE(json.value(u"platform").toString(), QGuiApplication::platformName());
    }
};

int main(int argc, char *argv[])
{
    // Without any display server, fall back to offscreen so the test can report SKIP instead of aborting.
    if (!qEnvironmentVariableIsSet("QT_QPA_PLATFORM") && !qEnvironmentVariableIsSet("WAYLAND_DISPLAY") &&
        !qEnvironmentVariableIsSet("DISPLAY")) {
        qputenv("QT_QPA_PLATFORM", "offscreen");
    }
    QGuiApplication app(argc, argv);
    TestDiagRunGpu test;
    QTEST_SET_MAIN_SOURCE_PATH
    return QTest::qExec(&test, argc, argv);
}

#include "tst_diag_run_gpu.moc"
