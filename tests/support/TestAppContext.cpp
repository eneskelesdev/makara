// SPDX-License-Identifier: GPL-3.0-or-later
#include "TestAppContext.h"

#include "platform/LanguageManager.h"

namespace {
TestAppContext *s_current = nullptr;
} // namespace

TestAppContext::TestAppContext(QQmlEngine *engine)
    : m_engine(engine)
    , m_languages(std::make_unique<LanguageManager>(
          LanguageManager::Options{.settingsFile = m_dataDir.configFilePath(QStringLiteral("makara.conf"))}))
    , m_previous(s_current)
    , m_previousLanguages(LanguageManager::current())
{
    s_current = this;
    LanguageManager::setCurrent(m_languages.get());
    m_languages->attachEngine(engine);
}

TestAppContext::~TestAppContext()
{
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

TestAppContext *TestAppContext::current()
{
    return s_current;
}
