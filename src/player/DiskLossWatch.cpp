// SPDX-License-Identifier: GPL-3.0-or-later
#include "DiskLossWatch.h"

#include "PlayerController.h"
#include "PlayerLog.h"
#include "library/FolderService.h"

DiskLossWatch::DiskLossWatch(Database &database, const Clock &clock, FolderService &folders, PlayerController &player,
                             QObject *parent)
    : QObject(parent)
    , m_files(database, clock)
    , m_states(database, clock)
    , m_folders(folders)
    , m_player(player)
{
    connect(&player, &PlayerController::fileChanged, this, &DiskLossWatch::onFileChanged);
    connect(&player, &PlayerController::failedChanged, this, [this] {
        if (m_folderId > 0 && m_player.failed()) {
            m_folders.refresh(); // a disk that is still listed but cannot be read
            check();
        }
    });
    connect(&folders, &FolderService::foldersChanged, this, &DiskLossWatch::check);
}

void DiskLossWatch::onFileChanged()
{
    m_folderId = 0;
    m_folderPath.clear();
    if (m_player.fileId() > 0) {
        if (const auto file = m_files.find(m_player.fileId()); file && *file) {
            m_folderId = (*file)->folderId;
            if (const auto folder = m_folders.folder(m_folderId)) {
                m_folderPath = folder->absPath;
            }
        }
    }
    dismiss();
}

void DiskLossWatch::dismiss()
{
    if (m_lost) {
        m_lost = false;
        emit lostChanged();
    }
}

void DiskLossWatch::check()
{
    if (m_folderId <= 0 || !m_player.engine()) {
        return;
    }
    const std::optional<FolderInfo> folder = m_folders.folder(m_folderId);
    if (!folder) {
        return; // removed from the library: the file itself is still there
    }
    const bool unreadable = folder->status == FolderStatus::MissingOnDisk ||
                            (folder->status == FolderStatus::Online && folder->absPath != m_folderPath);
    if (folder->status != FolderStatus::Offline && !(m_player.failed() && unreadable)) {
        return;
    }
    const qint64 fileId = m_player.fileId();
    qCWarning(lcPlayer) << "the disk of the playing file" << fileId << "is gone";
    // Stores the position and only asks the engine to stop; nothing it still reports counts. fileChanged() ends the
    // watch.
    m_player.detachEngine(m_player.engine());
    m_diskName = folder->diskName;
    m_savedPosition = -1.0;
    if (const auto state = m_states.get(fileId); state && *state) {
        m_savedPosition = (*state)->positionS.value_or(-1.0);
    }
    m_lost = true;
    emit lostChanged();
}
