// SPDX-License-Identifier: GPL-3.0-or-later
// T-003: LanguageManager (US-034, ADR-008): system language rule, persisted choice (explicit INI path), --lang
// session override, translator stacking (English base + Turkish overlay) and the English fallback.
#include "TempDataDir.h"
#include "platform/LanguageManager.h"

#include <QFile>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QRegularExpression>
#include <QSet>
#include <QSettings>
#include <QSignalSpy>
#include <QtTest>

#include <memory>

namespace {
// Builds a manager whose settings live in the test's temporary profile.
LanguageManager::Options optionsFor(const TempDataDir &dir, const QLocale &system = QLocale(QStringLiteral("en_US")))
{
    return {.settingsFile = dir.configFilePath(QStringLiteral("makara.conf")), .systemLocale = system};
}

// IDs of a .ts file; `numerus` receives the IDs of plural messages.
QStringList idsIn(const QString &tsFile, QSet<QString> *numerus = nullptr)
{
    QFile file(tsFile);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    QStringList ids;
    static const QRegularExpression re(QStringLiteral("<message id=\"([^\"]+)\"( numerus=\"yes\")?"));
    auto it = re.globalMatch(QString::fromUtf8(file.readAll()));
    while (it.hasNext()) {
        const QRegularExpressionMatch match = it.next();
        ids.append(match.captured(1));
        if (numerus != nullptr && match.hasCaptured(2)) {
            numerus->insert(match.captured(1));
        }
    }
    return ids;
}
} // namespace

class TestLanguageManager : public QObject
{
    Q_OBJECT

private slots:
    void systemLanguageRule_data()
    {
        QTest::addColumn<QString>("localeName");
        QTest::addColumn<QString>("expected");
        QTest::newRow("tr_TR") << QStringLiteral("tr_TR") << QStringLiteral("tr");
        QTest::newRow("tr") << QStringLiteral("tr") << QStringLiteral("tr");
        QTest::newRow("en_US") << QStringLiteral("en_US") << QStringLiteral("en");
        QTest::newRow("en_GB") << QStringLiteral("en_GB") << QStringLiteral("en");
        QTest::newRow("de_DE") << QStringLiteral("de_DE") << QStringLiteral("en");
        QTest::newRow("C") << QStringLiteral("C") << QStringLiteral("en");
        QTest::newRow("empty") << QString() << QStringLiteral("en");
    }

    void systemLanguageRule()
    {
        QFETCH(QString, localeName);
        QFETCH(QString, expected);
        QCOMPARE(LanguageManager::languageForLocaleName(localeName), expected);

        // The same rule decides the effective language when the setting is "system" (the default).
        const TempDataDir dir;
        const LanguageManager manager(optionsFor(dir, localeName.isEmpty() ? QLocale::c() : QLocale(localeName)));
        QCOMPARE(manager.language(), QStringLiteral("system"));
        QCOMPARE(manager.effectiveLanguage(), expected);
    }

    void localeFollowsEffectiveLanguage()
    {
        const TempDataDir dir;
        LanguageManager manager(optionsFor(dir));
        manager.setLanguage(QStringLiteral("tr"));
        QCOMPARE(manager.locale().language(), QLocale::Turkish);
        QCOMPARE(manager.locale().decimalPoint(), QStringLiteral(","));
        manager.setLanguage(QStringLiteral("en"));
        QCOMPARE(manager.locale().language(), QLocale::English);
        QCOMPARE(manager.locale().decimalPoint(), QStringLiteral("."));
    }

    void readsStoredChoiceFromExplicitIniFile()
    {
        const TempDataDir dir;
        {
            QSettings settings(dir.configFilePath(QStringLiteral("makara.conf")), QSettings::IniFormat);
            settings.setValue(QStringLiteral("ui/language"), QStringLiteral("tr"));
        }
        const LanguageManager manager(optionsFor(dir));
        QCOMPARE(manager.language(), QStringLiteral("tr"));
        QCOMPARE(manager.effectiveLanguage(), QStringLiteral("tr"));
    }

    void unknownStoredValueFallsBackToSystem()
    {
        const TempDataDir dir;
        {
            QSettings settings(dir.configFilePath(QStringLiteral("makara.conf")), QSettings::IniFormat);
            settings.setValue(QStringLiteral("ui/language"), QStringLiteral("klingon"));
        }
        const LanguageManager manager(optionsFor(dir, QLocale(QStringLiteral("tr_TR"))));
        QCOMPARE(manager.language(), QStringLiteral("system"));
        QCOMPARE(manager.effectiveLanguage(), QStringLiteral("tr"));
    }

