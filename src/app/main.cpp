// SPDX-License-Identifier: GPL-3.0-or-later
#include "AppInfo.h"

#include <QGuiApplication>
#include <QObject>
#include <QQmlApplicationEngine>
#include <QQmlExtensionPlugin>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QString>

Q_IMPORT_QML_PLUGIN(MakaraPlugin)

int main(int argc, char *argv[])
{
    // libmpv (MpvQt) renders through OpenGL; Qt Quick must use the OpenGL RHI backend (ADR-002).
    QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);

    QGuiApplication app(argc, argv);
    QGuiApplication::setOrganizationDomain(AppInfo::kOrganizationDomain.toString());
    QGuiApplication::setApplicationName(AppInfo::kExecutableName.toString());
    QGuiApplication::setApplicationDisplayName(AppInfo::kName.toString());
    QGuiApplication::setApplicationVersion(AppInfo::kVersion.toString());

    QQmlApplicationEngine engine;
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed, &app, [] { QCoreApplication::exit(1); },
        Qt::QueuedConnection);
    engine.loadFromModule(AppInfo::kQmlUri, QStringLiteral("Main"));

    return QGuiApplication::exec();
}
