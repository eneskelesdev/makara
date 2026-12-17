// SPDX-License-Identifier: GPL-3.0-or-later
#include "FileOpener.h"

#include "MediaNameParser.h"
#include "library/FolderService.h"
#include "platform/FolderLocator.h"
#include "ui/PlayRequest.h"
#include "ui/Router.h"
#include "ui/UiLog.h"

#include <QDir>
#include <QFileInfo>
#include <QtConcurrentRun>

FileOpener::FileOpener(Database &database, const Clock &clock, FolderService &folders, Router &router, QObject *parent)
    : QObject(parent)
    , m_queries(database)
    , m_files(database, clock)
    , m_states(database, clock)
    , m_externalStates(database, clock)
    , m_folders(folders)
    , m_router(router)
{}

bool FileOpener::isVideo(const QUrl &file)
{
    return file.isLocalFile() && isVideoFile(file.fileName());
}

void FileOpener::open(const QUrl &file)
{
    if (file.isLocalFile()) {
        openPath(file.toLocalFile());
    }
}

void FileOpener::openPath(const QString &path)
{
    if (path.isEmpty()) {
        return;
    }
    const QString absolute = QDir::cleanPath(QDir::current().absoluteFilePath(path));
    QtConcurrent::run([absolute] {
        const QFileInfo info(absolute);
        return info.isFile() ? info.canonicalFilePath() : QString();
    }).then(this, [this, absolute, request = ++m_request](const QString &canonical) {
        if (request == m_request) {
            play(absolute, canonical);
        }
    });
}

void FileOpener::play(const QString &path, const QString &canonicalPath)
{
    PlayRequest request{.filePath = path};
    if (canonicalPath.isEmpty()) {
        m_router.play(request); // the player says that it cannot be played
        return;
    }
    qint64 id = libraryFile(path);
    if (id == 0) {
        id = libraryFile(canonicalPath);
    }
    std::expected<std::optional<PlaybackState>, Error> state;
    if (id > 0) {
        request.fileId = id;
        request.title = m_queries.playTitle(id).value_or(QString());
        state = m_states.get(id);
    } else if (const auto external = m_externalStates.idFor(canonicalPath)) {
        request.fileId = ExternalPlaybackRepository::playerFileId(*external);
        state = m_externalStates.get(*external);
    } else {
        state = std::unexpected(external.error());
    }
    if (!state) {
        qCWarning(lcUi) << "cannot read the progress of an opened file:" << state.error().detail;
    } else if (*state) {
        request.startSeconds = (*state)->positionS.value_or(0.0);
    }
    request.mode = request.startSeconds > 0.0 ? PlayRequest::Mode::Resume : PlayRequest::Mode::Start;
    m_router.play(request);
}

qint64 FileOpener::libraryFile(const QString &path) const
{
    for (const FolderInfo &folder : m_folders.folders()) {
        if (folder.status != FolderStatus::Online || !FolderLocator::isPathWithin(path, folder.absPath)) {
            continue;
        }
        const auto file = m_files.findByPath(folder.id, QDir(folder.absPath).relativeFilePath(path));
        if (file && *file) {
            return (*file)->id;
        }
    }
    return 0;
}
