// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "TempDataDir.h"

#include <memory>

class AppContext;
class FakeVolumeSource;
class LanguageManager;
class QmlTestEnvironment;
class QQmlEngine;

// QML test hook (qml_test_main.cpp, qmlEngineAvailable): one instance per QML engine, created before any QML file is
// loaded. It owns everything a QML test needs from C++: an isolated data/config directory, the LanguageManager the
// QML singleton returns (settings in the temporary config directory, installed as LanguageManager::current() and
// attached to the engine for retranslation), and an AppContext built from fakes (temporary database in the isolated
// data directory, FakeVolumeSource, real file system) installed as AppContext::current(), so the QML singletons'
// create() functions (Router, WindowGeometry, Folders, ...) return its objects. QmlTestEnvironment (`import
// MakaraTest`, singleton `TestEnv`) lets QML tests script the fakes.
class TestAppContext
{
public:
    explicit TestAppContext(QQmlEngine *engine);
    ~TestAppContext();

    TestAppContext(const TestAppContext &) = delete;
    TestAppContext &operator=(const TestAppContext &) = delete;

    [[nodiscard]] QQmlEngine *engine() const;
    [[nodiscard]] const TempDataDir &dataDir() const;
    [[nodiscard]] LanguageManager &languages() const;
    [[nodiscard]] AppContext &appContext() const;
    [[nodiscard]] FakeVolumeSource &volumes() const;
    [[nodiscard]] QmlTestEnvironment &environment() const;

    // The context of the engine that is currently running a QML test (nullptr outside qmlEngineAvailable..cleanup).
    [[nodiscard]] static TestAppContext *current();

private:
    QQmlEngine *m_engine;
    TempDataDir m_dataDir;
    std::unique_ptr<LanguageManager> m_languages;
    FakeVolumeSource *m_volumes = nullptr; // owned by m_appContext
    std::unique_ptr<AppContext> m_appContext;
    std::unique_ptr<QmlTestEnvironment> m_environment;
    TestAppContext *m_previous;
    LanguageManager *m_previousLanguages;
    AppContext *m_previousAppContext;
};
