// SPDX-License-Identifier: GPL-3.0-or-later
#include "StandalonePlayer.h"

#include "platform/AppPaths.h"
#include "platform/LanguageManager.h"
#include "platform/SleepInhibitor.h"
#include "player/PlayerController.h"
#include "player/PlayerLog.h"
#include "ui/UiLog.h"

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QVariantMap>

QQuickWindow *showStandalonePlayerWindow(QQmlApplicationEngine &engine, const QString &filePath,
                                         const StartupErrorText &text)
{
    if (LanguageManager *languages = LanguageManager::current()) {
        languages->attachEngine(&engine);
    }
    engine.setInitialProperties(QVariantMap{
        {QStringLiteral("filePath"), filePath},
        {QStringLiteral("message"), text.message},
        {QStringLiteral("pathLabel"), text.pathLabel},
        {QStringLiteral("path"), text.path},
    });
    engine.loadFromModule("Makara", "StandalonePlayerWindow");
    auto *window = engine.rootObjects().isEmpty() ? nullptr : qobject_cast<QQuickWindow *>(engine.rootObjects().last());
    if (window == nullptr) {
        qCWarning(lcUi) << "player window could not be created";
    }
    return window;
}

int runStandalonePlayer(const Error &error, const QString &filePath)
{
    logStartupError(error);
    qCInfo(lcPlayer) << "playing without a profile";
    DBusSleepInhibitor inhibitor;
    PlayerController player(AppPaths::settingsFile(), LanguageManager::current());
    player.setSleepInhibitor(&inhibitor);
    PlayerController::setCurrent(&player);
    {
        QQmlApplicationEngine engine;
        if (showStandalonePlayerWindow(engine, filePath, startupErrorText(error)) != nullptr) {
            // quitOnLastWindowClosed: closing the window ends the loop.
            QGuiApplication::exec();
        }
    }
    PlayerController::setCurrent(nullptr);
    return kStartupErrorExitCode;
}
