// SPDX-License-Identifier: GPL-3.0-or-later
// T-009: AppContext (composition root, ADR-010): createDefault() opens the profile (data directories + migrated
// database in MAKARA_DATA_DIR) and the QML singletons Router, WindowGeometry and Folders return its objects.
#include "AppContext.h"
#include "Database.h"
#include "TempDataDir.h"
#include "library/FolderService.h"
#include "platform/AppPaths.h"
#include "ui/Router.h"
#include "ui/WindowGeometry.h"

#include <QFileInfo>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQmlExtensionPlugin>
#include <QtTest>

#include <memory>

Q_IMPORT_QML_PLUGIN(MakaraPlugin)

class TestAppContextGraph : public QObject
{
    Q_OBJECT

private slots:
    void createDefaultOpensTheProfile()
    {
        const TempDataDir dir;
        auto context = AppContext::createDefault();
        QVERIFY(context);
        QVERIFY((*context)->database().isOpen());
        QCOMPARE((*context)->database().path(), AppPaths::databaseFile());
        QVERIFY(QFileInfo(AppPaths::databaseFile()).isFile());
        QVERIFY(QFileInfo(AppPaths::subtitlesDir()).isDir());
        QVERIFY((*context)->folders().folders().isEmpty());
    }

    void createDefaultFailsOnABadProfile()
    {
        const TempDataDir dir;
        // A file where the database should be a SQLite file: open fails, no context.
        QVERIFY(AppPaths::ensureDataDirs());
        QFile garbage(AppPaths::databaseFile());
        QVERIFY(garbage.open(QIODevice::WriteOnly));
        garbage.write(QByteArray(4096, 'x'));
        garbage.close();
        QVERIFY(!AppContext::createDefault());
    }

    void qmlSingletonsComeFromTheCurrentContext()
    {
        const TempDataDir dir;
        auto context = AppContext::createDefault();
        QVERIFY(context);
        AppContext::setCurrent(context->get());
        {
            QQmlEngine engine;
            QQmlComponent component(&engine);
            component.setData("import QtQml\nimport Makara\nQtObject {\n"
                              "    readonly property var router: Router\n"
                              "    readonly property var geometry: WindowGeometry\n"
                              "    readonly property var folders: Folders\n"
                              "    readonly property var model: Folders.model\n"
                              "}",
                              QUrl());
            std::unique_ptr<QObject> object(component.create());
            QVERIFY2(object, qPrintable(component.errorString()));
            QCOMPARE(object->property("router").value<QObject *>(), &(*context)->router());
            QCOMPARE(object->property("geometry").value<QObject *>(), &(*context)->windowGeometry());
            QCOMPARE(object->property("folders").value<QObject *>(), &(*context)->folders());
            QCOMPARE(object->property("model").value<QObject *>(), (*context)->folders().model());
        }
        // The engine never owned them: they are still alive.
        QVERIFY((*context)->router().depth() >= 0);
        AppContext::setCurrent(nullptr);
        context->reset();
        QCOMPARE(AppContext::current(), nullptr);
    }
};

QTEST_MAIN(TestAppContextGraph)
#include "tst_app_context.moc"
