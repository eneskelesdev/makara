// SPDX-License-Identifier: GPL-3.0-or-later
// PlayerPage with a real VideoSurface (`gpu`, excluded from the default run): a load() before the render context is
// ready still plays WITH video (S-001 / ADR-002), and the page can be removed while the window renders.
// Run with: ctest --test-dir build/dev -L gpu --output-on-failure
#include "MediaFixtures.h"
#include "player/PlayerController.h"
#include "player/PlayerEngine.h"
#include "ui/LaunchContext.h"

#include <QGuiApplication>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQmlExtensionPlugin>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QtTest>

#include <memory>

Q_IMPORT_QML_PLUGIN(MakaraPlugin)

class TestPlayerPageGpu : public QObject
{
    Q_OBJECT

private:
    // A shown window holding the QML item; the item is reparented into the window's content item.
    // Members are destroyed in reverse order: the window first (app quit order), then the item.
    struct Scene
    {
        std::unique_ptr<QObject> root;
        std::unique_ptr<QQuickWindow> window;
    };

    Scene create(const QByteArray &qml, bool show)
    {
        Scene scene;
        QQmlComponent component(&m_engine);
        component.setData(qml, QUrl());
        scene.root.reset(component.create());
        if (!scene.root) {
            qWarning() << component.errorString();
            return scene;
        }
        scene.window = std::make_unique<QQuickWindow>();
        scene.window->resize(640, 400);
        auto *item = qobject_cast<QQuickItem *>(scene.root.get());
        item->setParentItem(scene.window->contentItem());
        item->setSize(QSizeF(640, 400));
        if (show) {
            scene.window->show();
        }
        return scene;
    }

    QQmlEngine m_engine;
    LaunchContext m_launch;

private slots:
    void initTestCase()
    {
        const QString platform = QGuiApplication::platformName();
        if (platform == u"offscreen" || platform == u"minimal") {
            QSKIP("gpu tests need a graphical session (WAYLAND_DISPLAY or DISPLAY)");
        }
        MAKARA_REQUIRE_MEDIA_FIXTURES();
        LaunchContext::setCurrent(&m_launch);
    }

    void cleanupTestCase() { LaunchContext::setCurrent(nullptr); }

    static PlayerController *player(QQmlEngine &engine)
    {
        return engine.singletonInstance<PlayerController *>("Makara", "Player");
    }

    // A file loaded before the render context exists plays with video once the window is shown (the engine keeps it).
    void pageCreatedBeforeTheWindowPlaysWithVideo()
    {
        const QString file = MediaFixtures::path(QStringLiteral("short_5s.mp4"));
        QSignalSpy attached(&m_launch, &LaunchContext::playerAttached);
        Scene scene = create(QByteArray("import Makara\nPlayerPage { filePath: \"") + file.toUtf8() + "\" }\n",
                             /*show=*/false);
        QVERIFY(scene.root);
        QCOMPARE(attached.count(), 1);
        QTest::qWait(200); // the queued load() reaches the engine: not ready yet
        scene.window->show();
        PlayerController *controller = player(m_engine);
        QVERIFY(controller != nullptr);
        QTRY_VERIFY_WITH_TIMEOUT(controller->loaded(), 10000);
        auto *engine = scene.root->property("engine").value<PlayerEngine *>();
        QVERIFY(engine != nullptr);
        QTRY_VERIFY_WITH_TIMEOUT(engine->diagnostics().firstFrameMs >= 0, 5000);
        const PlaybackDiagnostics d = engine->diagnostics();
        QVERIFY2(!d.videoCodec.isEmpty(), "audio only: video track was not selected");
        QCOMPARE(d.width, 320);
        QCOMPARE(d.height, 240);
        QVERIFY(!controller->failed());
    }

    // Main.qml's real path: "Back" swaps the Loader to the open-file screen, destroying PlayerPage (and its
    // VideoSurface / mpv render context) while the window keeps rendering; opening a file creates a new one.
    void backAndReopenWhileTheWindowRenders()
    {
        const QString file = MediaFixtures::path(QStringLiteral("short_5s.mp4"));
        Scene scene = create(QByteArray("import QtQuick\nimport Makara\nItem {\n"
                                        "  property string currentFile: \"\"\n"
                                        "  property alias page: loader.item\n"
                                        "  Loader { id: loader; anchors.fill: parent\n"
                                        "    sourceComponent: parent.currentFile !== \"\" ? player : empty }\n"
                                        "  Component { id: empty; Item {} }\n"
                                        "  Component { id: player; PlayerPage { filePath: currentFile } }\n"
                                        "}\n"),
                             /*show=*/true);
        QVERIFY(scene.root);
        for (int round = 0; round < 3; ++round) {
            scene.root->setProperty("currentFile", file);
            QTRY_VERIFY_WITH_TIMEOUT(scene.root->property("page").value<QObject *>() != nullptr, 5000);
            PlayerController *controller = player(m_engine);
            QTRY_VERIFY_WITH_TIMEOUT(controller->loaded(), 10000);
            QTRY_VERIFY_WITH_TIMEOUT(controller->position() > 0.3, 5000); // frames are rendering
            scene.root->setProperty("currentFile", QString());            // Back
            QTest::qWait(500);                                            // window keeps rendering without the page
        }
    }
};

int main(int argc, char *argv[])
{
    if (!qEnvironmentVariableIsSet("QT_QPA_PLATFORM") && !qEnvironmentVariableIsSet("WAYLAND_DISPLAY") &&
        !qEnvironmentVariableIsSet("DISPLAY")) {
        qputenv("QT_QPA_PLATFORM", "offscreen");
    }
    QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);
    QGuiApplication app(argc, argv);
    TestPlayerPageGpu test;
    QTEST_SET_MAIN_SOURCE_PATH
    return QTest::qExec(&test, argc, argv);
}

#include "tst_player_page_gpu.moc"
