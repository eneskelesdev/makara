// SPDX-License-Identifier: GPL-3.0-or-later
// Example `gpu` test (excluded from the default run): needs a real Wayland/X11 session with a hardware OpenGL
// driver. Run with: ctest --test-dir build/dev -L gpu --output-on-failure
#include <QGuiApplication>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QtTest>

class TestGpuOpenGlContext : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        const QString platform = QGuiApplication::platformName();
        if (platform == u"offscreen" || platform == u"minimal") {
            QSKIP("gpu tests need a graphical session (WAYLAND_DISPLAY or DISPLAY)");
        }
    }

    void createsHardwareOpenGlContext()
    {
        QOpenGLContext context;
        QVERIFY(context.create());
        QOffscreenSurface surface;
        surface.setFormat(context.format());
        surface.create();
        QVERIFY(surface.isValid());
        QVERIFY(context.makeCurrent(&surface));

        QOpenGLFunctions *gl = context.functions();
        const QString renderer = QString::fromLatin1(reinterpret_cast<const char *>(gl->glGetString(GL_RENDERER)));
        const QString version = QString::fromLatin1(reinterpret_cast<const char *>(gl->glGetString(GL_VERSION)));
        qInfo() << "GL_RENDERER:" << renderer << "GL_VERSION:" << version;
        QVERIFY(!renderer.isEmpty());
        QVERIFY2(!renderer.contains(u"llvmpipe") && !renderer.contains(u"softpipe"),
                 qPrintable(QStringLiteral("software rasterizer: ") + renderer));
        QVERIFY(context.format().majorVersion() >= 3);
        context.doneCurrent();
    }
};

int main(int argc, char *argv[])
{
    // Without any display server, fall back to offscreen so the test can report SKIP instead of aborting.
    if (!qEnvironmentVariableIsSet("QT_QPA_PLATFORM") && !qEnvironmentVariableIsSet("WAYLAND_DISPLAY") &&
        !qEnvironmentVariableIsSet("DISPLAY")) {
        qputenv("QT_QPA_PLATFORM", "offscreen");
    }
    QGuiApplication app(argc, argv);
    TestGpuOpenGlContext test;
    QTEST_SET_MAIN_SOURCE_PATH
    return QTest::qExec(&test, argc, argv);
}

#include "tst_gpu_opengl_context.moc"
