// SPDX-License-Identifier: GPL-3.0-or-later
#include "StartupError.h"

#include "DbLog.h"
#include "ErrorMessages.h"
#include "platform/AppPaths.h"
#include "platform/LanguageManager.h"
#include "ui/UiLog.h"

#include <QFileInfo>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QVariantMap>

namespace {

// The data directory AppPaths::ensureDataDirs() could not create: the first one that is not a directory.
QString missingDataDir()
{
    for (const QString &dir : {AppPaths::dataDir(), AppPaths::imagesDir(), AppPaths::subtitlesDir()}) {
        if (!QFileInfo(dir).isDir()) {
            return dir;
        }
    }
    return AppPaths::dataDir();
}

} // namespace

StartupErrorText startupErrorText(const Error &error)
{
    StartupErrorText text;
    //% "Makara couldn’t start"
    text.title = qtTrId("startup_error_title");
    text.message = qtTrId(errorMessageId(error.code));
    if (error.code == ErrorCode::IoError) {
        //% "Profile folder"
        text.pathLabel = qtTrId("startup_error_profile_dir");
        text.path = missingDataDir();
    } else {
        //% "Database file"
        text.pathLabel = qtTrId("startup_error_database_file");
        text.path = AppPaths::databaseFile();
    }
    return text;
}

void logStartupError(const Error &error)
{
    qCCritical(lcDb).noquote().nospace() << "cannot open the profile in " << AppPaths::dataDir() << ": "
                                         << errorCodeName(error.code).data() << " (" << error.detail << ")";
}

QQuickWindow *showStartupErrorWindow(QQmlApplicationEngine &engine, const StartupErrorText &text)
{
    if (LanguageManager *languages = LanguageManager::current()) {
        languages->attachEngine(&engine);
    }
    engine.setInitialProperties(QVariantMap{
        {QStringLiteral("heading"), text.title},
        {QStringLiteral("message"), text.message},
        {QStringLiteral("pathLabel"), text.pathLabel},
        {QStringLiteral("path"), text.path},
    });
    engine.loadFromModule("Makara", "StartupErrorWindow");
    auto *window = engine.rootObjects().isEmpty() ? nullptr : qobject_cast<QQuickWindow *>(engine.rootObjects().last());
    if (window == nullptr) {
        qCWarning(lcUi) << "start-up error window could not be created";
        return nullptr;
    }
    qCInfo(lcUi) << "start-up error window shown";
    return window;
}

int runStartupErrorWindow(const Error &error)
{
    logStartupError(error);
    QQmlApplicationEngine engine;
    if (showStartupErrorWindow(engine, startupErrorText(error)) != nullptr) {
        // quitOnLastWindowClosed: closing the window ends the loop.
        QGuiApplication::exec();
    }
    return kStartupErrorExitCode;
}
