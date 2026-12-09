// SPDX-License-Identifier: GPL-3.0-or-later
// QA (T-046): after the QML_FOREIGN move, the Makara QML module still exposes LanguageManager and Fmt as singletons:
// the types are registered under their old names, the LanguageManager singleton is the installed instance
// (LanguageManager::current()), Fmt follows it, and a `{ Fmt.revision; return ... }` binding re-evaluates on change.
#include "TempDataDir.h"
#include "platform/Fmt.h"
#include "platform/LanguageManager.h"

#include <QQmlComponent>
#include <QQmlEngine>
#include <QQmlExtensionPlugin>
#include <QtTest>

#include <memory>

Q_IMPORT_QML_PLUGIN(MakaraPlugin)

class TestQmlPlatformSingletons : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        m_languages = std::make_unique<LanguageManager>(
            LanguageManager::Options{.settingsFile = m_dir.configFilePath(QStringLiteral("makara.conf"))});
        LanguageManager::setCurrent(m_languages.get());
    }

    void cleanupTestCase()
    {
        LanguageManager::setCurrent(nullptr);
        m_languages.reset();
    }

    void typesAreRegisteredUnderTheirNames()
    {
        QQmlEngine engine; // loads the module registrations
        QQmlComponent probe(&engine);
        probe.setData("import Makara\nimport QtQml\nQtObject {}", QUrl());
        QVERIFY2(probe.isReady(), qPrintable(probe.errorString()));
        QVERIFY(qmlTypeId("Makara", 1, 0, "LanguageManager") >= 0);
        QVERIFY(qmlTypeId("Makara", 1, 0, "Fmt") >= 0);
        // The registration structs themselves are not QML names.
        QCOMPARE(qmlTypeId("Makara", 1, 0, "LanguageManagerRegistration"), -1);
        QCOMPARE(qmlTypeId("Makara", 1, 0, "FmtRegistration"), -1);
    }

    void languageManagerSingletonIsTheInstalledInstance()
    {
        QQmlEngine engine;
        auto *fromQml = engine.singletonInstance<LanguageManager *>("Makara", "LanguageManager");
        QCOMPARE(fromQml, m_languages.get());
        QCOMPARE(QJSEngine::objectOwnership(fromQml), QJSEngine::CppOwnership);
        auto *fmt = engine.singletonInstance<Fmt *>("Makara", "Fmt");
        QVERIFY(fmt != nullptr);
    }

    void qmlBindingsFollowLanguageChanges()
    {
        QQmlEngine engine;
        m_languages->attachEngine(&engine);
        m_languages->setLanguage(QStringLiteral("tr"));
        QQmlComponent component(&engine);
        component.setData("import QtQml\nimport Makara\nQtObject {\n"
                          "    property string lang: LanguageManager.effectiveLanguage\n"
                          "    property string speed: { Fmt.revision; return Fmt.decimal(23.976, 2) }\n"
                          "    function switchTo(l) { LanguageManager.setLanguage(l) }\n"
                          "}",
                          QUrl());
        std::unique_ptr<QObject> obj(component.create());
        QVERIFY2(obj, qPrintable(component.errorString()));
        QCOMPARE(obj->property("lang").toString(), QStringLiteral("tr"));
        QCOMPARE(obj->property("speed").toString(), QStringLiteral("23,98"));

        QMetaObject::invokeMethod(obj.get(), "switchTo", Q_ARG(QVariant, QStringLiteral("en")));
        QCOMPARE(m_languages->effectiveLanguage(), QStringLiteral("en")); // QML call reaches the C++ instance
        QCOMPARE(obj->property("lang").toString(), QStringLiteral("en"));
        QCOMPARE(obj->property("speed").toString(), QStringLiteral("23.98"));
    }

private:
    TempDataDir m_dir;
    std::unique_ptr<LanguageManager> m_languages;
};

QTEST_GUILESS_MAIN(TestQmlPlatformSingletons)
#include "tst_qml_platform_singletons.moc"
