// SPDX-License-Identifier: GPL-3.0-or-later
#include "TempDataDir.h"

#include <QDir>
#include <QFile>

namespace {
constexpr const char *kDataVariable = "MAKARA_DATA_DIR";
constexpr const char *kConfigVariable = "MAKARA_CONFIG_DIR";
} // namespace

TempDataDir::TempDataDir()
    : m_dir(QDir::tempPath() + QStringLiteral("/makara-tempdata-XXXXXX"))
{
    m_valid = m_dir.isValid() && QDir(m_dir.path()).mkpath(QStringLiteral("data")) &&
              QDir(m_dir.path()).mkpath(QStringLiteral("config"));
    if (m_valid) {
        m_previousData = replace(kDataVariable, dataPath());
        m_previousConfig = replace(kConfigVariable, configPath());
    }
}

TempDataDir::~TempDataDir()
{
    if (m_valid) {
        restore(kDataVariable, m_previousData);
        restore(kConfigVariable, m_previousConfig);
    }
    // m_dir (QTemporaryDir, autoRemove) deletes the tree.
}

bool TempDataDir::isValid() const
{
    return m_valid;
}

QString TempDataDir::path() const
{
    return m_dir.path();
}

QString TempDataDir::dataPath() const
{
    return m_dir.filePath(QStringLiteral("data"));
}

QString TempDataDir::configPath() const
{
    return m_dir.filePath(QStringLiteral("config"));
}

QString TempDataDir::dataFilePath(const QString &relative) const
{
    return QDir(dataPath()).filePath(relative);
}

QString TempDataDir::configFilePath(const QString &relative) const
{
    return QDir(configPath()).filePath(relative);
}

TempDataDir::SavedVariable TempDataDir::replace(const char *name, const QString &value)
{
    SavedVariable saved{.wasSet = qEnvironmentVariableIsSet(name), .value = qgetenv(name)};
    qputenv(name, QFile::encodeName(value));
    return saved;
}

void TempDataDir::restore(const char *name, const SavedVariable &saved)
{
    if (saved.wasSet) {
        qputenv(name, saved.value);
    } else {
        qunsetenv(name);
    }
}
