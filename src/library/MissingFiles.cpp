// SPDX-License-Identifier: GPL-3.0-or-later
#include "MissingFiles.h"

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QSet>

#include <cerrno>

#include <sys/stat.h>

namespace MissingFiles {

namespace {

bool isGone(const QString &root, const QString &relPath)
{
    QByteArray path = QFile::encodeName(QDir::cleanPath(root));
    const QStringList parts = relPath.split(u'/', Qt::SkipEmptyParts);
    for (const QString &part : parts) {
        path += '/' + QFile::encodeName(part);
        struct stat st{};
        if (::lstat(path.constData(), &st) != 0) {
            return errno == ENOENT || errno == ENOTDIR;
        }
        if (S_ISLNK(st.st_mode) && ::stat(path.constData(), &st) != 0) {
            return false; // the link is there, its target is not (now)
        }
    }
    return false;
}

} // namespace

std::optional<RootId> rootId(const QString &root)
{
    struct stat st{};
    if (root.isEmpty() || ::stat(QFile::encodeName(QDir::cleanPath(root)).constData(), &st) != 0 ||
        !S_ISDIR(st.st_mode)) {
        return std::nullopt;
    }
    return RootId{.dev = st.st_dev, .ino = st.st_ino};
}

QStringList gone(const QString &root, const std::optional<RootId> &before, const QStringList &candidates,
                 const QStringList &found)
{
    if (!before || candidates.isEmpty()) {
        return {};
    }
    QSet<QString> foundFolded;
    foundFolded.reserve(found.size());
    for (const QString &path : found) {
        foundFolded.insert(path.toCaseFolded());
    }
    QStringList result;
    for (const QString &path : candidates) {
        if (foundFolded.contains(path.toCaseFolded()) || isGone(root, path)) {
            result.append(path);
        }
    }
    return rootId(root) == before ? result : QStringList();
}

} // namespace MissingFiles
