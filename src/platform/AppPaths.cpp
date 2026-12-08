// SPDX-License-Identifier: GPL-3.0-or-later
#include "AppPaths.h"

#include <QDir>
#include <QStandardPaths>

namespace AppPaths {

QString configDir()
{
    const QString overridden = qEnvironmentVariable("MAKARA_CONFIG_DIR");
    if (!overridden.isEmpty()) {
        return QDir::cleanPath(overridden);
    }
    return QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
}

QString settingsFile()
{
    return QDir(configDir()).filePath(QStringLiteral("makara.conf"));
}

} // namespace AppPaths
