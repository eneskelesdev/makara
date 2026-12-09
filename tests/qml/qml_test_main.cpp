// SPDX-License-Identifier: GPL-3.0-or-later
// Qt Quick Test entry point shared by all QML tests (makara_add_qml_test). Each test executable runs one QML file,
// given at compile time as QUICK_TEST_SOURCE_DIR (override with -input <file-or-dir>).
#include "FakePlayerEngine.h"
#include "QmlTestEnvironment.h"
#include "TestAppContext.h"

#include <QJSEngine>
#include <QQmlEngine>
#include <QQmlExtensionPlugin>
#include <QtQuickTest>

#include <memory>

Q_IMPORT_QML_PLUGIN(MakaraPlugin)

class QmlTestSetup : public QObject
{
    Q_OBJECT

public slots:
    // Called once per QML engine (one per test file), before the file is loaded.
    void qmlEngineAvailable(QQmlEngine *engine)
    {
        // The module is linked statically (MakaraPlugin); the build-tree import path also lets qmldir-relative
        // lookups (and future non-static helper modules) resolve exactly as in the application.
        engine->addImportPath(QStringLiteral(MAKARA_QML_IMPORT_DIR));
        // Scriptable fakes for QML tests: `import MakaraTest` -> FakePlayerEngine { id: engine }.
        qmlRegisterType<FakePlayerEngine>("MakaraTest", 1, 0, "FakePlayerEngine");
        // `TestEnv`: the current TestAppContext's fakes (FakeVolumeSource, scratch directories).
        qmlRegisterSingletonType<QmlTestEnvironment>(
            "MakaraTest", 1, 0, "TestEnv", [](QQmlEngine *, QJSEngine *) -> QObject * {
                QmlTestEnvironment *env = &TestAppContext::current()->environment();
                QJSEngine::setObjectOwnership(env, QJSEngine::CppOwnership);
                return env;
            });
        m_context.reset(); // the old context must unregister before the new one becomes current
        m_context = std::make_unique<TestAppContext>(engine);
    }

    void cleanupTestCase() { m_context.reset(); }

private:
    std::unique_ptr<TestAppContext> m_context;
};

QUICK_TEST_MAIN_WITH_SETUP(makara, QmlTestSetup)

#include "qml_test_main.moc"
