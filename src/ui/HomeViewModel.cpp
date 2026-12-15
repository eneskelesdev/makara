// SPDX-License-Identifier: GPL-3.0-or-later
#include "HomeViewModel.h"

#include "library/FolderService.h"
#include "library/MatchService.h"
#include "ui/LibraryPresentation.h"
#include "ui/PlayRequest.h"
#include "ui/Router.h"
#include "ui/UiLog.h"

#include <QDir>

using namespace Qt::StringLiterals;

HomeViewModel::HomeViewModel(Database &database, FolderService &folders, ScanService &scans, MatchService &matches,
                             Router &router, const QString &imagesDir, Options options, QObject *parent)
    : QObject(parent)
    , m_folders(folders)
    , m_scans(scans)
    , m_router(router)
    , m_options(options)
    , m_queries(database)
    , m_recent(new RecentShelfModel(imagesDir, this))
{
    m_refreshTimer.setSingleShot(true);
    m_refreshTimer.setInterval(qMax(0, m_options.refreshDelayMs));
    connect(&m_refreshTimer, &QTimer::timeout, this, &HomeViewModel::refresh);
    connect(&folders, &FolderService::foldersChanged, this, &HomeViewModel::scheduleRefresh);
    connect(&scans, &ScanService::scanStateChanged, this, &HomeViewModel::onScanStateChanged);
    connect(&matches, &MatchService::matchStateChanged, this, &HomeViewModel::scheduleRefresh);
    connect(&matches, &MatchService::runFinished, this, &HomeViewModel::scheduleRefresh);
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
    if (!items || !count) {
        qCWarning(lcUi) << "home: cannot read the library:" << (!items ? items.error() : count.error()).detail;
        return;
    }
    m_recent->setItems(*items);

    HomeHero hero;
    if (!items->isEmpty()) {
        const ShelfItem &first = items->constFirst();
        hero.valid = true;
        hero.kind = LibraryPresentation::kindName(first.kind);
        hero.itemId = first.itemId;
        hero.pending = first.pending;
        hero.title = first.title;
        hero.year = first.year.value_or(0);
        hero.overview = first.overview;
        hero.backdropUrl = m_recent->imageUrl(first.backdropFile);
    }
    if (hero != m_hero) {
        m_hero = hero;
        emit homeHeroChanged();
    }
    if (*count != m_itemCount) {
        m_itemCount = *count;
        emit itemCountChanged();
    }
    if (mode() != oldMode) {
        emit modeChanged();
    }
}

bool HomeViewModel::openRecent(int row)
{
    const QList<ShelfItem> &items = m_recent->items();
    if (row < 0 || row >= items.size()) {
        return false;
    }
    const ShelfItem &item = items.at(row);
    if (item.pending || item.itemId <= 0) {
        return false;
    }
    if (item.kind == ShelfItem::Kind::Series) {
        m_router.openSeries(item.itemId);
    } else {
        m_router.openMovie(item.itemId);
    }
    return true;
}

bool HomeViewModel::openHeroDetails()
{
    return openRecent(0);
}

bool HomeViewModel::playHero()
{
    const QList<ShelfItem> &items = m_recent->items();
    if (items.isEmpty()) {
        return false;
    }
    auto file = m_queries.firstPlayable(items.constFirst(), LibraryPresentation::onlineFolders(m_folders));
    if (!file) {
        qCWarning(lcUi) << "home: cannot find a file to play:" << file.error().detail;
        return false;
    }
    if (!*file) {
        return false;
    }
    const std::optional<FolderInfo> folder = m_folders.folder((*file)->folderId);
    if (!folder) {
        return false;
    }
    // An offline folder's file fails in the player for now; T-033 asks for the disk first.
    m_router.play({.fileId = (*file)->fileId,
                   .filePath = QDir(folder->absPath).filePath((*file)->relPath),
                   .title = m_queries.playTitle((*file)->fileId).value_or(QString())});
    return true;
}
