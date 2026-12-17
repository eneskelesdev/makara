// SPDX-License-Identifier: GPL-3.0-or-later
#include "ScanService.h"

#include "Clock.h"
#include "Database.h"
#include "FileWalker.h"
#include "MediaNameParser.h"
#include "MissingFiles.h"
#include "ScanLog.h"
#include "library/FolderService.h"
#include "repositories/FolderRepository.h"

#include <QElapsedTimer>
#include <QHash>
#include <QPromise>
#include <QSet>
#include <QtConcurrentRun>

#include <algorithm>
#include <utility>

namespace {

constexpr int kMaxBatchSize = 500; // rows per transaction (T-012)

// What the worker needs to know about a row that already exists (value copy taken on the main thread).
struct KnownFile
{
    qint64 id = 0;
    std::optional<qint64> sizeBytes;
    std::optional<qint64> mtime;
    bool present = true;
    bool manualMatch = false;
};

QString logError(const Error &error)
{
    return QString::fromLatin1(errorCodeName(error.code)) + QLatin1String(": ") + error.detail;
}

ParsedKind toParsedKind(ParsedMedia::Kind kind)
{
    switch (kind) {
    case ParsedMedia::Kind::Movie:
        return ParsedKind::Movie;
    case ParsedMedia::Kind::Episode:
        return ParsedKind::Episode;
    case ParsedMedia::Kind::Unknown:
        break;
    }
    return ParsedKind::Unknown;
}

ScannedFile toScannedFile(const FoundFile &file)
{
    const ParsedMedia parsed = parseMediaPath(file.relPath);
    return ScannedFile{
        .relPath = file.relPath,
        .sizeBytes = file.sizeBytes,
        .mtime = file.mtime,
        .parsedKind = toParsedKind(parsed.kind),
        .parsedTitle = parsed.title,
        .parsedYear = parsed.year,
        .parsedSeason = parsed.season,
        .parsedEpisode = parsed.episode,
        .seriesGroupKey = parsed.seriesGroupKey,
        .parsedSeasonAssumed = parsed.seasonAssumed,
        .isExtra = isExtra(file.relPath),
    };
}

// Worker thread: no database, no QObject; reads only its arguments (values). `reparseAll`: the folder was last scanned
// with an older parser (kMediaNameParserVersion), so unchanged files are parsed again too, except rows matched by hand.
void runScan(QPromise<ScanBatch> &promise, const QString &root, const QHash<QString, KnownFile> &known, int batchSize,
             bool reparseAll)
{
    const std::optional<MissingFiles::RootId> rootId = MissingFiles::rootId(root);
    const QList<FoundFile> found = walkVideoFiles(root, [&promise] { return promise.isCanceled(); });
    if (promise.isCanceled()) {
        return;
    }
    ScanBatch header;
    header.total = static_cast<int>(found.size());
    promise.addResult(std::move(header));

    ScanBatch batch;
    for (const FoundFile &file : found) {
        if (promise.isCanceled()) {
            return;
        }
        ++batch.handled;
        const auto row = known.constFind(file.relPath);
        const bool unchanged =
            row != known.cend() && row->present && row->sizeBytes == file.sizeBytes && row->mtime == file.mtime;
        if (!unchanged || (reparseAll && !row->manualMatch)) {
            batch.files.append(toScannedFile(file));
            if (row == known.cend()) {
                ++batch.newCount;
            }
        }
        if (batch.handled >= batchSize) {
            promise.addResult(std::exchange(batch, ScanBatch{}));
        }
    }

    QStringList paths;
    paths.reserve(found.size());
    for (const FoundFile &file : found) {
        paths.append(file.relPath);
    }
    const QSet<QString> listed(paths.cbegin(), paths.cend());
    QStringList candidates;
    for (auto row = known.cbegin(); row != known.cend(); ++row) {
        if (row->present && !listed.contains(row.key())) {
            candidates.append(row.key());
        }
    }
    const QStringList gone = MissingFiles::gone(root, rootId, candidates, paths);
    for (const QString &path : gone) {
        batch.missing.append(known.value(path).id);
    }
    if (batch.handled > 0 || !batch.missing.isEmpty()) {
        promise.addResult(std::move(batch));
    }
}

} // namespace

struct ScanService::Running
{
    qint64 folderId = 0;
    int added = 0;
    bool cancelled = false;
    bool reparseAll = false;
    QString root;          // the folder's path that is scanned
    QList<qint64> missing; // files to mark at the end
    QElapsedTimer timer;
};

