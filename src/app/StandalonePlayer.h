// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "Error.h"
#include "StartupError.h"

#include <QString>

class QQmlApplicationEngine;
class QQuickWindow;

// Player-only mode (T-052): the profile cannot be opened, but a video was given on the command line. The video plays in
// a window of its own without an AppContext: no database, library, key store or network, and nothing about the playback
// is stored (Player.persistent is false). A notice with the controls says so; its "Details" shows the start-up error's
// texts.

// Loads Makara.StandalonePlayerWindow into `engine`; nullptr if it could not be created (logged). The caller has set
// PlayerController::current(), LanguageManager::current() and LaunchContext::current().
QQuickWindow *showStandalonePlayerWindow(QQmlApplicationEngine &engine, const QString &filePath,
                                         const StartupErrorText &text);

// main.cpp's path: logs the profile error, plays `filePath` and runs the event loop until the window is closed. Always
// returns kStartupErrorExitCode: the profile error is still there.
[[nodiscard]] int runStandalonePlayer(const Error &error, const QString &filePath);
