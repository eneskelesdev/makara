// SPDX-License-Identifier: GPL-3.0-or-later
// T-004: `VideoSurface` (MpvVideoItem) from the Makara QML module: exposes its PlayerEngine and applies the ADR-002
// startup options with the hwdec value from HwdecConfig. No rendering here (offscreen); the GL path is T-005's.
#include "player/HwdecConfig.h"
#include "player/MpvEngine.h"
#include "player/MpvVideoItem.h"

#include <QGuiApplication>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQmlExtensionPlugin>
#include <QQuickWindow>
#include <QtTest>

#include <memory>

Q_IMPORT_QML_PLUGIN(MakaraPlugin)

class TestVideoSurface : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<QObject> create(const QByteArray &qml)
    {
        QQmlComponent component(&m_engine);
        component.setData(qml, QUrl());
        std::unique_ptr<QObject> object(component.create());
        if (!object) {
            qWarning() << component.errorString();
        }
        return object;
    }

    QQmlEngine m_engine;

private slots:
    void initTestCase()
    {
        qunsetenv("MAKARA_HWDEC");
        HwdecConfig::setCommandLineValue({});
    }

    void cleanup()
    {
        qunsetenv("MAKARA_HWDEC");
        HwdecConfig::setCommandLineValue({});
    }

    void exposesEngineAndStartupOptions()
    {
        const auto object = create("import Makara\nVideoSurface { width: 320; height: 240 }\n");
        QVERIFY(object);
        auto *item = qobject_cast<MpvVideoItem *>(object.get());
        QVERIFY(item != nullptr);

        auto *engine = object->property("engine").value<PlayerEngine *>();
        QVERIFY(engine != nullptr);
        QCOMPARE(engine, item->engine());
        QCOMPARE(QQmlEngine::objectOwnership(engine), QQmlEngine::CppOwnership);

        MpvEngine *mpv = item->mpvEngine();
        QCOMPARE(mpv->property(QStringLiteral("hwdec")).toStringList(), QStringList{QStringLiteral("auto-safe")});
        QCOMPARE(mpv->diagnostics().hwdecRequested, QStringLiteral("auto-safe"));
        QCOMPARE(mpv->property(QStringLiteral("sub-codepage")).toString(), QStringLiteral("cp1254"));
        QCOMPARE(mpv->property(QStringLiteral("sub-auto")).toString(), QStringLiteral("exact"));
        QCOMPARE(mpv->property(QStringLiteral("input-default-bindings")).toBool(), false);
    }

    void hwdecFollowsEnvironmentThenCommandLine()
    {
        qputenv("MAKARA_HWDEC", "vaapi");
        {
            const auto object = create("import Makara\nVideoSurface {}\n");
            QVERIFY(object);
            const MpvEngine *mpv = qobject_cast<MpvVideoItem *>(object.get())->mpvEngine();
            QCOMPARE(mpv->property(QStringLiteral("hwdec")).toStringList(), QStringList{QStringLiteral("vaapi")});
            QCOMPARE(mpv->diagnostics().hwdecRequested, QStringLiteral("vaapi"));
        }

        HwdecConfig::setCommandLineValue(QStringLiteral("nvdec-copy"));
        const auto object = create("import Makara\nVideoSurface {}\n");
        QVERIFY(object);
        const MpvEngine *mpv = qobject_cast<MpvVideoItem *>(object.get())->mpvEngine();
        QCOMPARE(mpv->property(QStringLiteral("hwdec")).toStringList(), QStringList{QStringLiteral("nvdec-copy")});
    }

    void playerEngineIsNotCreatableFromQml()
    {
        QQmlComponent component(&m_engine);
        component.setData("import Makara\nPlayerEngine {}\n", QUrl());
        QVERIFY(component.isError());
        QVERIFY2(component.errorString().contains(QLatin1String("VideoSurface.engine")),
                 qPrintable(component.errorString()));
    }
};

int main(int argc, char *argv[])
{
    // As in main.cpp: MpvQt renders through OpenGL (ADR-002).
    QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);
    QGuiApplication app(argc, argv);
    TestVideoSurface test;
    QTEST_SET_MAIN_SOURCE_PATH
    return QTest::qExec(&test, argc, argv);
}

#include "tst_video_surface.moc"