ScanService::ScanService(Database &database, FolderService &folders, const Clock &clock, Options options,
                         QObject *parent)
    : QObject(parent)
    , m_database(database)
    , m_folders(folders)
    , m_clock(clock)
    , m_options(options)
    , m_watcher(new QFutureWatcher<ScanBatch>(this))
{
    m_options.batchSize = std::clamp(m_options.batchSize, 1, kMaxBatchSize);
    connect(m_watcher, &QFutureWatcherBase::resultsReadyAt, this, &ScanService::onResultsReady);
    connect(m_watcher, &QFutureWatcherBase::finished, this, &ScanService::onWorkerFinished);
    if (m_options.followScanRequests) {
        connect(&m_folders, &FolderService::scanRequested, this, &ScanService::scanFolder);
    }
    connect(&m_folders, &FolderService::statusChanged, this, &ScanService::onFolderStatusChanged);
    connect(&m_folders, &FolderService::foldersChanged, this, &ScanService::onFoldersChanged);
}

ScanService::~ScanService()
{
    m_watcher->disconnect(this);
    QFuture<ScanBatch> future = m_watcher->future();
    future.cancel();
    future.waitForFinished();
}

ScanState ScanService::scanState() const
{
    return m_state;
}

bool ScanService::isIdle() const
{
    return !m_running && m_queue.isEmpty();
}

void ScanService::scanFolder(qint64 folderId)
{
    if (m_queue.contains(folderId)) {
        return; // already waiting: one scan will see every file
    }
    m_queue.append(folderId);
    qCInfo(lcScan) << "folder" << folderId << "queued for scanning";
    if (!m_running) {
        startNext();
    } else {
        ScanState state = m_state;
        state.queued = static_cast<int>(m_queue.size());
        setState(state);
    }
}

void ScanService::rescanAll()
{
    m_folders.refresh();
    for (const FolderInfo &info : m_folders.folders()) {
        if (info.status == FolderStatus::Online) {
            scanFolder(info.id);
        } else {
            qCInfo(lcScan) << "folder" << info.id << "not scanned, it is not online";
        }
    }
}

void ScanService::startNext()
{
    while (!m_running && !m_queue.isEmpty()) {
        const qint64 folderId = m_queue.takeFirst();

        // The state right now, not the last volume change's: the disk may have gone since (T-007 review).
        m_folders.refresh();
        const std::optional<FolderInfo> info = m_folders.folder(folderId);
        if (!info) {
            qCInfo(lcScan) << "folder" << folderId << "not scanned, it is no longer in the library";
            continue;
        }
        if (info->status != FolderStatus::Online) {
            qCInfo(lcScan) << "folder" << folderId << "not scanned, it is not online";
            continue;
        }

        auto rows = MediaFileRepository(m_database, m_clock).listByFolder(folderId);
        if (!rows) {
            qCWarning(lcScan) << "folder" << folderId
                              << "not scanned, reading its files failed:" << logError(rows.error());
            continue;
        }
        QHash<QString, KnownFile> known;
        known.reserve(rows->size());
        for (const MediaFileRecord &row : std::as_const(*rows)) {
            known.insert(row.relPath, KnownFile{.id = row.id,
                                                .sizeBytes = row.sizeBytes,
                                                .mtime = row.mtime,
                                                .present = row.presence == FilePresence::Present,
                                                .manualMatch = row.manualMatch});
        }
        auto record = FolderRepository(m_database, m_clock).find(folderId);
        if (!record || !record->has_value()) {
            qCWarning(lcScan) << "folder" << folderId << "not scanned, reading the folder failed:"
                              << (record ? QStringLiteral("no row") : logError(record.error()));
            continue;
        }
        const bool reparseAll = (*record)->parserVersion < kMediaNameParserVersion;

        m_running = std::make_unique<Running>();
        m_running->folderId = folderId;
        m_running->reparseAll = reparseAll;
        m_running->root = info->absPath;
        m_running->timer.start();
        setState(ScanState{.running = true,
                           .folderId = folderId,
                           .folderName = info->name,
                           .done = 0,
                           .total = 0,
                           .queued = static_cast<int>(m_queue.size())});
        qCInfo(lcScan) << "scanning folder" << folderId << info->absPath << "with" << known.size()
                       << "known files, parser version" << (*record)->parserVersion << "->" << kMediaNameParserVersion;
        m_watcher->setFuture(
            QtConcurrent::run(runScan, info->absPath, std::move(known), m_options.batchSize, reparseAll));
        return;
    }
    if (!m_running) {
        if (m_state.running || m_state.queued != 0) {
            setState(ScanState{});
        }
        emit idle();
    }
}

