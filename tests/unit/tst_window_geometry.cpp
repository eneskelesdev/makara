// SPDX-License-Identifier: GPL-3.0-or-later
// T-008: main window geometry (NFR-14): fitting rules (fitWindowGeometry) and persistence in the INI settings file
// (WindowGeometry, ADR-003 group "window").
#include "TempDataDir.h"
#include "WindowGeometryPolicy.h"
#include "ui/WindowGeometry.h"

#include <QGuiApplication>
#include <QSettings>
#include <QWindow>
#include <QtTest>

namespace {

constexpr QSize kMinimum{1024, 640};
constexpr QSize kFallback{1440, 900};
// QWindow tests: the offscreen platform's screen is 800x800, so these windows use a smaller minimum.
constexpr QSize kSmallMinimum{400, 300};

} // namespace

class TestWindowGeometry : public QObject
{
    Q_OBJECT

private slots:
    void nothingStoredUsesTheFallback()
    {
        const auto fitted = fitWindowGeometry({}, kMinimum, kFallback, QRect(0, 0, 1920, 1050));
        QCOMPARE(fitted.size, kFallback);
        QVERIFY(!fitted.position);
        QVERIFY(!fitted.maximized);
    }

    void neverBelowTheMinimum()
    {
        const auto fitted = fitWindowGeometry({.size = QSize(800, 500)}, kMinimum, kFallback, QRect());
        QCOMPARE(fitted.size, kMinimum);
        // Even on a screen smaller than the minimum (the minimum wins).
        const auto small = fitWindowGeometry({.size = QSize(1300, 900)}, kMinimum, kFallback, QRect(0, 0, 800, 600));
        QCOMPARE(small.size, kMinimum);
    }

    void shrunkToTheScreen()
    {
        const auto fitted =
            fitWindowGeometry({.size = QSize(3000, 2000)}, kMinimum, kFallback, QRect(0, 0, 1920, 1050));
        QCOMPARE(fitted.size, QSize(1920, 1050));
    }

    void positionKeptOnlyOnScreen()
    {
        const QRect screen(0, 0, 1920, 1050);
        const auto on =
            fitWindowGeometry({.size = QSize(1200, 800), .position = QPoint(100, 50)}, kMinimum, kFallback, screen);
        QCOMPARE(on.position, std::optional<QPoint>(QPoint(100, 50)));
        // Stored on a monitor that is no longer connected.
        const auto off =
            fitWindowGeometry({.size = QSize(1200, 800), .position = QPoint(2500, 50)}, kMinimum, kFallback, screen);
        QVERIFY(!off.position);
        QCOMPARE(off.size, QSize(1200, 800));
    }

    void maximizedFlagPassesThrough()
    {
        const auto fitted = fitWindowGeometry({.size = QSize(1200, 800), .maximized = true}, kMinimum, kFallback, {});
        QVERIFY(fitted.maximized);
    }

    void storeAndLoadRoundTrip()
    {
        TempDataDir dir;
        const QString file = dir.configFilePath(QStringLiteral("makara.conf"));
        const WindowGeometry geometry(file);
        QCOMPARE(geometry.load(), WindowGeometryState{});

        const WindowGeometryState state{.size = QSize(1300, 820), .position = QPoint(40, 30), .maximized = true};
        geometry.store(state);
        QCOMPARE(WindowGeometry(file).load(), state);

        // INI file at the given path (ADR-003), group "window".
        const QSettings settings(file, QSettings::IniFormat);
        QCOMPARE(settings.value(QStringLiteral("window/width")).toInt(), 1300);
        QCOMPARE(settings.value(QStringLiteral("window/maximized")).toBool(), true);

        geometry.store({.size = QSize(1100, 700), .position = std::nullopt, .maximized = false});
        const WindowGeometryState noPosition = geometry.load();
        QVERIFY(!noPosition.position);
        QCOMPARE(noPosition.size, QSize(1100, 700));
    }

    // restore() applies the stored size (never below the window's minimum) and save() writes the current one.
    void restoresAndSavesAWindow()
    {
        TempDataDir dir;
        const QString file = dir.configFilePath(QStringLiteral("makara.conf"));
        {
            WindowGeometry geometry(file);
            geometry.store({.size = QSize(700, 500), .position = std::nullopt, .maximized = false});
            QWindow window;
            window.setMinimumSize(kSmallMinimum);
            geometry.restore(&window);
            QCOMPARE(window.size(), QSize(700, 500));

            window.resize(611, 466);
            geometry.save();
            QCOMPARE(geometry.load().size, QSize(611, 466));
        }
        {
            WindowGeometry geometry(file);
            QWindow window;
            window.setMinimumSize(QSize(650, 490));
            geometry.restore(&window);
            QCOMPARE(window.size(), QSize(650, 490)); // stored 611x466 < this window's minimum
        }
    }

    void maximizedStateIsRestoredAndRemembered()
    {
        TempDataDir dir;
        const QString file = dir.configFilePath(QStringLiteral("makara.conf"));
        WindowGeometry geometry(file);
        geometry.store({.size = QSize(700, 500), .position = std::nullopt, .maximized = true});
        QWindow window;
        window.setMinimumSize(kSmallMinimum);
        geometry.restore(&window);
        QVERIFY(window.windowStates() & Qt::WindowMaximized);
        geometry.save();
        QVERIFY(geometry.load().maximized);
        QCOMPARE(geometry.load().size, QSize(700, 500)); // the normal size is kept while maximized
    }

    // Full screen is never stored: the state from before it is written.
    void fullScreenIsNotStored()
    {
        TempDataDir dir;
        const QString file = dir.configFilePath(QStringLiteral("makara.conf"));
        WindowGeometry geometry(file);
        QWindow window;
        window.setMinimumSize(kSmallMinimum);
        geometry.restore(&window);
        window.resize(720, 520);
        QTest::qWait(1); // the record timer
        window.setWindowStates(Qt::WindowFullScreen);
        window.resize(800, 800);
        geometry.save();
        QCOMPARE(geometry.load().size, QSize(720, 520));
        QVERIFY(!geometry.load().maximized);
    }

    void hidingTheWindowSaves()
    {
        TempDataDir dir;
        const QString file = dir.configFilePath(QStringLiteral("makara.conf"));
        WindowGeometry geometry(file);
        QWindow window;
        window.setMinimumSize(kSmallMinimum);
        geometry.restore(&window);
        window.show();
        window.resize(680, 450);
        window.hide();
        QCOMPARE(geometry.load().size, QSize(680, 450));
    }
};

QTEST_MAIN(TestWindowGeometry)
#include "tst_window_geometry.moc"
