// SPDX-License-Identifier: GPL-3.0-or-later
// T-003: Fmt (US-034, ADR-008): language-aware numbers and durations follow LanguageManager.
#include "TempDataDir.h"
#include "platform/Fmt.h"
#include "platform/LanguageManager.h"

#include <QDateTime>
#include <QQmlEngine>
#include <QSignalSpy>
#include <QtTest>

#include <limits>
#include <memory>

class TestFmt : public QObject
{
    Q_OBJECT

private slots:
    void init()
    {
        m_dir = std::make_unique<TempDataDir>();
        m_languages = std::make_unique<LanguageManager>(
            LanguageManager::Options{.settingsFile = m_dir->configFilePath(QStringLiteral("makara.conf"))});
        m_fmt = std::make_unique<Fmt>(m_languages.get());
    }

    void cleanup()
    {
        m_fmt.reset();
        m_languages.reset();
        m_dir.reset();
    }

    void speed_data() { languageData(); }
    void speed()
    {
        QFETCH(QString, language);
        m_languages->setLanguage(language);
        const bool tr = language == QLatin1String("tr");
        QCOMPARE(m_fmt->speed(1.3), tr ? QStringLiteral("1,3x") : QStringLiteral("1.3x"));
        QCOMPARE(m_fmt->speed(1.0), tr ? QStringLiteral("1,0x") : QStringLiteral("1.0x"));
        QCOMPARE(m_fmt->speed(0.25), tr ? QStringLiteral("0,25x") : QStringLiteral("0.25x"));
        QCOMPARE(m_fmt->speed(1.2999999), tr ? QStringLiteral("1,3x") : QStringLiteral("1.3x"));
    }

    void signedSeconds_data() { languageData(); }
    void signedSeconds()
    {
        QFETCH(QString, language);
        m_languages->setLanguage(language);
        const bool tr = language == QLatin1String("tr");
        QCOMPARE(m_fmt->signedSeconds(0.3), tr ? QStringLiteral("+0,3 sn") : QStringLiteral("+0.3 s"));
        QCOMPARE(m_fmt->signedSeconds(-1.2), tr ? QStringLiteral("-1,2 sn") : QStringLiteral("-1.2 s"));
        QCOMPARE(m_fmt->signedSeconds(0.0), tr ? QStringLiteral("0,0 sn") : QStringLiteral("0.0 s"));
        QCOMPARE(m_fmt->signedSeconds(-0.04), tr ? QStringLiteral("0,0 sn") : QStringLiteral("0.0 s"));
        QCOMPARE(m_fmt->signedSeconds(60.0), tr ? QStringLiteral("+60,0 sn") : QStringLiteral("+60.0 s"));
    }

    void clock_data() { languageData(); }
    void clock()
    {
        QFETCH(QString, language);
        m_languages->setLanguage(language);
        QCOMPARE(m_fmt->clockPair(1720, 2892), QStringLiteral("00:28:40 / 00:48:12"));
        QCOMPARE(m_fmt->clock(1720), QStringLiteral("00:28:40"));
        QCOMPARE(m_fmt->clock(1720.9), QStringLiteral("00:28:40"));
        QCOMPARE(m_fmt->clock(0), QStringLiteral("00:00:00"));
        QCOMPARE(m_fmt->clock(-5), QStringLiteral("00:00:00"));
        QCOMPARE(m_fmt->clock(std::numeric_limits<double>::quiet_NaN()), QStringLiteral("00:00:00"));
        QCOMPARE(m_fmt->clock(7445), QStringLiteral("02:04:05"));
    }

    void durationMinutes_data() { languageData(); }
    void durationMinutes()
    {
        QFETCH(QString, language);
        m_languages->setLanguage(language);
        const bool tr = language == QLatin1String("tr");
        QCOMPARE(m_fmt->durationMinutes(124), tr ? QStringLiteral("2 sa 4 dk") : QStringLiteral("2 h 4 min"));
        QCOMPARE(m_fmt->durationMinutes(52), tr ? QStringLiteral("52 dk") : QStringLiteral("52 min"));
        QCOMPARE(m_fmt->durationMinutes(120), tr ? QStringLiteral("2 sa") : QStringLiteral("2 h"));
        QCOMPARE(m_fmt->durationMinutes(0), tr ? QStringLiteral("0 dk") : QStringLiteral("0 min"));
    }

