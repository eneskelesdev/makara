// SPDX-License-Identifier: GPL-3.0-or-later
// T-003: command line parsing (--lang=tr|en); T-004 --hwdec; T-005 --diag-run.
#include "CommandLine.h"

#include <QtTest>

class TestCommandLine : public QObject
{
    Q_OBJECT

private slots:
    void noArguments()
    {
        const auto options = parseCommandLine({QStringLiteral("makara")});
        QVERIFY(options.has_value());
        QVERIFY(options->language.isEmpty());
        QVERIFY(options->positional.isEmpty());
    }

    void languageOption_data()
    {
        QTest::addColumn<QStringList>("arguments");
        QTest::addColumn<QString>("language");
        QTest::newRow("--lang=tr") << QStringList{QStringLiteral("--lang=tr")} << QStringLiteral("tr");
        QTest::newRow("--lang=en") << QStringList{QStringLiteral("--lang=en")} << QStringLiteral("en");
        QTest::newRow("--lang en") << QStringList{QStringLiteral("--lang"), QStringLiteral("en")}
                                   << QStringLiteral("en");
        QTest::newRow("-lang=tr") << QStringList{QStringLiteral("-lang=tr")} << QStringLiteral("tr");
    }

    void languageOption()
    {
        QFETCH(QStringList, arguments);
        QFETCH(QString, language);
        arguments.prepend(QStringLiteral("makara"));
        const auto options = parseCommandLine(arguments);
        QVERIFY2(options.has_value(), qPrintable(options ? QString() : options.error()));
        QCOMPARE(options->language, language);
    }

    void rejectsUnsupportedLanguage()
    {
        const auto options = parseCommandLine({QStringLiteral("makara"), QStringLiteral("--lang=de")});
        QVERIFY(!options.has_value());
        QVERIFY(options.error().contains(QLatin1String("--lang")));
    }

    void rejectsMissingValueAndUnknownOptions()
    {
        QVERIFY(!parseCommandLine({QStringLiteral("makara"), QStringLiteral("--lang")}).has_value());
        QVERIFY(!parseCommandLine({QStringLiteral("makara"), QStringLiteral("--nope")}).has_value());
    }

    void keepsPositionalArguments()
    {
        const auto options =
            parseCommandLine({QStringLiteral("makara"), QStringLiteral("--lang=en"), QStringLiteral("/x/film.mkv")});
        QVERIFY(options.has_value());
        QCOMPARE(options->positional, QStringList{QStringLiteral("/x/film.mkv")});
    }

    // T-004: --hwdec=<value> (HwdecConfig gives it priority over MAKARA_HWDEC).
    void hwdecOption()
    {
        QVERIFY(parseCommandLine({QStringLiteral("makara")})->hwdec.isEmpty());
        const auto options = parseCommandLine(
            {QStringLiteral("makara"), QStringLiteral("--hwdec=nvdec-copy"), QStringLiteral("/x/film.mkv")});
        QVERIFY(options.has_value());
        QCOMPARE(options->hwdec, QStringLiteral("nvdec-copy"));
        QCOMPARE(options->positional, QStringList{QStringLiteral("/x/film.mkv")});
        QCOMPARE(parseCommandLine({QStringLiteral("makara"), QStringLiteral("--hwdec"), QStringLiteral("no")})->hwdec,
                 QStringLiteral("no"));
    }

    // T-005: --diag-run=<seconds> <video>.
    void diagRunOption()
    {
        QCOMPARE(parseCommandLine({QStringLiteral("makara"), QStringLiteral("/x/film.mkv")})->diagRunSeconds, 0);
        const auto options = parseCommandLine(
            {QStringLiteral("makara"), QStringLiteral("--diag-run=60"), QStringLiteral("/x/film.mkv")});
        QVERIFY2(options.has_value(), qPrintable(options ? QString() : options.error()));
        QCOMPARE(options->diagRunSeconds, 60);
        QCOMPARE(options->positional, QStringList{QStringLiteral("/x/film.mkv")});
        const auto spaced = parseCommandLine(
            {QStringLiteral("makara"), QStringLiteral("--diag-run"), QStringLiteral("3"), QStringLiteral("/x/a.mp4")});
        QVERIFY(spaced.has_value());
        QCOMPARE(spaced->diagRunSeconds, 3);
    }

    void rejectsBadDiagRun_data()
    {
        QTest::addColumn<QStringList>("arguments");
        QTest::newRow("zero") << QStringList{QStringLiteral("--diag-run=0"), QStringLiteral("/x/film.mkv")};
        QTest::newRow("negative") << QStringList{QStringLiteral("--diag-run=-5"), QStringLiteral("/x/film.mkv")};
        QTest::newRow("not a number") << QStringList{QStringLiteral("--diag-run=abc"), QStringLiteral("/x/film.mkv")};
        QTest::newRow("no file") << QStringList{QStringLiteral("--diag-run=5")};
    }

    void rejectsBadDiagRun()
    {
        QFETCH(QStringList, arguments);
        arguments.prepend(QStringLiteral("makara"));
        const auto options = parseCommandLine(arguments);
        QVERIFY(!options.has_value());
        QVERIFY(options.error().contains(QLatin1String("--diag-run")));
    }

    void rejectsEmptyHwdec()
    {
        const auto options = parseCommandLine({QStringLiteral("makara"), QStringLiteral("--hwdec=")});
        QVERIFY(!options.has_value());
        QVERIFY(options.error().contains(QLatin1String("--hwdec")));
    }
};

QTEST_GUILESS_MAIN(TestCommandLine)
#include "tst_command_line.moc"
