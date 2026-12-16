// SPDX-License-Identifier: GPL-3.0-or-later
#include "HomeViewModel.h"

#include "library/FolderService.h"
#include "library/MatchService.h"
#include "library/WatchStateService.h"
#include "ui/LibraryPresentation.h"
#include "ui/PlayRequest.h"
#include "ui/Router.h"
#include "ui/UiLog.h"

#include <QDir>

using namespace Qt::StringLiterals;

HomeViewModel::HomeViewModel(Database &database, FolderService &folders, ScanService &scans, MatchService &matches,
                             WatchStateService &watchState, Router &router, const QString &imagesDir, Options options,
                             QObject *parent)
    : QObject(parent)
    , m_folders(folders)
    , m_scans(scans)
    , m_watchState(watchState)
    , m_router(router)
    , m_options(options)
    , m_queries(database)
    , m_banners(new BannerModel(folders, this))
    , m_continue(new ContinueShelfModel(imagesDir, this))
    , m_recent(new RecentShelfModel(imagesDir, this))
{
    m_refreshTimer.setSingleShot(true);
    m_refreshTimer.setInterval(qMax(0, m_options.refreshDelayMs));
    connect(&m_refreshTimer, &QTimer::timeout, this, &HomeViewModel::refresh);
    connect(&folders, &FolderService::foldersChanged, this, &HomeViewModel::scheduleRefresh);
    connect(&scans, &ScanService::scanStateChanged, this, &HomeViewModel::onScanStateChanged);
    connect(&matches, &MatchService::matchStateChanged, this, &HomeViewModel::scheduleRefresh);
    connect(&matches, &MatchService::runFinished, this, &HomeViewModel::scheduleRefresh);
    connect(&matches, &MatchService::metadataRefreshed, this, &HomeViewModel::scheduleRefresh);
    connect(&matches, &MatchService::manualMatchApplied, this, &HomeViewModel::scheduleRefresh);
    refresh();
    m_wasScanning = scanning();
}

HomeViewModel::~HomeViewModel() = default;

QString HomeViewModel::mode() const
{
    if (m_preparing) {
        return u"preparing"_s;
    }
    return m_itemCount > 0 ? u"home"_s : u"setup"_s;
}

bool HomeViewModel::scanning() const
{
    const ScanState state = m_scans.scanState();
    return state.running || state.queued > 0;
}

ScanState HomeViewModel::scanState() const
{
    return m_scans.scanState();
}

void HomeViewModel::scheduleRefresh()
{
    m_refreshTimer.start();
}

void HomeViewModel::onScanStateChanged()
{
    const QString oldMode = mode();
    const bool now = scanning();
    if (now && !m_wasScanning) {
        // A scan starts: the setup screen turns into the progress card only for an empty library. Pending changes
        // (a folder just removed) are applied first, so the item count is current.
        if (m_refreshTimer.isActive()) {
            refresh();
        }
        m_preparing = m_itemCount == 0;
    } else if (!now) {
        // A scan ends: its last batch may still wait on the refresh timer. Apply it while "preparing" still holds,
        // so the mode goes straight to "home" (no flash of the setup screen, no lost shelf focus).
        if (m_wasScanning) {
            refresh();
        }
        m_preparing = false;
    }
    m_wasScanning = now;
    emit scanStateChanged();
    if (mode() != oldMode) {
        emit modeChanged();
    }
    scheduleRefresh(); // a batch was written
}

void HomeViewModel::refresh()
{
    m_refreshTimer.stop();
    const QString oldMode = mode();
    auto items = m_queries.recentlyAdded(m_options.recentLimit);
    auto count = m_queries.shelfItemCount();
    auto watching = m_queries.continueWatching(m_options.continueLimit, LibraryPresentation::onlineFolders(m_folders));
    auto unmatched = m_queries.unmatchedCount();
    if (!items || !count || !watching || !unmatched) {
        const Error &error = !items      ? items.error()
                             : !count    ? count.error()
                             : !watching ? watching.error()
                                         : unmatched.error();
        qCWarning(lcUi) << "home: cannot read the library:" << error.detail;
        return;
    }
    for (ShelfItem &item : *items) {
        item.available = LibraryPresentation::anyOnline(m_folders, item.folderIds);
    }
    m_recent->setItems(*items);

    QList<ContinueShelfModel::Row> cards;
    for (const ContinueItem &item : std::as_const(*watching)) {
        cards.append({.item = item, .available = LibraryPresentation::anyOnline(m_folders, {item.file.folderId})});
    }
    m_continue->setRows(cards);

    HomeHero hero;
    if (!cards.isEmpty()) {
        hero = continueHero(cards.constFirst());
    } else if (!items->isEmpty()) {
        hero = recentHero(items->constFirst());
    }
    if (hero != m_hero) {
        m_hero = hero;
        emit homeHeroChanged();
    }
    if (*count != m_itemCount) {
        m_itemCount = *count;
        emit itemCountChanged();
    }
    if (*unmatched != m_unmatchedCount) {
        m_unmatchedCount = *unmatched;
        emit unmatchedCountChanged();
    }
    if (const bool hasFolders = !m_folders.folders().isEmpty(); hasFolders != m_hasFolders) {
        m_hasFolders = hasFolders;
        emit hasFoldersChanged();
    }
    if (mode() != oldMode) {
        emit modeChanged();
    }
}

