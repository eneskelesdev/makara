// SPDX-License-Identifier: GPL-3.0-or-later
#include "TestAppContext.h"

#include "AppContext.h"
#include "Database.h"
#include "FakeOpenSubtitlesServer.h"
#include "FakeTmdbServer.h"
#include "FakeVolumeSource.h"
#include "InMemorySecretStore.h"
#include "QmlTestEnvironment.h"
#include "library/OpenSubtitlesAccountService.h"
#include "library/TmdbKeyProvider.h"
#include "platform/AppPaths.h"
#include "platform/LanguageManager.h"

#include <QtGlobal>

namespace {

TestAppContext *s_current = nullptr;

std::unique_ptr<Database> openTestDatabase()
{
    // TempDataDir points MAKARA_DATA_DIR at the temporary profile, so AppPaths lands there.
    if (auto dirs = AppPaths::ensureDataDirs(); !dirs) {
        qFatal("TestAppContext: cannot create the data directories: %s", qPrintable(dirs.error().detail));
    }
    auto database = Database::open(AppPaths::databaseFile());
    if (!database) {
        qFatal("TestAppContext: cannot open the test database: %s", qPrintable(database.error().detail));
    }
    return std::move(*database);
}

} // namespace

TestAppContext::TestAppContext(QQmlEngine *engine)
    : m_engine(engine)
    , m_languages(std::make_unique<LanguageManager>(
          LanguageManager::Options{.settingsFile = m_dataDir.configFilePath(QStringLiteral("makara.conf"))}))
    , m_previous(s_current)
    , m_previousLanguages(LanguageManager::current())
    , m_previousAppContext(AppContext::current())
{
    s_current = this;
    LanguageManager::setCurrent(m_languages.get());
    m_languages->attachEngine(engine);

    auto volumes = std::make_unique<FakeVolumeSource>();
    m_volumes = volumes.get();
    m_tmdbServer = std::make_unique<FakeTmdbServer>();
    if (!m_tmdbServer->listen()) {
        qFatal("TestAppContext: the fake TMDB server cannot listen");
    }
    m_tmdbPort = m_tmdbServer->port();
    m_openSubtitlesServer = std::make_unique<FakeOpenSubtitlesServer>();
    if (!m_openSubtitlesServer->listen()) {
        qFatal("TestAppContext: the fake OpenSubtitles server cannot listen");
    }
    const QUrl openSubtitlesBase = m_openSubtitlesServer->apiBaseUrl();
    m_openSubtitlesPort = static_cast<quint16>(openSubtitlesBase.port());
    auto secrets = std::make_unique<InMemorySecretStore>();
    secrets->setValues({{SecretStore::kTmdbApiKey.toString(), QString::fromLatin1(kTestTmdbKey)}});
    m_secrets = secrets.get();
    m_appContext = std::make_unique<AppContext>(AppContext::Parts{
        .database = openTestDatabase(),
        .volumes = std::move(volumes),
        .clock = nullptr,
        .probe = &m_files,
        .settingsFile = AppPaths::settingsFile(),
        .subtitlesDir = AppPaths::subtitlesDir(),
        .scanBatchSize = 200,
        // The QML tests script folders and rows themselves; a background scan would race their checks.
        .scanAddedFolders = false,
        .tmdbEndpoints =
            TmdbClient::Endpoints{.apiBase = m_tmdbServer->apiBaseUrl(), .imageBase = m_tmdbServer->imageBaseUrl()},
        .secrets = std::move(secrets),
        .tmdbEnvironmentKey = QString(),
        .imagesDir = AppPaths::imagesDir(),
        .metadataLanguage = {},
        // Like scans: the QML tests script rows themselves; background matching would race their checks.
        .autoMatch = false,
        .sleepInhibitor = nullptr,
        .openSubtitlesBase = openSubtitlesBase,
    });
    AppContext::setCurrent(m_appContext.get());
    m_appContext->tmdbKeys().load();
    m_appContext->openSubtitlesAccount().load();
    m_environment = std::make_unique<QmlTestEnvironment>(*this);
}

TestAppContext::~TestAppContext()
{
    m_environment.reset();
    AppContext::setCurrent(m_previousAppContext);
    m_appContext.reset();
    m_tmdbServer.reset();
    m_openSubtitlesServer.reset();
    s_current = m_previous;
    LanguageManager::setCurrent(m_previousLanguages);
}

QQmlEngine *TestAppContext::engine() const
{
    return m_engine;
}

const TempDataDir &TestAppContext::dataDir() const
{
    return m_dataDir;
}

LanguageManager &TestAppContext::languages() const
{
    return *m_languages;
}

AppContext &TestAppContext::appContext() const
{
    return *m_appContext;
}

FakeVolumeSource &TestAppContext::volumes() const
{
    return *m_volumes;
}

QmlTestEnvironment &TestAppContext::environment() const
{
    return *m_environment;
}

TestAppContext *TestAppContext::current()
{
    return s_current;
}

InMemorySecretStore &TestAppContext::secrets() const
{
    return *m_secrets;
}

FakeTmdbServer *TestAppContext::tmdbServer() const
{
    return m_tmdbServer.get();
}

bool TestAppContext::setTmdbOnline(bool online)
{
    if (!online) {
        m_tmdbServer.reset();
        return true;
    }
    if (m_tmdbServer) {
        return true;
    }
    m_tmdbServer = std::make_unique<FakeTmdbServer>();
    return m_tmdbServer->listen(m_tmdbPort);
}

FakeOpenSubtitlesServer *TestAppContext::openSubtitlesServer() const
{
    return m_openSubtitlesServer.get();
}

bool TestAppContext::setOpenSubtitlesOnline(bool online)
{
    if (!online) {
        m_openSubtitlesServer.reset();
        return true;
    }
    if (m_openSubtitlesServer) {
        return true;
    }
    m_openSubtitlesServer = std::make_unique<FakeOpenSubtitlesServer>();
    return m_openSubtitlesServer->listen(m_openSubtitlesPort);
}
