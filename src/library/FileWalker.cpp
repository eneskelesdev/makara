// SPDX-License-Identifier: GPL-3.0-or-later
#include "FileWalker.h"

#include "MediaNameParser.h"
#include "ScanLog.h"

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QSet>
#include <QStringDecoder>

#include <algorithm>
#include <cerrno>
#include <memory>
#include <optional>
#include <utility>

#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>

// Directories are read with POSIX opendir()/readdir() instead of QDirIterator/QDirListing/QDir::entryList: in Qt 6.10
// those stop listing a directory at the first name that is not valid UTF-8, and every entry after it (whole subtrees)
// silently disappears (T-012 QA). Here such a name is skipped with a warning and the listing goes on.

namespace {

// A directory, identified by device and inode: the same real directory reached twice (symbolic link loops, two links
// to one directory) has the same id whatever path it was reached by.
struct DirId
{
    dev_t dev = 0;
    ino_t ino = 0;

    friend bool operator==(const DirId &, const DirId &) = default;
    friend size_t qHash(const DirId &id, size_t seed = 0) noexcept { return qHashMulti(seed, id.dev, id.ino); }
};

// A directory still to list: its path as reached (encoded file name bytes) and its path relative to the root with a
// trailing '/' (empty for the root).
struct PendingDir
{
    QByteArray path;
    QString relDir;
};

struct DirCloser
{
    void operator()(DIR *dir) const { closedir(dir); }
};

QByteArray childPath(const QByteArray &dir, const char *name)
{
    QByteArray path = dir;
    if (!path.endsWith('/')) {
        path += '/';
    }
    path += name;
    return path;
}

// The name decoded as UTF-8, or no value when it is not valid UTF-8 (such a name cannot round trip through QString).
std::optional<QString> decodeName(const char *name)
{
    QStringDecoder decoder(QStringDecoder::Utf8,
                           QStringDecoder::Flag::Stateless | QStringDecoder::Flag::ConvertInitialBom);
    QString decoded = decoder.decode(QByteArrayView(name));
    if (decoder.hasError()) {
        return std::nullopt;
    }
    return decoded;
}

// A path whose name cannot be stored, printable in a log line: printable ASCII as is, everything else %XX.
QByteArray printableName(const QByteArray &bytes)
{
    return bytes.toPercentEncoding("/ ()[]{}!,;'&+=@~");
}

} // namespace

QList<FoundFile> walkVideoFiles(const QString &root, const std::function<bool()> &cancelled)
{
    QList<FoundFile> found;
    const QByteArray rootPath = QFile::encodeName(QDir::cleanPath(root));
    struct stat rootStat{};
    if (root.isEmpty() || ::stat(rootPath.constData(), &rootStat) != 0 || !S_ISDIR(rootStat.st_mode)) {
        return found;
    }

    QList<PendingDir> pending{{rootPath, QString()}};
    // Symbolic links to directories, entered only after every real directory was listed: a directory reachable both
    // directly and through a link is reported under its own path, whatever order readdir() returns.
    QList<std::pair<PendingDir, DirId>> links;
    QSet<DirId> visited{DirId{.dev = rootStat.st_dev, .ino = rootStat.st_ino}};

    while (!pending.isEmpty() || !links.isEmpty()) {
        if (pending.isEmpty()) {
            std::ranges::sort(links, {}, [](const auto &link) { return link.first.relDir; });
            auto [link, id] = links.takeFirst();
            // Each real directory once: guards against symbolic link loops and duplicate links.
            if (!visited.contains(id)) {
                visited.insert(id);
                pending.append(std::move(link));
            }
            continue;
        }
        const PendingDir dir = pending.takeLast();
        const std::unique_ptr<DIR, DirCloser> stream(opendir(dir.path.constData()));
        if (!stream) {
            qCWarning(lcScan) << "cannot read folder" << QFile::decodeName(dir.path) << ":" << qt_error_string(errno);
            continue;
        }
        const int dirFd = dirfd(stream.get());
        while (true) {
            if (cancelled && cancelled()) {
                std::ranges::sort(found, {}, &FoundFile::relPath);
                return found;
            }
            errno = 0;
            const dirent *entry = readdir(stream.get());
            if (entry == nullptr) {
                if (errno != 0) {
                    qCWarning(lcScan) << "reading folder" << QFile::decodeName(dir.path)
                                      << "failed:" << qt_error_string(errno);
                }
                break;
            }
            const char *rawName = entry->d_name;
            if (rawName[0] == '.') {
                continue; // hidden, and "." / ".."
            }
            const std::optional<QString> name = decodeName(rawName);
            if (!name) {
                qCWarning(lcScan) << "skipping an entry whose name is not valid UTF-8:"
                                  << printableName(childPath(dir.path, rawName));
                continue;
            }
            if (name->startsWith(QChar(0xFEFF))) {
                // Qt's SQLite driver binds text as UTF-16, and SQLite drops a leading U+FEFF there as a byte order
                // mark: the stored path would not round trip (and could merge with the same name without it).
                qCWarning(lcScan) << "skipping an entry whose name starts with U+FEFF:"
                                  << printableName(childPath(dir.path, rawName));
                continue;
            }

            struct stat st{};
            if (fstatat(dirFd, rawName, &st, AT_SYMLINK_NOFOLLOW) != 0) {
                continue;
            }
            const bool isLink = S_ISLNK(st.st_mode);
            if (isLink && fstatat(dirFd, rawName, &st, 0) != 0) {
                continue; // broken link
            }
            const QString relPath = dir.relDir + *name;
            if (S_ISDIR(st.st_mode)) {
                const DirId id{.dev = st.st_dev, .ino = st.st_ino};
                PendingDir child{.path = childPath(dir.path, rawName), .relDir = relPath + u'/'};
                if (isLink) {
                    links.append({std::move(child), id});
                } else if (!visited.contains(id)) {
                    visited.insert(id);
                    pending.append(std::move(child));
                }
                continue;
            }
            if (!S_ISREG(st.st_mode) || !isVideoFile(*name)) {
                continue; // sockets, devices, fifos, other files
            }
            const qint64 size = st.st_size;
            if (isSample(*name, size)) {
                continue;
            }
            found.append(FoundFile{
                .relPath = relPath,
                .sizeBytes = size,
                .mtime = st.st_mtim.tv_sec,
            });
        }
    }
    std::ranges::sort(found, {}, &FoundFile::relPath);
    return found;
}