HomeHero HomeViewModel::continueHero(const ContinueShelfModel::Row &row) const
{
    const ContinueItem &item = row.item;
    HomeHero hero;
    hero.valid = true;
    hero.kind = LibraryPresentation::kindName(item.kind);
    hero.itemId = item.itemId;
    hero.title = item.title;
    hero.year = item.year.value_or(0);
    hero.overview = item.overview;
    hero.backdropUrl = m_recent->imageUrl(item.backdropFile);
    hero.continuing = true;
    hero.available = row.available;
    hero.season = item.season;
    hero.episode = item.episode;
    hero.position = item.positionS;
    hero.duration = item.durationS;
    return hero;
}

HomeHero HomeViewModel::recentHero(const ShelfItem &item) const
{
    HomeHero hero;
    hero.valid = true;
    hero.kind = LibraryPresentation::kindName(item.kind);
    hero.itemId = item.itemId;
    hero.pending = item.pending;
    hero.title = item.title;
    hero.year = item.year.value_or(0);
    hero.overview = item.overview;
    hero.backdropUrl = m_recent->imageUrl(item.backdropFile);
    hero.available = item.available;
    if (item.kind == ShelfItem::Kind::Series && !item.pending) {
        // Removed from "Continue watching", but "Play" still knows where it was left.
        const auto next = m_queries.nextEpisode(item.itemId, LibraryPresentation::onlineFolders(m_folders));
        if (next && *next && (*next)->resumePosition() > 0.0) {
            hero.season = (*next)->season;
            hero.episode = (*next)->episode;
            hero.position = (*next)->resumePosition();
            hero.duration = (*next)->durationS.value_or(0.0);
        }
    }
    return hero;
}

bool HomeViewModel::openDetails(ShelfItem::Kind kind, qint64 itemId)
{
    if (itemId <= 0) {
        return false; // pending: no detail page yet
    }
    if (kind == ShelfItem::Kind::Series) {
        m_router.openSeries(itemId);
    } else {
        m_router.openMovie(itemId);
    }
    return true;
}

bool HomeViewModel::openRecent(int row)
{
    const QList<ShelfItem> &items = m_recent->items();
    return row >= 0 && row < items.size() && openDetails(items.at(row).kind, items.at(row).itemId);
}

bool HomeViewModel::openContinueDetails(const QString &key)
{
    const ContinueItem *item = m_continue->find(key);
    return item && openDetails(item->kind, item->itemId);
}

bool HomeViewModel::markContinueWatched(const QString &key)
{
    const ContinueItem *item = m_continue->find(key);
    if (!item) {
        return false;
    }
    return item->kind == ShelfItem::Kind::Series ? m_watchState.markFile(item->file.fileId, true)
                                                 : m_watchState.markMovie(item->itemId, true);
}

bool HomeViewModel::removeFromContinue(const QString &key)
{
    const ContinueItem *item = m_continue->find(key);
    if (!item) {
        return false;
    }
    return item->kind == ShelfItem::Kind::Series ? m_watchState.removeSeriesFromContinue(item->itemId)
                                                 : m_watchState.removeMovieFromContinue(item->itemId);
}

bool HomeViewModel::openHeroDetails()
{
    return m_hero.continuing ? openContinueDetails(ContinueShelfModel::keyOf(m_continue->rows().constFirst().item))
                             : openRecent(0);
}

bool HomeViewModel::playContinue(int row)
{
    const QList<ContinueShelfModel::Row> &rows = m_continue->rows();
    return row >= 0 && row < rows.size() && play(rows.at(row).item.file, rows.at(row).item.positionS);
}

bool HomeViewModel::playHero()
{
    if (m_hero.continuing) {
        return playContinue(0);
    }
    const QList<ShelfItem> &items = m_recent->items();
    if (items.isEmpty()) {
        return false;
    }
    const ShelfItem &item = items.constFirst();
    const QList<qint64> online = LibraryPresentation::onlineFolders(m_folders);
    if (item.kind == ShelfItem::Kind::Series && !item.pending) {
        const auto next = m_queries.nextEpisode(item.itemId, online);
        if (next && *next && (*next)->resumePosition() > 0.0) {
            const EpisodeRow &row = **next;
            return play({.fileId = row.fileId, .folderId = row.folderId, .relPath = row.relPath}, row.resumePosition());
        }
    }
    const auto file = m_queries.firstPlayable(item, online);
    if (!file) {
        qCWarning(lcUi) << "home: cannot find a file to play:" << file.error().detail;
        return false;
    }
    return *file && play(**file, 0.0);
}

bool HomeViewModel::play(const PlayableFile &file, double position)
{
    const std::optional<FolderInfo> folder = m_folders.folder(file.folderId);
    if (!folder) {
        return false;
    }
    // An offline folder's file fails in the player for now; T-033 asks for the disk first.
    m_router.play({.fileId = file.fileId,
                   .mode = position > 0.0 ? PlayRequest::Mode::Resume : PlayRequest::Mode::Start,
                   .filePath = QDir(folder->absPath).filePath(file.relPath),
                   .startSeconds = position,
                   .title = m_queries.playTitle(file.fileId).value_or(QString())});
    return true;
}
