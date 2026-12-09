// SPDX-License-Identifier: GPL-3.0-or-later
// QA (T-010, US-034, NFR-13 c/e): Settings > General > interface language across restarts.
// - "System language" is stored as "system", so every start resolves it again from the system locale of that start:
//   Turkish -> tr, any English variant / unsupported (de_DE, fr_FR) / unreadable (C) -> en.
// - A stored explicit choice wins over any system locale.
// - Fmt follows the selection at run time (TR decimal comma, EN decimal point) and announces it with revisionChanged.
#include "TempDataDir.h"
#include "platform/Fmt.h"
#include "platform/LanguageManager.h"

#include <QCoreApplication>
#include <QSettings>
#include <QSignalSpy>
#include <QtTest>

namespace {
LanguageManager::Options optionsFor(const TempDataDir &dir, const QString &systemLocale)
{
    return {.settingsFile = dir.configFilePath(QStringLiteral("makara.conf")), .systemLocale = QLocale(systemLocale)};
}

QString storedChoice(const TempDataDir &dir)
{
    const QSettings stored(dir.configFilePath(QStringLiteral("makara.conf")), QSettings::IniFormat);
    return stored.value(QStringLiteral("ui/language")).toString();
}
} // namespace

class TestSettingsLanguageQa : public QObject
{
    Q_OBJECT

private slots:
    // The user picks "System language" (after another choice), then the system language changes between starts.
    void systemChoiceFollowsTheSystemOfEachStart()
    {
        const TempDataDir dir;
        {
            LanguageManager manager(optionsFor(dir, QStringLiteral("en_US")));
            manager.setLanguage(QStringLiteral("tr"));
            manager.setLanguage(QStringLiteral("system"));
            QCOMPARE(manager.effectiveLanguage(), QStringLiteral("en"));
        }
        QCOMPARE(storedChoice(dir), QStringLiteral("system"));

        const QList<std::pair<QString, QString>> starts = {
            {QStringLiteral("tr_TR"), QStringLiteral("tr")}, {QStringLiteral("de_DE"), QStringLiteral("en")},
            {QStringLiteral("tr_CY"), QStringLiteral("tr")}, {QStringLiteral("en_GB"), QStringLiteral("en")},
            {QStringLiteral("fr_FR"), QStringLiteral("en")}, {QStringLiteral("C"), QStringLiteral("en")},
        };
        for (const auto &[locale, expected] : starts) {
            const LanguageManager manager(optionsFor(dir, locale));
            QVERIFY2(manager.language() == QStringLiteral("system"), qPrintable(locale));
            QVERIFY2(manager.systemLanguage() == expected, qPrintable(locale + " -> " + manager.systemLanguage()));
            QVERIFY2(manager.effectiveLanguage() == expected, qPrintable(locale));
            QCOMPARE(qtTrId("system_language"), expected == QStringLiteral("tr") ? QStringLiteral("Sistem dili")
                                                                                 : QStringLiteral("System language"));
        }
        QCOMPARE(storedChoice(dir), QStringLiteral("system")); // starting does not rewrite the choice
    }

    void explicitChoiceWinsOverEverySystem_data()
    {
        QTest::addColumn<QString>("choice");
        QTest::addColumn<QString>("systemLocale");
        QTest::newRow("tr on en_US") << QStringLiteral("tr") << QStringLiteral("en_US");
        QTest::newRow("tr on de_DE") << QStringLiteral("tr") << QStringLiteral("de_DE");
        QTest::newRow("tr on C") << QStringLiteral("tr") << QStringLiteral("C");
        QTest::newRow("en on tr_TR") << QStringLiteral("en") << QStringLiteral("tr_TR");
    }

    void explicitChoiceWinsOverEverySystem()
    {
        QFETCH(QString, choice);
        QFETCH(QString, systemLocale);
        const TempDataDir dir;
        {
            LanguageManager manager(optionsFor(dir, QStringLiteral("en_US")));
            manager.setLanguage(choice);
        }
        const LanguageManager restarted(optionsFor(dir, systemLocale));
        QCOMPARE(restarted.language(), choice);
        QCOMPARE(restarted.effectiveLanguage(), choice);
        QCOMPARE(qtTrId("nav_home"),
                 choice == QStringLiteral("tr") ? QStringLiteral("Ana sayfa") : QStringLiteral("Home"));
    }

    // NFR-13 (e): the number format switches with the selection, without a restart.
    void fmtFollowsTheSelection()
    {
        const TempDataDir dir;
        LanguageManager manager(optionsFor(dir, QStringLiteral("de_DE")));
        const Fmt fmt(&manager);
        QSignalSpy revision(&fmt, &Fmt::revisionChanged);

        // de_DE system -> English: decimal point, even though German uses a comma.
        QCOMPARE(fmt.speed(1.3), QStringLiteral("1.3x"));
        QCOMPARE(fmt.signedSeconds(0.3), QStringLiteral("+0.3 s"));
        QCOMPARE(fmt.count(1380), QStringLiteral("1,380"));

        manager.setLanguage(QStringLiteral("tr"));
        QVERIFY(revision.size() >= 1);
        QCOMPARE(fmt.speed(1.3), QStringLiteral("1,3x"));
        QCOMPARE(fmt.signedSeconds(0.3), QStringLiteral("+0,3 sn"));
        QCOMPARE(fmt.count(1380), QStringLiteral("1.380"));

        const auto before = revision.size();
        manager.setLanguage(QStringLiteral("system"));
        QVERIFY(revision.size() > before);
        QCOMPARE(fmt.speed(1.25), QStringLiteral("1.25x"));
    }
};

int main(int argc, char *argv[])
{
    const QCoreApplication app(argc, argv);
    TestSettingsLanguageQa test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_settings_language_qa.moc"
