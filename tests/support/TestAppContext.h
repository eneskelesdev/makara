// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "AssumeFilesProbe.h"
#include "TempDataDir.h"

#include <memory>

class AppContext;
class FakeOpenSubtitlesServer;
class FakeTmdbServer;
class FakeVolumeSource;
class InMemorySecretStore;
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
// TMDB (T-014): a FakeTmdbServer on a free local port is the AppContext's TMDB endpoint, secrets live in an
// InMemorySecretStore that starts with the key "test-key-0000" (so Home shows no "no key" banner unless a test clears
// it), MAKARA_TMDB_API_KEY is ignored (empty environment key) and the key is loaded at once.
// OpenSubtitles (T-038): a FakeOpenSubtitlesServer in the same way; no account is stored.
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
    // Library files count as present unless named missing here.
    [[nodiscard]] AssumeFilesProbe &files() { return m_files; }
    [[nodiscard]] InMemorySecretStore &secrets() const;
    // nullptr while the server is "offline" (setTmdbOnline(false)).
    [[nodiscard]] FakeTmdbServer *tmdbServer() const;
    // false: the fake server stops listening (connections refused = no network); true: it listens on the same port.
    bool setTmdbOnline(bool online);

    // nullptr while that server is "offline".
    [[nodiscard]] FakeOpenSubtitlesServer *openSubtitlesServer() const;
    bool setOpenSubtitlesOnline(bool online);

    static constexpr const char *kTestTmdbKey = "test-key-0000";

    // The context of the engine that is currently running a QML test (nullptr outside qmlEngineAvailable..cleanup).
    [[nodiscard]] static TestAppContext *current();

private:
    QQmlEngine *m_engine;
    TempDataDir m_dataDir;
    std::unique_ptr<LanguageManager> m_languages;
    FakeVolumeSource *m_volumes = nullptr;    // owned by m_appContext
    InMemorySecretStore *m_secrets = nullptr; // owned by m_appContext
    std::unique_ptr<FakeTmdbServer> m_tmdbServer;
    quint16 m_tmdbPort = 0;
    std::unique_ptr<FakeOpenSubtitlesServer> m_openSubtitlesServer;
    quint16 m_openSubtitlesPort = 0;
    AssumeFilesProbe m_files; // used by m_appContext
    std::unique_ptr<AppContext> m_appContext;
    std::unique_ptr<QmlTestEnvironment> m_environment;
    TestAppContext *m_previous;
    LanguageManager *m_previousLanguages;
    AppContext *m_previousAppContext;
};