    void count_data() { languageData(); }
    void count()
    {
        QFETCH(QString, language);
        m_languages->setLanguage(language);
        const bool tr = language == QLatin1String("tr");
        QCOMPARE(m_fmt->count(1380), tr ? QStringLiteral("1.380") : QStringLiteral("1,380"));
        QCOMPARE(m_fmt->count(42), QStringLiteral("42"));
        QCOMPARE(m_fmt->count(1234567), tr ? QStringLiteral("1.234.567") : QStringLiteral("1,234,567"));
    }

    // T-009: last scan time of a library folder, local time in the language's short format.
    void dateTime_data() { languageData(); }
    void dateTime()
    {
        QFETCH(QString, language);
        m_languages->setLanguage(language);
        const qint64 secs = QDateTime(QDate(2026, 12, 9), QTime(14, 32)).toSecsSinceEpoch();
        const QString text = m_fmt->dateTime(secs);
        QVERIFY2(text.endsWith(m_fmt->timeOfDay(secs)), qPrintable(m_fmt->timeOfDay(secs)));
        if (language == QLatin1String("tr")) {
            QVERIFY2(text.contains(QStringLiteral("9.12.2026")) && text.contains(QStringLiteral("14:32")),
                     qPrintable(text));
        } else {
            QVERIFY2(text.contains(QStringLiteral("12/9/26")) && text.contains(QStringLiteral("2:32")),
                     qPrintable(text));
        }
    }

    // T-005: diagnostics values (frame rate).
    void decimal_data() { languageData(); }
    void decimal()
    {
        QFETCH(QString, language);
        m_languages->setLanguage(language);
        const bool tr = language == QLatin1String("tr");
        QCOMPARE(m_fmt->decimal(23.976, 2), tr ? QStringLiteral("23,98") : QStringLiteral("23.98"));
        QCOMPARE(m_fmt->decimal(1234.5, 1), tr ? QStringLiteral("1234,5") : QStringLiteral("1234.5"));
        QCOMPARE(m_fmt->decimal(24, 0), QStringLiteral("24"));
    }

    void followsLanguageChangesAndForwardsRevision()
    {
        m_languages->setLanguage(QStringLiteral("en"));
        QSignalSpy spy(m_fmt.get(), &Fmt::revisionChanged);
        QCOMPARE(m_fmt->revision(), m_languages->revision());
        m_languages->setLanguage(QStringLiteral("tr"));
        QCOMPARE(spy.count(), 1);
        QCOMPARE(m_fmt->revision(), m_languages->revision());
        QCOMPARE(m_fmt->speed(1.3), QStringLiteral("1,3x"));
        m_languages->setSessionOverride(QStringLiteral("en"));
        QCOMPARE(spy.count(), 2);
        QCOMPARE(m_fmt->speed(1.3), QStringLiteral("1.3x"));
    }

    void singletonUsesCurrentLanguageManager()
    {
        LanguageManager::setCurrent(m_languages.get());
        QQmlEngine engine;
        std::unique_ptr<Fmt> fmt(Fmt::create(&engine, &engine));
        m_languages->setLanguage(QStringLiteral("tr"));
        QCOMPARE(fmt->count(1380), QStringLiteral("1.380"));
        LanguageManager::setCurrent(nullptr);
    }

private:
    static void languageData()
    {
        QTest::addColumn<QString>("language");
        QTest::newRow("tr") << QStringLiteral("tr");
        QTest::newRow("en") << QStringLiteral("en");
    }

    std::unique_ptr<TempDataDir> m_dir;
    std::unique_ptr<LanguageManager> m_languages;
    std::unique_ptr<Fmt> m_fmt;
};

QTEST_GUILESS_MAIN(TestFmt)
#include "tst_fmt.moc"
