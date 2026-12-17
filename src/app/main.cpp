// SPDX-License-Identifier: GPL-3.0-or-later
#include "AppContext.h"
#include "AppInfo.h"
#include "CommandLine.h"
#include "DiagRun.h"
#include "StandalonePlayer.h"
#include "StartupError.h"
#include "library/OpenSubtitlesAccountService.h"
#include "library/ScanService.h"
#include "library/TmdbKeyProvider.h"
#include "platform/AppPaths.h"
#include "platform/LanguageManager.h"
#include "platform/MotionPreference.h"
#include "platform/SecretLog.h"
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
    // The Wayland app id: GNOME finds the icon and the name through packaging/makara.desktop.
    QGuiApplication::setDesktopFileName(AppInfo::kExecutableName.toString());
    QGuiApplication::setApplicationVersion(AppInfo::kVersion.toString());

    const auto options = parseCommandLine(QGuiApplication::arguments());
    if (!options) {
        std::fprintf(stderr, "%s: %s\n", qPrintable(AppInfo::kExecutableName.toString()), qPrintable(options.error()));
        return 2;
    }

    // --hwdec beats MAKARA_HWDEC beats auto-safe (ADR-002); read by every VideoSurface.
    HwdecConfig::setCommandLineValue(options->hwdec);

    // Create the private directory before QSettings can create it with default permissions.
    if (!AppPaths::ensureConfigDir()) {
        qCWarning(lcSecrets) << "Cannot create the configuration directory";
    }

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
    launch.setMeasuring(options->diagRunSeconds > 0);
    LaunchContext::setCurrent(&launch);

    // The system's reduce-motion choice (QML singleton `Motion`), read through the XDG Settings portal.
    MotionPreference motion;
    motion.followSystem();
    MotionPreference::setCurrent(&motion);

    // Composition root (ADR-010): data directories, database (migrated), mounted disks (ADR-006) and the services on
    // them. It outlives the QML engine below, whose singletons return its objects.
    // If the profile cannot be opened, a translated error window is shown instead (T-047), or only the player if a
    // video was given (T-052); exit code 1 once the window is closed. A --diag-run measurement (unattended) only logs
    // the error and exits.
    auto context = AppContext::createDefault();
    if (!context) {
        if (options->diagRunSeconds > 0) {
            logStartupError(context.error());
            return kStartupErrorExitCode;
        }
        if (!initialFile.isEmpty()) {
            return runStandalonePlayer(context.error(), initialFile);
        }
        return runStartupErrorWindow(context.error());
    }
    AppContext::setCurrent(context->get());
    // The stored TMDB key is read asynchronously (keychain); Home shows the "no key" banner only once it is known.
    (*context)->tmdbKeys().load();
    (*context)->openSubtitlesAccount().load();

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

    // Background, after the first window (start-up order): incremental scan of every online folder (T-012). Not
    // during a --diag-run measurement, which should not share the disk.
    if (!diagRun) {
        (*context)->scans().rescanAll();
    }

    return QGuiApplication::exec();
}
