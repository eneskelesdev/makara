// SPDX-License-Identifier: GPL-3.0-or-later
#include "TestAppContext.h"

namespace {
TestAppContext *s_current = nullptr;
} // namespace

TestAppContext::TestAppContext(QQmlEngine *engine)
    : m_engine(engine)
    , m_previous(s_current)
{
    s_current = this;
}

TestAppContext::~TestAppContext()
{
    s_current = m_previous;
}

QQmlEngine *TestAppContext::engine() const
{
    return m_engine;
}

const TempDataDir &TestAppContext::dataDir() const
{
    return m_dataDir;
}

TestAppContext *TestAppContext::current()
{
    return s_current;
}
