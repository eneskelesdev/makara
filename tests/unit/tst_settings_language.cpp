// SPDX-License-Identifier: GPL-3.0-or-later
// T-010 (US-034): Settings > General > interface language, C++ side.
// - The process runs with LANG=de_DE.UTF-8 (set in main() before QCoreApplication, and by CTest): the system locale is
//   German, which the app does not support, so "system" resolves to English; a stored "tr" choice still opens in
//   Turkish after a restart.
// - LanguageManager.languageChanged is emitted for every new choice (T-031 refreshes metadata on it).
// - The radio rows' data: systemLanguage and the untranslated native language names.
#include "TempDataDir.h"
#include "platform/LanguageManager.h"

#include <QCoreApplication>
#include <QSettings>
#include <QSignalSpy>
#include <QtTest>

namespace {
LanguageManager::Options profileOptions(const TempDataDir &dir)
{
    // systemLocale keeps its default, QLocale::system(): the process locale (de_DE).
    return {.settingsFile = dir.configFilePath(QStringLiteral("makara.conf"))};
}
} // namespace

class TestSettingsLanguage : public QObject
{
    Q_OBJECT

private slots:
    void systemLocaleIsGerman() { QCOMPARE(QLocale::system().language(), QLocale::German); }

    void defaultChoiceIsSystem()
    {
        const TempDataDir dir;
        const LanguageManager manager(profileOptions(dir));
        QCOMPARE(manager.language(), QStringLiteral("system"));
        QCOMPARE(manager.systemLanguage(), QStringLiteral("en")); // German is unsupported -> English (T-003 rule)
        QCOMPARE(manager.effectiveLanguage(), QStringLiteral("en"));
    }

    // Acceptance: with LANG=de_DE.UTF-8 a profile where Turkish was selected opens in Turkish.
    void turkishChoiceSurvivesRestartOnGermanSystem()
    {
        const TempDataDir dir;
        {
            LanguageManager manager(profileOptions(dir));
            QCOMPARE(manager.effectiveLanguage(), QStringLiteral("en"));
            manager.setLanguage(QStringLiteral("tr"));
        }
        const QSettings stored(dir.configFilePath(QStringLiteral("makara.conf")), QSettings::IniFormat);
        QCOMPARE(stored.value(QStringLiteral("ui/language")).toString(), QStringLiteral("tr"));

        const LanguageManager restarted(profileOptions(dir));
        QCOMPARE(restarted.language(), QStringLiteral("tr"));
        QCOMPARE(restarted.effectiveLanguage(), QStringLiteral("tr"));
        QCOMPARE(qtTrId("nav_home"), QStringLiteral("Ana sayfa"));
        QCOMPARE(qtTrId("system_language"), QStringLiteral("Sistem dili"));
    }

    void englishAndSystemChoicesSurviveRestart()
    {
        const TempDataDir dir;
        {
            LanguageManager manager(profileOptions(dir));
            manager.setLanguage(QStringLiteral("en"));
        }
        {
            LanguageManager manager(profileOptions(dir));
            QCOMPARE(manager.language(), QStringLiteral("en"));
            QCOMPARE(qtTrId("nav_home"), QStringLiteral("Home"));
            manager.setLanguage(QStringLiteral("tr"));
            manager.setLanguage(QStringLiteral("system"));
        }
        const LanguageManager restarted(profileOptions(dir));
        QCOMPARE(restarted.language(), QStringLiteral("system"));
        QCOMPARE(restarted.effectiveLanguage(), QStringLiteral("en"));
    }

    void languageChangedIsEmittedForEveryNewChoice()
    {
        const TempDataDir dir;
        LanguageManager manager(profileOptions(dir));
        QSignalSpy changed(&manager, &LanguageManager::languageChanged);
        QSignalSpy effective(&manager, &LanguageManager::effectiveLanguageChanged);

        manager.setLanguage(QStringLiteral("tr"));
        QCOMPARE(changed.size(), 1);
        QCOMPARE(effective.size(), 1);
        manager.setLanguage(QStringLiteral("tr")); // same choice: no signal
        QCOMPARE(changed.size(), 1);
        manager.setLanguage(QStringLiteral("en"));
        QCOMPARE(changed.size(), 2);
        // "system" resolves to English here: the choice changes (signal), the effective language does not.
        manager.setLanguage(QStringLiteral("system"));
        QCOMPARE(changed.size(), 3);
        QCOMPARE(effective.size(), 2);
        manager.setLanguage(QStringLiteral("de")); // unsupported: ignored
        QCOMPARE(changed.size(), 3);
        QCOMPARE(manager.language(), QStringLiteral("system"));
    }

    void systemLanguageIgnoresTheChoice()
    {
        const TempDataDir dir;
        LanguageManager turkishSystem({.settingsFile = dir.configFilePath(QStringLiteral("makara.conf")),
                                       .systemLocale = QLocale(QStringLiteral("tr_TR"))});
        QCOMPARE(turkishSystem.systemLanguage(), QStringLiteral("tr"));
        turkishSystem.setLanguage(QStringLiteral("en"));
        QCOMPARE(turkishSystem.systemLanguage(), QStringLiteral("tr"));
        QCOMPARE(turkishSystem.effectiveLanguage(), QStringLiteral("en"));
    }

    // Language names are shown in their own language whatever the interface language is.
    void nativeLanguageNamesAreNotTranslated()
    {
        const TempDataDir dir;
        LanguageManager manager(profileOptions(dir));
        for (const QString &ui : {QStringLiteral("tr"), QStringLiteral("en")}) {
            manager.setLanguage(ui);
            QCOMPARE(manager.nativeLanguageName(QStringLiteral("tr")), QStringLiteral("Türkçe"));
            QCOMPARE(manager.nativeLanguageName(QStringLiteral("en")), QStringLiteral("English"));
            QCOMPARE(manager.nativeLanguageName(QStringLiteral("system")), QString());
            QCOMPARE(manager.nativeLanguageName(QStringLiteral("de")), QString());
        }
    }
};

int main(int argc, char *argv[])
{
    // The system locale is read once, when first used: fix it before anything touches QLocale.
    qputenv("LANG", "de_DE.UTF-8");
    for (const char *name :
         {"LC_ALL", "LC_NUMERIC", "LC_TIME", "LC_MONETARY", "LC_MESSAGES", "LC_COLLATE", "LANGUAGE"}) {
        qunsetenv(name);
    }
    const QCoreApplication app(argc, argv);
    TestSettingsLanguage test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_settings_language.moc"
