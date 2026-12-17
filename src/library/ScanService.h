// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "platform/FolderLocator.h"
#include "repositories/MediaFileRepository.h"

#include <QFuture>
#include <QFutureWatcher>
#include <QList>
#include <QObject>
#include <QString>

#include <memory>

class Clock;
class Database;
class FolderService;

// What a scan worker sends to the main thread (value type).
struct ScanBatch
{
    int total = -1;           // >= 0: the listing is done and found this many video files (no files in this result)
    QList<ScannedFile> files; // new or changed files to write
    int newCount = 0;         // how many of `files` have no row yet
    int handled = 0;          // video files this batch accounts for (written or unchanged)
    QList<qint64> missing;    // last result only: known files that are gone (MissingFiles)
};

// Progress of the library scan for the interface (US-003 "N / M dosya"). Value type; QML value type `scanState`.
struct ScanState
{
    Q_GADGET
    Q_PROPERTY(bool running MEMBER running FINAL)
    Q_PROPERTY(qint64 folderId MEMBER folderId FINAL)
    Q_PROPERTY(QString folderName MEMBER folderName FINAL)
    Q_PROPERTY(int done MEMBER done FINAL)
    Q_PROPERTY(int total MEMBER total FINAL)
    Q_PROPERTY(int queued MEMBER queued FINAL)

public:
    bool running = false; // a folder is being scanned (listing, parsing or writing)
    qint64 folderId = 0;  // the folder being scanned; 0 when idle
    QString folderName;   // its name (FolderInfo::name)
    int done = 0;         // video files handled so far (written, or unchanged and skipped)
    int total = 0;        // video files of the folder; 0 while the folder is still being listed
    int queued = 0;       // scans waiting after this one

    friend bool operator==(const ScanState &, const ScanState &) = default;
};

// Incremental library scan (US-003, US-021, US-033; ADR-010 thread model).
//
// One folder at a time. A scan request for a folder that is already running or waiting is queued once more / not
// duplicated: the same folder is never scanned in parallel. Before a scan starts the folder state is resolved again
// (FolderService::refresh()); only an Online folder is scanned. Offline, MissingOnDisk and DuplicateUuid folders are
// skipped: no row of theirs is added, changed or deleted (US-021, US-030, US-033). A scan never deletes rows.
//
// Missing files (US-030): once the listing is complete the worker checks which known files are gone (MissingFiles: the
// system says so, unreadable places and broken links do not count). They are marked `missing` at the end of the scan,
// after the folder was resolved again and is still Online at the same path; they keep their match and playback state
// and become `present` again when a later scan finds the file at its path.
//
// Worker thread (QtConcurrent::run): walkVideoFiles() (listing, sample filter) -> total known -> per file: unchanged
// known rows (same size, mtime, present) are skipped (unless the folder's parser_version is below
// kMediaNameParserVersion: then they are parsed again too, except rows matched by hand), every other file is parsed
// (parseMediaPath(), isExtra()) and sent to the main thread in batches (<= Options::batchSize files and as many handled
// files). The worker reads only a value copy of the folder's known rows; it never touches the database or a QObject.
// Main thread: each batch is written in one transaction (MediaFileRepository::upsertBatch(): new rows pending, or
// unmatched / parse_failed when the parse gave Unknown, extras included), then `done` grows. At the end
// library_folders.last_scan_at and parser_version (= kMediaNameParserVersion) are set, the folder list is refreshed
// (item count) and scanFinished() is emitted.
//
// Rows are keyed by (folder_id, rel_path) with rel_path relative to the folder, so a disk mounted at another path
// (US-033) finds the same rows: nothing is duplicated. Playback state and manual matches are never touched.
//
// A scan is cancelled when its folder is removed or stops being Online; files written by then stay, parser_version
// does not change (the next scan parses everything again). Never writes into
// a library folder (NFR-08). Main thread only. QML singleton `Scanner` (qml/registration/LibraryRegistration.h).
class ScanService : public QObject
{
    Q_OBJECT

    Q_PROPERTY(ScanState scanState READ scanState NOTIFY scanStateChanged FINAL)

public:
    struct Options
    {
        int batchSize = 200; // files per transaction / progress step, clamped to 1..500
        // Scan a folder when FolderService::scanRequested() names it (a folder was added) and when it is Online again
        // (US-023: its disk was connected). QML tests that script the folder list without scanning turn this off.
        bool followScanRequests = true;
    };

    ScanService(Database &database, FolderService &folders, const Clock &clock, Options options,
                QObject *parent = nullptr);
    ~ScanService() override; // cancels a running scan and waits for its worker

    ScanService(const ScanService &) = delete;
    ScanService &operator=(const ScanService &) = delete;
    ScanService(ScanService &&) = delete;
    ScanService &operator=(ScanService &&) = delete;

    // Queues an incremental scan of the folder (see class comment). Connected to Folders.scanRequested.
    Q_INVOKABLE void scanFolder(qint64 folderId);
    // Queues every folder that is Online now (app start, Settings > Library "Rescan").
    Q_INVOKABLE void rescanAll();

    [[nodiscard]] ScanState scanState() const;
    [[nodiscard]] bool isIdle() const; // nothing running, nothing queued

signals:
    void scanStateChanged();
    // The folder's scan completed (not emitted for a skipped or cancelled scan). `addedCount`: new rows only, not the
    // ones parsed again (T-015 matches every pending row of the folder).
    void scanFinished(qint64 folderId, int addedCount);
    // The queue ran empty.
    void idle();

private:
    void startNext();
    void onResultsReady(int begin, int end);
    void onWorkerFinished();
    void cancelCurrent(const char *why);
    void onFolderStatusChanged(qint64 folderId, FolderStatus status);
    void onFoldersChanged();
    void setState(const ScanState &state);
    void finishCurrent();
    void markMissing();

    struct Running;

    Database &m_database;
    FolderService &m_folders;
    const Clock &m_clock;
    Options m_options;
    QList<qint64> m_queue;
    std::unique_ptr<Running> m_running;
    QFutureWatcher<ScanBatch> *m_watcher;
    ScanState m_state;
};
