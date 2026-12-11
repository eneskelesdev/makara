// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "Error.h"

#include <QString>

class QQmlApplicationEngine;
class QQuickWindow;

// Start-up error window (T-047): shown by main.cpp when AppContext::createDefault() fails (the profile directories
// cannot be created, the database is damaged / unreadable / newer than this build). It needs neither the database nor
// an AppContext, only the translators LanguageManager installed before (ADR-008). The texts are built here (C++,
// errorMessageId); the QML window (Makara.StartupErrorWindow) only shows them.

// Exit code of the process after the window is closed (the same as the former stderr-only failure).
inline constexpr int kStartupErrorExitCode = 1;

struct StartupErrorText
{
    QString title;     // "Makara couldn’t start"
    QString message;   // qtTrId(errorMessageId(error.code))
    QString pathLabel; // "Profile folder" (IoError) | "Database file"
    QString path;      // the directory that could not be created | AppPaths::databaseFile()
};

// The window texts in the current interface language. IoError (AppPaths::ensureDataDirs): the first of the data
// directories that does not exist as a directory (dataDir() if they all do); any other code: the database file.
[[nodiscard]] StartupErrorText startupErrorText(const Error &error);

// The technical line on stderr (category makara.db, critical): data directory, error code and detail. Details of
// profile errors are paths and SQLite messages, never secrets.
void logStartupError(const Error &error);

// Loads Makara.StartupErrorWindow with `text` into `engine` (attached to LanguageManager::current() if any) and shows
// it; nullptr if the window could not be created (the error is logged).
QQuickWindow *showStartupErrorWindow(QQmlApplicationEngine &engine, const StartupErrorText &text);

// main.cpp's failure path: logs the error, shows the window and runs the event loop until the window is closed
// ("Close", Esc, Enter, the window's close button). Always returns kStartupErrorExitCode.
[[nodiscard]] int runStartupErrorWindow(const Error &error);
