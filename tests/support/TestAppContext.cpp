// SPDX-License-Identifier: GPL-3.0-or-later
#include "TestAppContext.h"

#include "AppContext.h"
#include "Database.h"
#include "FakeVolumeSource.h"
#include "QmlTestEnvironment.h"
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
    m_appContext = std::make_unique<AppContext>(AppContext::Parts{
        .database = openTestDatabase(),
        .volumes = std::move(volumes),
        .clock = nullptr,
        .probe = nullptr,
        .settingsFile = AppPaths::settingsFile(),
        .subtitlesDir = AppPaths::subtitlesDir(),
        .scanBatchSize = 200,
        // The QML tests script folders and rows themselves; a background scan would race their checks.
        .scanAddedFolders = false,
        .tmdbEndpoints = std::nullopt,
    });
    AppContext::setCurrent(m_appContext.get());
    m_environment = std::make_unique<QmlTestEnvironment>(*this);
}

TestAppContext::~TestAppContext()
{
    m_environment.reset();
    AppContext::setCurrent(m_previousAppContext);
    m_appContext.reset();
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
