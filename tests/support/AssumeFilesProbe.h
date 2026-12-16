// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "platform/FileSystemProbe.h"

#include <QSet>

// The real file system, except that every file is there unless `missing` names it: most tests write library rows
// without files.
class AssumeFilesProbe final : public FileSystemProbe
{
public:
    [[nodiscard]] bool exists(const QString &path) const override { return !missing.contains(path); }
    [[nodiscard]] bool isReadableDir(const QString &path) const override
    {
        return RealFileSystemProbe::instance().isReadableDir(path);
    }

    QSet<QString> missing;
};
