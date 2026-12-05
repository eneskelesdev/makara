// SPDX-License-Identifier: GPL-3.0-or-later
#include <QColor>
#include <QGuiApplication>
#include <QImage>
#include <QQmlApplicationEngine>
#include <QQmlExtensionPlugin>
#include <QQuickWindow>
#include <QTimer>
#include <QtTest>

Q_IMPORT_QML_PLUGIN(MakaraPlugin)

class TestMainWindow : public QObject
{
    Q_OBJECT

private slots:
    void init()
    {
        m_engine = std::make_unique<QQmlApplicationEngine>();
        m_engine->loadFromModule("Makara", "Main");
        QCOMPARE(m_engine->rootObjects().size(), 1);
        m_window = qobject_cast<QQuickWindow *>(m_engine->rootObjects().constFirst());
        QVERIFY(m_window != nullptr);
    }

    void cleanup()
    {
        m_window = nullptr;
        m_engine.reset();
    }

    void hasTitleMakara() { QCOMPARE(m_window->title(), QStringLiteral("Makara")); }

    void backgroundIsThemeBgBase()
    {
        QCOMPARE(m_window->color(), QColor(QStringLiteral("#0B0D12")));
        auto *theme = m_engine->singletonInstance<QObject *>("Makara", "Theme");
        QVERIFY(theme != nullptr);
        QCOMPARE(m_window->color(), theme->property("colorBgBase").value<QColor>());
    }

    void enforcesMinimumSize()
    {
        QCOMPARE(m_window->minimumWidth(), 1024);
        QCOMPARE(m_window->minimumHeight(), 640);
        QVERIFY(m_window->width() >= 1024);
        QVERIFY(m_window->height() >= 640);
    }

    void isVisibleAndRendersBackground()
    {
        QVERIFY(m_window->isVisible());
        QVERIFY(QTest::qWaitForWindowExposed(m_window));
        const QImage frame = m_window->grabWindow();
        QVERIFY(!frame.isNull());
        QCOMPARE(QColor(frame.pixel(frame.width() / 2, frame.height() / 2)), QColor(QStringLiteral("#0B0D12")));
    }

    void closingLastWindowQuitsWithZero()
    {
        QVERIFY(QGuiApplication::quitOnLastWindowClosed());
        QTimer guard; // fails the test instead of hanging if closing the window does not quit
        guard.setSingleShot(true);
        QObject::connect(&guard, &QTimer::timeout, [] { QCoreApplication::exit(2); });
        guard.start(5000);
        QTimer::singleShot(0, m_window, &QWindow::close);
        QCOMPARE(QGuiApplication::exec(), 0);
    }

private:
    std::unique_ptr<QQmlApplicationEngine> m_engine;
    QQuickWindow *m_window = nullptr;
};

QTEST_MAIN(TestMainWindow)
#include "tst_main_window.moc"
