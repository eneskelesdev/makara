// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "TempDataDir.h"

#include <memory>

class LanguageManager;
class QQmlEngine;

// QML test hook (qml_test_main.cpp, qmlEngineAvailable): one instance per QML engine, created before any QML file is
// loaded. It owns everything a QML test needs from C++: an isolated data/config directory and the LanguageManager the
// QML singleton returns (settings in the temporary config directory, installed as LanguageManager::current() and
// attached to the engine for retranslation). Once AppContext
// exists (ADR-010) it also builds the fake service graph here (FakePlayerEngine, FakeVolumeSource,
// InMemorySecretStore, fake HTTP base URLs, temporary database) and installs it as AppContext::current(), so the
// QML singletons' create() functions return fakes.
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

    // The context of the engine that is currently running a QML test (nullptr outside qmlEngineAvailable..cleanup).
    [[nodiscard]] static TestAppContext *current();

private:
    QQmlEngine *m_engine;
    TempDataDir m_dataDir;
    std::unique_ptr<LanguageManager> m_languages;
    TestAppContext *m_previous;
    LanguageManager *m_previousLanguages;
};