void ScanService::onResultsReady(int begin, int end)
{
    if (!m_running || m_running->cancelled) {
        return;
    }
    const qint64 folderId = m_running->folderId;
    const std::optional<FolderInfo> info = m_folders.folder(folderId);
    if (!info || info->status != FolderStatus::Online) {
        cancelCurrent("the folder is not online any more");
        return;
    }
    MediaFileRepository files(m_database, m_clock);
    ScanState state = m_state;
    for (int index = begin; index < end; ++index) {
        const ScanBatch batch = m_watcher->resultAt(index);
        if (batch.total >= 0) {
            state.total = batch.total;
            qCDebug(lcScan) << "folder" << folderId << "has" << batch.total << "video files";
            continue;
        }
        if (!batch.files.isEmpty()) {
            if (auto written = files.upsertBatch(folderId, batch.files); !written) {
                qCWarning(lcScan) << "writing scanned files of folder" << folderId
                                  << "failed:" << logError(written.error());
                setState(state);
                cancelCurrent("the database refused the files");
                return;
            }
            m_running->added += batch.newCount;
        }
        state.done += batch.handled;
        m_running->missing += batch.missing;
    }
    setState(state);
}

void ScanService::onWorkerFinished()
{
    if (!m_running) {
        return;
    }
    if (m_running->cancelled || m_watcher->isCanceled()) {
        qCInfo(lcScan) << "scan of folder" << m_running->folderId << "cancelled after" << m_state.done << "/"
                       << m_state.total << "files";
        m_running.reset();
        startNext();
        return;
    }
    finishCurrent();
}

void ScanService::markMissing()
{
    if (m_running->missing.isEmpty()) {
        return;
    }
    const qint64 folderId = m_running->folderId;
    // The state right now: nothing is marked if the disk went meanwhile, whatever the worker saw (US-021, US-033).
    m_folders.refresh();
    const std::optional<FolderInfo> info = m_folders.folder(folderId);
    if (!info || info->status != FolderStatus::Online || info->absPath != m_running->root) {
        qCInfo(lcScan) << "folder" << folderId << "is not online any more, no file is marked missing";
        return;
    }
    if (auto done = MediaFileRepository(m_database, m_clock).setPresence(m_running->missing, FilePresence::Missing);
        !done) {
        qCWarning(lcScan) << "marking missing files of folder" << folderId << "failed:" << logError(done.error());
        return;
    }
    qCInfo(lcScan) << "folder" << folderId << ":" << m_running->missing.size() << "files are gone";
}

void ScanService::finishCurrent()
{
    markMissing();
    const qint64 folderId = m_running->folderId;
    const int added = m_running->added;
    qCInfo(lcScan) << "folder" << folderId << "scanned:" << m_state.total << "video files," << added << "new, in"
                   << m_running->timer.elapsed() << "ms" << (m_running->reparseAll ? "(all files parsed again)" : "");
    m_running.reset();
    if (auto done = FolderRepository(m_database, m_clock).markScanned(folderId, kMediaNameParserVersion); !done) {
        qCWarning(lcScan) << "storing the scan time of folder" << folderId << "failed:" << logError(done.error());
    }
    m_folders.refresh(); // item count and last scan time of the list
    emit scanFinished(folderId, added);
    startNext();
}

void ScanService::cancelCurrent(const char *why)
{
    if (!m_running || m_running->cancelled) {
        return;
    }
    qCInfo(lcScan) << "cancelling the scan of folder" << m_running->folderId << ":" << why;
    m_running->cancelled = true;
    m_watcher->cancel(); // finished() follows once the worker has stopped
}

void ScanService::onFolderStatusChanged(qint64 folderId, FolderStatus status)
{
    if (m_running && m_running->folderId == folderId && status != FolderStatus::Online) {
        cancelCurrent("the folder is not online any more");
    }
    if (m_options.followScanRequests && status == FolderStatus::Online) {
        // Queued: startNext() and rescanAll() refresh the folders themselves and must not be entered again from there.
        QMetaObject::invokeMethod(
            this,
            [this, folderId] {
                const bool scanning = m_running && m_running->folderId == folderId && !m_running->cancelled;
                if (!scanning) {
                    scanFolder(folderId);
                }
            },
            Qt::QueuedConnection);
    }
}

void ScanService::onFoldersChanged()
{
    m_queue.removeIf([this](qint64 id) { return !m_folders.folder(id).has_value(); });
    if (m_state.queued != static_cast<int>(m_queue.size())) {
        ScanState state = m_state;
        state.queued = static_cast<int>(m_queue.size());
        setState(state);
    }
    if (m_running && !m_folders.folder(m_running->folderId)) {
        cancelCurrent("the folder was removed");
    }
}

void ScanService::setState(const ScanState &state)
{
    if (state != m_state) {
        m_state = state;
        emit scanStateChanged();
    }
}
