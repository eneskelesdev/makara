// SPDX-License-Identifier: GPL-3.0-or-later
// QA (T-008, `gpu`, excluded from the default run): the real Main.qml shell with a file on the command line opens
// straight in the player (no top bar), the video plays, and Esc / Alt+Left / the mouse back button return to Home.
// Leaving the player from full screen by any back path (keys, mouse back, Router navigation) must also leave full
// screen, and a maximized window must be maximized again. Keys are injected only once the window is active (Wayland
// (re)negotiates activation asynchronously; a key sent to an inactive window is dropped, unlike a real key press).
// Run with: ctest --test-dir build/dev -L gpu --output-on-failure
#include "MediaFixtures.h"
#include "TempDataDir.h"
#include "ui/LaunchContext.h"

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlExtensionPlugin>
#include <QQuickItem>
#include <QQuickWindow>
#include <QtTest>

#include <memory>

Q_IMPORT_QML_PLUGIN(MakaraPlugin)

class TestShellPlayerGpu : public QObject
{
    Q_OBJECT

private:
    struct App
    {
        std::unique_ptr<LaunchContext> launch;
        std::unique_ptr<QQmlApplicationEngine> engine;
        QQuickWindow *window = nullptr;
        QObject *router = nullptr;
    };

    std::unique_ptr<App> start(const QString &file)
    {
        auto app = std::make_unique<App>();
        app->launch = std::make_unique<LaunchContext>(file);
        LaunchContext::setCurrent(app->launch.get());
        app->engine = std::make_unique<QQmlApplicationEngine>();
        app->engine->loadFromModule("Makara", "Main");
        if (app->engine->rootObjects().size() != 1) {
            return nullptr;
        }
        app->window = qobject_cast<QQuickWindow *>(app->engine->rootObjects().constFirst());
        app->router = app->engine->singletonInstance<QObject *>("Makara", "Router");
        return app;
    }

    static QString currentPageName(QQuickWindow *window)
    {
        auto *stack = window->findChild<QQuickItem *>(QStringLiteral("pageStack"));
        if (stack == nullptr) {
            return {};
        }
        auto *item = stack->property("currentItem").value<QQuickItem *>();
        return item != nullptr ? item->objectName() : QString();
    }

    static QObject *playerModel(QQuickWindow *window)
    {
        auto *screen = window->findChild<QQuickItem *>(QStringLiteral("playerScreen"));
        if (screen == nullptr) {
            return nullptr;
        }
        for (QQuickItem *child : screen->childItems()) {
            if (auto *model = child->property("model").value<QObject *>()) {
                return model;
            }
        }
        return nullptr;
    }

    // Waits until the command-line file is playing in the shell's player page.
    static bool waitPlaying(QQuickWindow *window)
    {
        if (!QTest::qWaitFor([&] { return playerModel(window) != nullptr; }, 10000)) {
            return false;
        }
        QObject *model = playerModel(window);
        return QTest::qWaitFor(
            [&] { return model->property("loaded").toBool() && model->property("position").toDouble() > 0.3; }, 10000);
    }

    // Keyboard input reaches only the active (focus) window: a real key press comes from the compositor to the
    // focused surface, so the window is active by definition. QTest injects keys directly, so wait for activation
    // first; on Wayland it is (re)negotiated asynchronously after the window maps and after every full screen change.
    static bool waitActive(QQuickWindow *window)
    {
        if (!window->isActive()) {
            window->requestActivate();
        }
        return QTest::qWaitForWindowActive(window, 5000) && window->activeFocusItem() != nullptr;
    }

    TempDataDir m_dir;

private slots:
    void initTestCase()
    {
        const QString platform = QGuiApplication::platformName();
        if (platform == u"offscreen" || platform == u"minimal") {
            QSKIP("gpu tests need a graphical session (WAYLAND_DISPLAY or DISPLAY)");
        }
        MAKARA_REQUIRE_MEDIA_FIXTURES();
        QVERIFY(m_dir.isValid());
    }

    void cleanup() { LaunchContext::setCurrent(nullptr); }

    void back_data()
    {
        QTest::addColumn<QString>("how");
        QTest::addColumn<bool>("fullScreen");
        QTest::newRow("esc") << QStringLiteral("esc") << false;
        QTest::newRow("alt-left") << QStringLiteral("alt-left") << false;
        QTest::newRow("mouse-back") << QStringLiteral("mouse-back") << false;
        QTest::newRow("esc-from-fullscreen") << QStringLiteral("esc") << true;
        QTest::newRow("alt-left-from-fullscreen") << QStringLiteral("alt-left") << true;
        QTest::newRow("mouse-back-from-fullscreen") << QStringLiteral("mouse-back") << true;
        // Programmatic navigation (no key, no PlayerPage signal): the removed player page must restore the window.
        QTest::newRow("router-home-from-fullscreen") << QStringLiteral("router-home") << true;
        QTest::newRow("router-back-from-fullscreen") << QStringLiteral("router-back") << true;
    }

