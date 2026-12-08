// SPDX-License-Identifier: GPL-3.0-or-later
#include "AppInfo.h"
#include "CommandLine.h"
#include "DiagRun.h"
#include "platform/AppPaths.h"
#include "platform/LanguageManager.h"
#include "platform/LinuxVolumeSource.h"
#include "player/HwdecConfig.h"
#include "ui/LaunchContext.h"

#include <QFileInfo>
#include <QGuiApplication>
#include <QObject>
#include <QQmlApplicationEngine>
#include <QQmlExtensionPlugin>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QString>

#include <chrono>
#include <cstdio>
#include <memory>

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

    const auto options = parseCommandLine(QGuiApplication::arguments());
    if (!options) {
        std::fprintf(stderr, "%s: %s\n", qPrintable(AppInfo::kExecutableName.toString()), qPrintable(options.error()));
        return 2;
    }

    // --hwdec beats MAKARA_HWDEC beats auto-safe (ADR-002); read by every VideoSurface.
    HwdecConfig::setCommandLineValue(options->hwdec);

    // Translators are installed before any QML is loaded (ADR-008); --lang overrides the stored choice for this run.
    LanguageManager languages({.settingsFile = AppPaths::settingsFile()});
    if (!options->language.isEmpty()) {
        languages.setSessionOverride(options->language);
    }
    LanguageManager::setCurrent(&languages);

    // The video file from the command line opens directly in the player page (QML singleton `Launch`).
    const QString initialFile =
        options->positional.isEmpty() ? QString() : QFileInfo(options->positional.constFirst()).absoluteFilePath();
    LaunchContext launch(initialFile);
    LaunchContext::setCurrent(&launch);

    // Mounted disks (ADR-006): watched from the start, changes are logged under makara.volume. FolderService (T-009)
    // takes it over for folder states.
    const LinuxVolumeSource volumes;

    // --diag-run=<s>: plays in the normal window, prints one line of diagnostics JSON and exits (T-005).
    std::unique_ptr<DiagRun> diagRun;
    if (options->diagRunSeconds > 0) {
        diagRun =
            std::make_unique<DiagRun>(std::chrono::seconds(options->diagRunSeconds), QGuiApplication::platformName());
        QObject::connect(&launch, &LaunchContext::playerAttached, diagRun.get(), &DiagRun::attach);
        QObject::connect(diagRun.get(), &DiagRun::finished, &app, [](int exitCode, const QByteArray &json) {
            std::fprintf(stdout, "%s\n", json.constData());
            std::fflush(stdout);
            QCoreApplication::exit(exitCode);
        });
    }

    QQmlApplicationEngine engine;
    languages.attachEngine(&engine);
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed, &app, [] { QCoreApplication::exit(1); },
        Qt::QueuedConnection);
    engine.loadFromModule(AppInfo::kQmlUri, QStringLiteral("Main"));

    return QGuiApplication::exec();
}