    void setLanguagePersistsAndNotifies()
    {
        const TempDataDir dir;
        LanguageManager manager(optionsFor(dir));
        QSignalSpy languageSpy(&manager, &LanguageManager::languageChanged);
        QSignalSpy effectiveSpy(&manager, &LanguageManager::effectiveLanguageChanged);
        QSignalSpy revisionSpy(&manager, &LanguageManager::revisionChanged);
        const int before = manager.revision();

        manager.setLanguage(QStringLiteral("tr"));
        QCOMPARE(manager.language(), QStringLiteral("tr"));
        QCOMPARE(manager.effectiveLanguage(), QStringLiteral("tr"));
        QCOMPARE(languageSpy.count(), 1);
        QCOMPARE(effectiveSpy.count(), 1);
        QCOMPARE(revisionSpy.count(), 1);
        QVERIFY(manager.revision() > before);

        // Written to the explicit INI file (ADR-003: <config>/makara.conf), not to a default QSettings location.
        const QSettings settings(dir.configFilePath(QStringLiteral("makara.conf")), QSettings::IniFormat);
        QCOMPARE(settings.value(QStringLiteral("ui/language")).toString(), QStringLiteral("tr"));

        // A new manager (next start) reads it back.
        const LanguageManager next(optionsFor(dir));
        QCOMPARE(next.language(), QStringLiteral("tr"));
    }

    void revisionGrowsOnEveryChange()
    {
        const TempDataDir dir;
        LanguageManager manager(optionsFor(dir, QLocale(QStringLiteral("tr_TR"))));
        QCOMPARE(manager.effectiveLanguage(), QStringLiteral("tr"));
        int revision = manager.revision();

        manager.setLanguage(QStringLiteral("tr")); // system -> tr: same effective language, still a change
        QVERIFY(manager.revision() > revision);
        revision = manager.revision();

        manager.setLanguage(QStringLiteral("en"));
        QVERIFY(manager.revision() > revision);
        revision = manager.revision();

        manager.setLanguage(QStringLiteral("en")); // no change
        QCOMPARE(manager.revision(), revision);

        manager.setLanguage(QStringLiteral("system"));
        QCOMPARE(manager.effectiveLanguage(), QStringLiteral("tr"));
        QVERIFY(manager.revision() > revision);
    }