    void back()
    {
        QFETCH(QString, how);
        QFETCH(bool, fullScreen);
        auto app = start(MediaFixtures::path(QStringLiteral("short_5s.mp4")));
        QVERIFY(app != nullptr);
        QVERIFY(QTest::qWaitForWindowExposed(app->window));
        QTRY_COMPARE_WITH_TIMEOUT(currentPageName(app->window), QStringLiteral("playerScreen"), 5000);
        QCOMPARE(app->router->property("depth").toInt(), 2); // Home below the player
        auto *topBar =
            app->window->findChild<QQuickItem *>(QStringLiteral("shell"))->property("topBar").value<QQuickItem *>();
        QVERIFY(topBar != nullptr);
        QVERIFY(!topBar->isVisible());
        QVERIFY2(waitPlaying(app->window), "the command-line file did not play");
        QVERIFY2(waitActive(app->window), "window not active after start");

        if (fullScreen) {
            QTest::keyClick(app->window, Qt::Key_F);
            QTRY_COMPARE_WITH_TIMEOUT(app->window->visibility(), QWindow::FullScreen, 3000);
            QTest::qWait(1000); // the compositor's configure arrives asynchronously (Wayland); a user is not faster
            QVERIFY2(waitActive(app->window), "window not active in full screen");
            if (how == u"esc") {
                QTest::keyClick(app->window, Qt::Key_Escape); // first Esc leaves full screen, stays in the player
                QTRY_VERIFY_WITH_TIMEOUT(app->window->visibility() != QWindow::FullScreen, 3000);
                QTest::qWait(1000);
                QVERIFY2(waitActive(app->window), "window not active after leaving full screen");
                QCOMPARE(currentPageName(app->window), QStringLiteral("playerScreen"));
            }
        }

        if (how == u"esc") {
            QTest::keyClick(app->window, Qt::Key_Escape);
        } else if (how == u"alt-left") {
            QTest::keyClick(app->window, Qt::Key_Left, Qt::AltModifier);
        } else if (how == u"router-home") {
            QVERIFY(QMetaObject::invokeMethod(app->router, "goHome"));
        } else if (how == u"router-back") {
            bool wentBack = false;
            QVERIFY(QMetaObject::invokeMethod(app->router, "back", Q_RETURN_ARG(bool, wentBack)));
            QVERIFY(wentBack);
        } else {
            const QPoint center(app->window->width() / 2, app->window->height() / 2);
            QTest::mouseClick(app->window, Qt::BackButton, Qt::NoModifier, center);
        }
        QTRY_COMPARE_WITH_TIMEOUT(currentPageName(app->window), QStringLiteral("homePage"), 5000);
        QCOMPARE(app->router->property("depth").toInt(), 1);
        QVERIFY(topBar->isVisible());
        QTRY_VERIFY_WITH_TIMEOUT(app->window->visibility() != QWindow::FullScreen, 3000);
        QTest::qWait(300); // the window keeps rendering without the player
    }

    // A maximized window goes full screen in the player and is maximized again after leaving the player (by Esc twice,
    // by Alt+Left, or by a Router navigation).
    void maximizedIsRestored_data()
    {
        QTest::addColumn<QString>("how");
        QTest::newRow("esc") << QStringLiteral("esc");
        QTest::newRow("alt-left") << QStringLiteral("alt-left");
        QTest::newRow("router-home") << QStringLiteral("router-home");
    }

    void maximizedIsRestored()
    {
        QFETCH(QString, how);
        auto app = start(MediaFixtures::path(QStringLiteral("short_5s.mp4")));
        QVERIFY(app != nullptr);
        QVERIFY(QTest::qWaitForWindowExposed(app->window));
        app->window->showMaximized();
        QTRY_COMPARE_WITH_TIMEOUT(app->window->visibility(), QWindow::Maximized, 3000);
        QTest::qWait(1000);
        QVERIFY2(waitPlaying(app->window), "the command-line file did not play");
        QVERIFY2(waitActive(app->window), "window not active after start");

        QTest::keyClick(app->window, Qt::Key_F);
        QTRY_COMPARE_WITH_TIMEOUT(app->window->visibility(), QWindow::FullScreen, 3000);
        QTest::qWait(1000);
        QVERIFY2(waitActive(app->window), "window not active in full screen");
        if (how == u"esc") {
            QTest::keyClick(app->window, Qt::Key_Escape);
            QTRY_COMPARE_WITH_TIMEOUT(app->window->visibility(), QWindow::Maximized, 3000);
            QTest::qWait(1000);
            QVERIFY2(waitActive(app->window), "window not active after leaving full screen");
            QCOMPARE(currentPageName(app->window), QStringLiteral("playerScreen"));
            QTest::keyClick(app->window, Qt::Key_Escape);
        } else if (how == u"alt-left") {
            QTest::keyClick(app->window, Qt::Key_Left, Qt::AltModifier);
        } else {
            QVERIFY(QMetaObject::invokeMethod(app->router, "goHome"));
        }
        QTRY_COMPARE_WITH_TIMEOUT(currentPageName(app->window), QStringLiteral("homePage"), 5000);
        QTRY_COMPARE_WITH_TIMEOUT(app->window->visibility(), QWindow::Maximized, 3000);
        QTest::qWait(1000); // stays maximized (no late configure back to full screen / normal)
        QCOMPARE(app->window->visibility(), QWindow::Maximized);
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
    TestShellPlayerGpu test;
    QTEST_SET_MAIN_SOURCE_PATH
    return QTest::qExec(&test, argc, argv);
}

#include "tst_shell_player_gpu.moc"
