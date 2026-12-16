// SPDX-License-Identifier: GPL-3.0-or-later
#include "PlayGate.h"

#include "library/FolderService.h"
#include "library/ScanService.h"
#include "platform/FileSystemProbe.h"
#include "ui/PlayRequest.h"
#include "ui/Router.h"
#include "ui/UiLog.h"

#include <QDir>

using namespace Qt::StringLiterals;

PlayGate::PlayGate(Database &database, FolderService &folders, ScanService &scans, Router &router,
                   const FileSystemProbe &probe, Options options, QObject *parent)
    : QObject(parent)
    , m_folders(folders)
    , m_scans(scans)
    , m_router(router)
    , m_probe(probe)
    , m_queries(database)
{
    m_foundTimer.setSingleShot(true);
    m_foundTimer.setInterval(options.foundDelay);
    connect(&m_foundTimer, &QTimer::timeout, this, &PlayGate::start);
    connect(&folders, &FolderService::foldersChanged, this, [this] {
        // "File not found" stays until it is answered.
        if (!m_state.isEmpty() && m_state != u"notFound"_s) {
            evaluate(false);
        }
    });
}

bool PlayGate::play(const PlayableFile &file, double startSeconds)
{
    const std::optional<FolderInfo> folder = m_folders.folder(file.folderId);
    if (file.fileId <= 0 || !folder) {
        return false;
    }
    cancel();
    m_file = file;
    m_startSeconds = startSeconds;
    if (folder->status == FolderStatus::Online && m_probe.exists(QDir(folder->absPath).filePath(file.relPath))) {
        start();
    } else {
        evaluate(false);
    }
    return true;
}

void PlayGate::retry()
{
    if (m_state != u"waiting"_s && m_state != u"stillMissing"_s) {
        return;
    }
    m_folders.refresh(); // evaluates if something changed
    if (m_state == u"waiting"_s) {
        evaluate(true);
    }
}

void PlayGate::cancel()
{
    m_foundTimer.stop();
    m_file = {};
    setState({});
}

void PlayGate::rescan()
{
    const qint64 folderId = m_file.folderId;
    cancel();
    if (folderId > 0) {
        m_folders.refresh();
        m_scans.scanFolder(folderId);
    }
}

void PlayGate::evaluate(bool retried)
{
    const std::optional<FolderInfo> folder = m_folders.folder(m_file.folderId);
    if (!folder) {
        cancel();
        return;
    }
    const QString path = QDir(folder->absPath).filePath(m_file.relPath);
    switch (folder->status) {
    case FolderStatus::Offline:
        m_foundTimer.stop();
        setState(retried || m_state == u"stillMissing"_s ? u"stillMissing"_s : u"waiting"_s, folder->diskName);
        return;
    case FolderStatus::DuplicateUuid:
        m_foundTimer.stop();
        setState(u"duplicate"_s, folder->diskName);
        return;
    case FolderStatus::Online:
        if (m_probe.exists(path)) {
            setState(u"found"_s, folder->diskName);
            if (!m_foundTimer.isActive()) {
                m_foundTimer.start();
            }
            return;
        }
        break;
    case FolderStatus::MissingOnDisk:
        break;
    }
    m_foundTimer.stop();
    qCInfo(lcUi) << "play: file" << m_file.fileId << "is not on its disk";
    setState(u"notFound"_s, folder->diskName, path);
}

void PlayGate::start()
{
    const PlayableFile file = m_file;
    const std::optional<FolderInfo> folder = m_folders.folder(file.folderId);
    cancel(); // the dialog closes before the player takes the keyboard
    if (!folder) {
        return;
    }
    m_router.play({.fileId = file.fileId,
                   .mode = m_startSeconds > 0.0 ? PlayRequest::Mode::Resume : PlayRequest::Mode::Start,
                   .filePath = QDir(folder->absPath).filePath(file.relPath),
                   .startSeconds = m_startSeconds,
                   .title = m_queries.playTitle(file.fileId).value_or(QString())});
}

void PlayGate::setState(const QString &state, const QString &diskName, const QString &expectedPath)
{
    if (m_state == state && m_diskName == diskName && m_expectedPath == expectedPath) {
        return;
    }
    m_state = state;
    m_diskName = diskName;
    m_expectedPath = expectedPath;
    emit stateChanged();
}
