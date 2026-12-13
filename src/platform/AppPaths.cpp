// SPDX-License-Identifier: GPL-3.0-or-later
#include "AppPaths.h"

#include <QDir>
#include <QStandardPaths>

namespace AppPaths {

namespace {

QString overriddenOr(const char *variable, QStandardPaths::StandardLocation location)
{
    const QString overridden = qEnvironmentVariable(variable);
    if (!overridden.isEmpty()) {
        return QDir::cleanPath(overridden);
    }
    return QStandardPaths::writableLocation(location);
}

} // namespace

QString configDir()
{
    return overriddenOr("MAKARA_CONFIG_DIR", QStandardPaths::AppConfigLocation);
}

bool ensureConfigDir()
{
    return QDir().mkpath(configDir(), QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
}

QString settingsFile()
{
    return QDir(configDir()).filePath(QStringLiteral("makara.conf"));
}

QString secretsFile()
{
    return QDir(configDir()).filePath(QStringLiteral("secrets.ini"));
}

QString dataDir()
{
    return overriddenOr("MAKARA_DATA_DIR", QStandardPaths::AppDataLocation);
}

QString databaseFile()
{
    return QDir(dataDir()).filePath(QStringLiteral("library.sqlite"));
}

QString imagesDir()
{
    return QDir(dataDir()).filePath(QStringLiteral("images"));
}

QString subtitlesDir()
{
    return QDir(dataDir()).filePath(QStringLiteral("subtitles"));
}

std::expected<void, Error> ensureDataDirs()
{
    for (const QString &dir : {dataDir(), imagesDir(), subtitlesDir()}) {
        if (!QDir().mkpath(dir)) {
            return std::unexpected(Error{.code = ErrorCode::IoError, .detail = QStringLiteral("cannot create ") + dir});
        }
    }
    return {};
}

} // namespace AppPaths
