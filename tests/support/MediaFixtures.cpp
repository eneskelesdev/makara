// SPDX-License-Identifier: GPL-3.0-or-later
#include "MediaFixtures.h"

#include <QDir>
#include <QFile>

namespace MediaFixtures {

QString directory()
{
    const QString fromEnvironment = qEnvironmentVariable("MAKARA_MEDIA_FIXTURES_DIR");
    return fromEnvironment.isEmpty() ? QStringLiteral(MAKARA_MEDIA_FIXTURES_DIR) : fromEnvironment;
}

QString path(const QString &fileName)
{
    return QDir(directory()).filePath(fileName);
}

Status status()
{
    if (QFile::exists(path(QStringLiteral(".complete")))) {
        return Status::Ready;
    }
    if (QFile::exists(path(QStringLiteral(".ffmpeg-missing")))) {
        return Status::FfmpegMissing;
    }
    return Status::NotGenerated;
}

} // namespace MediaFixtures
