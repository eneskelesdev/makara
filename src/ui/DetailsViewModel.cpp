// SPDX-License-Identifier: GPL-3.0-or-later
#include "DetailsViewModel.h"

#include "library/FolderService.h"
#include "library/MatchService.h"
#include "library/ScanService.h"
#include "library/WatchStateService.h"
#include "ui/PlayRequest.h"
#include "ui/Router.h"

#include <QDir>

#include <algorithm>

DetailsViewModel::DetailsViewModel(Database &database, FolderService &folders, ScanService &scans,
                                   MatchService &matches, WatchStateService &watchState, Router &router,
                                   const QString &imagesDir, QObject *parent)
    : QObject(parent)
    , m_folders(folders)
    , m_watchState(watchState)
    , m_router(router)
    , m_queries(database)
    , m_movie(new MovieDetailModel(database, folders, imagesDir, this))
    , m_series(new SeriesDetailModel(database, folders, imagesDir, this))
{
    m_refreshTimer.setSingleShot(true);
    m_refreshTimer.setInterval(0);
    connect(&m_refreshTimer, &QTimer::timeout, this, &DetailsViewModel::refresh);
    const auto schedule = [this] { m_refreshTimer.start(); };
    connect(&folders, &FolderService::foldersChanged, this, schedule);
    connect(&scans, &ScanService::scanStateChanged, this, schedule);
    connect(&matches, &MatchService::matchStateChanged, this, schedule);
    connect(&matches, &MatchService::runFinished, this, schedule);
    connect(&matches, &MatchService::metadataRefreshed, this, schedule);
    connect(&matches, &MatchService::manualMatchApplied, this, schedule);
    // At once: the page answers the menu that was just used.
    connect(&watchState, &WatchStateService::changed, this, &DetailsViewModel::refresh);
}

DetailsViewModel::~DetailsViewModel() = default;

bool DetailsViewModel::playMovie(bool resume)
{
    const std::optional<MovieDetail> &detail = m_movie->detail();
    return detail && detail->file && play(*detail->file, detail->positionS.value_or(0.0), resume);
}

bool DetailsViewModel::playNextEpisode()
{
    const std::optional<EpisodeRow> &next = m_series->next();
    return next && play({.fileId = next->fileId, .folderId = next->folderId, .relPath = next->relPath},
                        next->resumePosition(), true);
}

bool DetailsViewModel::playEpisode(qint64 fileId, bool resume)
{
    const QList<EpisodeRow> &rows = m_series->episodes()->rows();
    const auto row = std::ranges::find(rows, fileId, &EpisodeRow::fileId);
    return row != rows.cend() && play({.fileId = row->fileId, .folderId = row->folderId, .relPath = row->relPath},
                                      row->resumePosition(), resume);
}

bool DetailsViewModel::markMovieWatched(bool watched)
{
    const std::optional<MovieDetail> &detail = m_movie->detail();
    return detail && m_watchState.markMovie(detail->movieId, watched);
}

bool DetailsViewModel::markEpisodeWatched(qint64 fileId, bool watched)
{
    return m_watchState.markFile(fileId, watched);
}

bool DetailsViewModel::markSeasonWatched(int season)
{
    const std::optional<SeriesDetail> &detail = m_series->detail();
    return detail && m_watchState.markSeason(detail->seriesId, season);
}

void DetailsViewModel::refresh()
{
    m_refreshTimer.stop();
    m_movie->reload();
    m_series->reload();
}

bool DetailsViewModel::play(const PlayableFile &file, double savedPosition, bool resume)
{
    const std::optional<FolderInfo> folder = m_folders.folder(file.folderId);
    if (!folder) {
        return false;
    }
    const bool fromSaved = resume && savedPosition > 0.0;
    // An offline folder's file fails in the player for now; T-033 asks for the disk first.
    m_router.play({.fileId = file.fileId,
                   .mode = fromSaved ? PlayRequest::Mode::Resume : PlayRequest::Mode::Start,
                   .filePath = QDir(folder->absPath).filePath(file.relPath),
                   .startSeconds = fromSaved ? savedPosition : 0.0,
                   .title = m_queries.playTitle(file.fileId).value_or(QString())});
    return true;
}
