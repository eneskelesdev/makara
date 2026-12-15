// SPDX-License-Identifier: GPL-3.0-or-later
// T-004 QA: the production teardown path. A QML `VideoSurface` (MpvVideoItem: engine unique_ptr member, then
// ~MpvAbstractItem stops the controller thread and calls mpv_terminate_destroy) destroyed while mpv is playing,
// right after load, while an error end-file is pending, and inside a window. Must neither crash nor hang
// (a hang shows up as the CTest timeout). Audio/video output is switched to null so nothing is heard.
#include "MediaFixtures.h"
#include "player/MpvEngine.h"
#include "player/MpvVideoItem.h"

#include <QElapsedTimer>
#include <QGuiApplication>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQmlExtensionPlugin>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QtTest>

#include <memory>

Q_IMPORT_QML_PLUGIN(MakaraPlugin)

class TestVideoSurfaceTeardown : public QObject
{
    Q_OBJECT

private:
    QQmlEngine m_qml;

    std::unique_ptr<QObject> createSurface(const QByteArray &qml = "import Makara\nVideoSurface {}\n")
    {
        QQmlComponent component(&m_qml);
        component.setData(qml, QUrl());
        std::unique_ptr<QObject> object(component.create());
        if (!object) {
            qWarning() << component.errorString();
        }
        return object;
    }

    static MpvEngine *silence(QObject *surface)
    {
        auto *item = qobject_cast<MpvVideoItem *>(surface);
        if (item == nullptr) {
            return nullptr;
        }
        MpvEngine *engine = item->mpvEngine();
        engine->applyOptions({{QStringLiteral("ao"), QStringLiteral("null")},
                              {QStringLiteral("vo"), QStringLiteral("null")},
                              {QStringLiteral("hwdec"), QStringLiteral("no")}});
        engine->setRenderReady(true); // no GL here: `ready` never comes, and vo=null does not need it
        return engine;
    }

    // Destruction must be quick: mpv_terminate_destroy waits for every client (incl. the engine's weak client).
    static void destroyWithin(std::unique_ptr<QObject> &surface, int maxMs)
    {
        QElapsedTimer timer;
        timer.start();
        surface.reset();
        QCoreApplication::processEvents(); // queued property/end-file calls for the dead engine must be dropped
        QVERIFY2(timer.elapsed() <= maxMs, qPrintable(QStringLiteral("teardown took %1 ms").arg(timer.elapsed())));
    }

private slots:
    void initTestCase()
    {
        MAKARA_REQUIRE_MEDIA_FIXTURES();
        qunsetenv("MAKARA_HWDEC");
    }

    void destroyedWhilePlaying()
    {
        for (int i = 0; i < 3; ++i) {
            auto surface = createSurface();
            QVERIFY(surface);
            MpvEngine *engine = silence(surface.get());
            QVERIFY(engine != nullptr);
            QSignalSpy position(engine, &PlayerEngine::positionChanged);
            engine->load(MediaFixtures::path(QStringLiteral("basic_h264_2audio_sub.mkv")), 0);
            QTRY_VERIFY_WITH_TIMEOUT(!position.isEmpty(), 5000);
            destroyWithin(surface, 3000);
        }
    }

    void destroyedRightAfterLoadOrDuringError()
    {
        const char *files[] = {"basic_h264_2audio_sub.mkv", "broken.mkv", "not_video.mkv", "empty.mkv"};
        for (const char *file : files) {
            auto surface = createSurface();
            QVERIFY(surface);
            MpvEngine *engine = silence(surface.get());
            QVERIFY(engine != nullptr);
            engine->load(MediaFixtures::path(QString::fromLatin1(file)), 0);
            QThread::msleep(60); // error end-file posted to the GUI thread but not delivered yet
            destroyWithin(surface, 3000);
        }
    }

    void destroyedInsideAWindowWhilePlaying()
    {
        // Same as the app: the surface is a child of a window's content item (offscreen QPA; no GL frame is needed).
        auto window = std::make_unique<QQuickWindow>();
        window->resize(320, 240);
        auto surface = createSurface();
        QVERIFY(surface);
        auto *item = qobject_cast<QQuickItem *>(surface.get());
        QVERIFY(item != nullptr);
        item->setParentItem(window->contentItem());
        window->show();
        MpvEngine *engine = silence(surface.get());
        QSignalSpy position(engine, &PlayerEngine::positionChanged);
        engine->load(MediaFixtures::path(QStringLiteral("basic_h264_2audio_sub.mkv")), 0);
        QTRY_VERIFY_WITH_TIMEOUT(!position.isEmpty(), 5000);
        window.reset(); // window first (app quit order), then the item
        destroyWithin(surface, 3000);
    }
};

int main(int argc, char *argv[])
{
    QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);
    QGuiApplication app(argc, argv);
    TestVideoSurfaceTeardown test;
    QTEST_SET_MAIN_SOURCE_PATH
    return QTest::qExec(&test, argc, argv);
}

#include "tst_video_surface_teardown.moc"
