// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "Error.h"
#include "library/FolderInfo.h"
#include "platform/FolderLocator.h"
#include "ui/FolderListModel.h" // complete type for the `model` property

#include <QList>
#include <QObject>
#include <QString>
#include <QUrl>

#include <expected>
#include <optional>

class Clock;
class Database;
class FileSystemProbe;
struct MediaFileRecord;
class VolumeSource;

// Library folders (US-002, US-021, US-023, US-033; architecture `Folders`): add, remove, current state.
//
// A folder is stored by disk identity (ADR-006): (identity_mode, volume_uuid, rel_path). Every VolumeSource::changed()
// re-resolves all folders right away (FolderLocator), so a state change is visible as soon as the volume source
// reports it (LinuxVolumeSource: <= 5 s). A folder found at a new path gets that path stored (previous path kept for
// the "mounted at a new path" note) and its disk's label / mount point are remembered (volumes table) to name it while
// it is offline. Records of a folder that is not Online are never deleted or marked missing here (US-021, US-030).
//
// Never writes into a library folder (NFR-08): removal deletes Makara's own rows (folder, files, playback state,
// subtitle rows by cascade, orphaned movies/series) and the subtitle copies below `Options::subtitlesDir` only.
//
// Main thread only (Database). QML singleton `Folders` (qml/registration/LibraryRegistration.h).
class FolderService : public QObject
{
    Q_OBJECT

    Q_PROPERTY(FolderListModel *model READ model CONSTANT FINAL)
    // Disk name of the first folder whose disk UUID is on more than one device; empty if none (S-08 warning).
    Q_PROPERTY(QString duplicateDiskName READ duplicateDiskName NOTIFY foldersChanged FINAL)
    // Files marked missing (US-030) in the folders that are Online: what cleanMissing() can remove.
    Q_PROPERTY(int missingCount READ missingCount NOTIFY foldersChanged FINAL)

public:
    enum class AddError {
        Unreadable, // missing, not a directory, or not listable ("err_folder_read")
        Duplicate,  // the folder, one below or one above it is already in the library ("err_folder_dup")
        Storage,    // database error
    };

    struct Options
    {
        // AppPaths::subtitlesDir(): subtitles/<file_id>/ copies, deleted with their folder. Empty: none deleted.
        QString subtitlesDir;
    };

    FolderService(Database &database, VolumeSource &volumes, const Clock &clock, const FileSystemProbe &probe,
                  Options options, QObject *parent = nullptr);
    ~FolderService() override;

    FolderService(const FolderService &) = delete;
    FolderService &operator=(const FolderService &) = delete;
    FolderService(FolderService &&) = delete;
    FolderService &operator=(FolderService &&) = delete;

    // Adds the directory at `path`. Symbolic links are resolved first (QFileInfo::canonicalFilePath()), so identity
    // and the duplicate check see the real location. Duplicate check: same disk (UUID, case-insensitive) and one
    // rel_path within the other, whatever the disk's mount point is now; or the same / a nested absolute path for
    // path-mode folders and folders that are currently reachable. On success the list is updated and
    // scanRequested(id) is emitted before returning.
    [[nodiscard]] std::expected<FolderInfo, AddError> addFolder(const QString &path);
    // True if the folder can be added but its location does not last (tmpfs, gvfs share; T-050): the user is asked
    // before addFolder(). False for a folder addFolder() refuses anyway, so its error is shown without a question.
    [[nodiscard]] bool needsTemporaryWarning(const QString &path) const;
    // Removes the folder and Makara's records of it (see class comment). The folder may be offline. NotFound if
    // there is no such folder.
    [[nodiscard]] std::expected<void, Error> removeFolder(qint64 id);

    [[nodiscard]] QList<FolderInfo> folders() const;
    [[nodiscard]] std::optional<FolderInfo> folder(qint64 id) const;
    [[nodiscard]] FolderListModel *model() const;
    [[nodiscard]] QString duplicateDiskName() const;
    [[nodiscard]] int missingCount() const;

    // Removes the records (match, playback state, subtitles) of the missing files of every Online folder and returns
    // their number. A file that is back at its path is kept and its folder scanned (scanRequested).
    [[nodiscard]] std::expected<int, Error> removeMissing();

    // Re-resolves every folder against the current volume list (connected to VolumeSource::changed()).
    void refresh();

    // QML: `Folders.addFromUrl(folderDialog.selectedFolder)`. Returns "" on success, else the translated error.
    Q_INVOKABLE QString addFromUrl(const QUrl &url);
    // QML (Home's setup screen, toast): like addFromUrl() but returns the translation ID of the error ("" on success),
    // so an open toast follows a language change (qsTrId(id)).
    Q_INVOKABLE QString addFromUrlId(const QUrl &url);
    // QML: needsTemporaryWarning() of a FolderDialog result.
    Q_INVOKABLE bool isTemporaryUrl(const QUrl &url) const;
    // QML: removes after the user confirmed. Returns "" on success, else the translated error.
    Q_INVOKABLE QString remove(qint64 id);

    // QML: removeMissing() after the user confirmed. Returns "" on success, else the translated error.
    Q_INVOKABLE QString cleanMissing();

    // Translated message of an add error (err_folder_read, err_folder_dup, err_library_db).
    [[nodiscard]] static QString errorMessage(AddError error);
    // Translation ID of errorMessage(): "err_folder_read", "err_folder_dup" or "err_library_db".
    [[nodiscard]] static const char *errorMessageId(AddError error);

signals:
    // Folders were added or removed, or a folder's data (state, path, disk name, count) changed.
    void foldersChanged();
    // A folder's state changed after a volume change (not emitted for added or removed folders). Scanning (T-012),
    // playback (T-032) and banners (T-034) follow it.
    void statusChanged(qint64 folderId, FolderStatus status);
    // A newly added folder should be scanned (T-012).
    void scanRequested(qint64 folderId);

private:
    // Every check of addFolder(); nothing is stored.
    [[nodiscard]] std::expected<PathIdentity, AddError> checkFolder(const QString &path) const;
    [[nodiscard]] FolderInfo resolveOne(FolderRecord record);
    void deleteSubtitleCopies(const QList<MediaFileRecord> &files) const;

    Database &m_database;
    VolumeSource &m_volumes;
    const Clock &m_clock;
    const FileSystemProbe &m_probe;
    Options m_options;
    FolderListModel *m_model;
};
