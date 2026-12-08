// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QFileInfo>
#include <QString>

// Read-only questions about the file system, behind an interface so FolderLocator stays testable (ADR-010).
class FileSystemProbe
{
public:
    FileSystemProbe() = default;
    virtual ~FileSystemProbe() = default;
    FileSystemProbe(const FileSystemProbe &) = delete;
    FileSystemProbe &operator=(const FileSystemProbe &) = delete;
    FileSystemProbe(FileSystemProbe &&) = delete;
    FileSystemProbe &operator=(FileSystemProbe &&) = delete;

    [[nodiscard]] virtual bool exists(const QString &path) const = 0;
    // A directory whose entries can be listed.
    [[nodiscard]] virtual bool isReadableDir(const QString &path) const = 0;
};

class RealFileSystemProbe final : public FileSystemProbe
{
public:
    [[nodiscard]] bool exists(const QString &path) const override { return QFileInfo::exists(path); }
    [[nodiscard]] bool isReadableDir(const QString &path) const override
    {
        const QFileInfo info(path);
        return info.isDir() && info.isReadable() && info.isExecutable();
    }

    // Process-wide instance for production wiring.
    [[nodiscard]] static const RealFileSystemProbe &instance()
    {
        static const RealFileSystemProbe probe;
        return probe;
    }
};