    void rejectsUnsupportedLanguage()
    {
        const TempDataDir dir;
        LanguageManager manager(optionsFor(dir));
        manager.setLanguage(QStringLiteral("en"));
        const int revision = manager.revision();
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(QStringLiteral("unsupported language")));
        manager.setLanguage(QStringLiteral("de"));
        QCOMPARE(manager.language(), QStringLiteral("en"));
        QCOMPARE(manager.revision(), revision);
    }

    void sessionOverrideIsNotPersisted()
    {
        const TempDataDir dir;
        LanguageManager manager(optionsFor(dir));
        manager.setLanguage(QStringLiteral("en"));

        manager.setSessionOverride(QStringLiteral("tr")); // --lang=tr
        QCOMPARE(manager.effectiveLanguage(), QStringLiteral("tr"));
        QCOMPARE(manager.language(), QStringLiteral("en"));
        QCOMPARE(qtTrId("nav_home"), QStringLiteral("Ana sayfa"));

        const QSettings settings(dir.configFilePath(QStringLiteral("makara.conf")), QSettings::IniFormat);
        QCOMPARE(settings.value(QStringLiteral("ui/language")).toString(), QStringLiteral("en"));
        const LanguageManager next(optionsFor(dir));
        QCOMPARE(next.effectiveLanguage(), QStringLiteral("en"));
    }

    void explicitChoiceReplacesSessionOverride()
    {
        const TempDataDir dir;
        LanguageManager manager(optionsFor(dir));
        manager.setSessionOverride(QStringLiteral("tr"));
        manager.setLanguage(QStringLiteral("en"));
        QCOMPARE(manager.effectiveLanguage(), QStringLiteral("en"));
    }

    void switchesTranslationsAtRunTime()
    {
        const TempDataDir dir;
        LanguageManager manager(optionsFor(dir));
        manager.setLanguage(QStringLiteral("tr"));
        QCOMPARE(qtTrId("nav_home"), QStringLiteral("Ana sayfa"));
        QCOMPARE(qtTrId("app_name"), QStringLiteral("Makara"));
        manager.setLanguage(QStringLiteral("en"));
        QCOMPARE(qtTrId("nav_home"), QStringLiteral("Home"));
        manager.setLanguage(QStringLiteral("tr"));
        QCOMPARE(qtTrId("nav_home"), QStringLiteral("Ana sayfa"));
    }

    void pluralForms()
    {
        const TempDataDir dir;
        LanguageManager manager(optionsFor(dir));
        manager.setLanguage(QStringLiteral("en"));
        QCOMPARE(qtTrId("ep_count", 1), QStringLiteral("1 episode"));
        QCOMPARE(qtTrId("ep_count", 3), QStringLiteral("3 episodes"));
        manager.setLanguage(QStringLiteral("tr"));
        QCOMPARE(qtTrId("ep_count", 1), QStringLiteral("1 bölüm"));
        QCOMPARE(qtTrId("ep_count", 3), QStringLiteral("3 bölüm"));
    }

    void placeholdersAreNumbered()
    {
        const TempDataDir dir;
        LanguageManager manager(optionsFor(dir));
        manager.setLanguage(QStringLiteral("tr"));
        QCOMPARE(qtTrId("season_ep_title").arg(2).arg(5).arg(QStringLiteral("Kuyu")), QStringLiteral("S2 B5 · Kuyu"));
        manager.setLanguage(QStringLiteral("en"));
        QCOMPARE(qtTrId("season_ep_title").arg(2).arg(5).arg(QStringLiteral("Well")), QStringLiteral("S2 E5 · Well"));
    }

    // TR translation missing -> English text; the ID itself never shows.
    void missingTurkishFallsBackToEnglish()
    {
        const TempDataDir dir;
        LanguageManager::Options options = optionsFor(dir);
        options.translationsDir = QStringLiteral(MAKARA_TEST_I18N_DIR);
        LanguageManager manager(options);

        manager.setLanguage(QStringLiteral("tr"));
        QCOMPARE(qtTrId("nav_home"), QStringLiteral("Ana sayfa")); // the Turkish catalog is active
        QCOMPARE(qtTrId("test_en_only"), QStringLiteral("English only"));
        manager.setLanguage(QStringLiteral("en"));
        QCOMPARE(qtTrId("test_en_only"), QStringLiteral("English only"));
    }

    // Every ID of the shipped catalogs resolves to text (never to its own name) in both languages.
    void noIdIsShownAsItsName()
    {
        QSet<QString> numerus;
        const QStringList ids = idsIn(QStringLiteral(MAKARA_EN_TS), &numerus);
        QVERIFY(numerus.contains(QStringLiteral("ep_count")));
        QVERIFY2(ids.size() > 250, qPrintable(QString::number(ids.size())));
        QCOMPARE(idsIn(QStringLiteral(MAKARA_TR_TS)).size(), ids.size());

        const TempDataDir dir;
        LanguageManager manager(optionsFor(dir));
        for (const QString &language : {QStringLiteral("tr"), QStringLiteral("en")}) {
            manager.setLanguage(language);
            for (const QString &id : ids) {
                const QByteArray utf8 = id.toUtf8();
                const QString text = qtTrId(utf8.constData(), numerus.contains(id) ? 2 : -1);
                QVERIFY2(!text.isEmpty() && text != id, qPrintable(language + QLatin1Char(':') + id));
            }
        }
    }

    void retranslatesAttachedEngines()
    {
        const TempDataDir dir;
        LanguageManager manager(optionsFor(dir));
        manager.setLanguage(QStringLiteral("en"));
        QQmlEngine engine;
        manager.attachEngine(&engine);
        manager.attachEngine(&engine); // attached once
        // QQmlEngine::retranslate() refreshes every qsTrId binding; observe it through a QML object.
        QQmlComponent component(&engine);
        component.setData("import QtQml\nQtObject { property string t: qsTrId(\"nav_home\") }", QUrl());
        std::unique_ptr<QObject> object(component.create());
        QVERIFY2(object, qPrintable(component.errorString()));
        QCOMPARE(object->property("t").toString(), QStringLiteral("Home"));
        manager.setLanguage(QStringLiteral("tr"));
        QCOMPARE(object->property("t").toString(), QStringLiteral("Ana sayfa"));
    }

    void destroyedEnginesAreSkipped()
    {
        const TempDataDir dir;
        LanguageManager manager(optionsFor(dir));
        {
            QQmlEngine engine;
            manager.attachEngine(&engine);
        }
        manager.setLanguage(QStringLiteral("tr")); // must not touch the dead engine
        QCOMPARE(manager.effectiveLanguage(), QStringLiteral("tr"));
    }

    void currentAndSingletonCreate()
    {
        const TempDataDir dir;
        LanguageManager manager(optionsFor(dir));
        LanguageManager::setCurrent(&manager);
        QQmlEngine engine;
        QCOMPARE(LanguageManager::create(&engine, &engine), &manager);
        QCOMPARE(QQmlEngine::objectOwnership(&manager), QQmlEngine::CppOwnership);
        LanguageManager::setCurrent(nullptr);
    }
};

QTEST_GUILESS_MAIN(TestLanguageManager)
#include "tst_language_manager.moc"
