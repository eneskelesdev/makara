// SPDX-License-Identifier: GPL-3.0-or-later
#include "BrowseViewModel.h"

#include "library/FolderService.h"
#include "library/MatchService.h"
#include "library/ScanService.h"
#include "ui/Router.h"
#include "ui/UiLog.h"

using namespace Qt::StringLiterals;

namespace {

bool isGridMode(const QString &mode)
{
    return mode == "movies"_L1 || mode == "series"_L1 || mode == "genre"_L1;
}

} // namespace

BrowseViewModel::BrowseViewModel(Database &database, FolderService &folders, ScanService &scans, MatchService &matches,
                                 Router &router, const QString &imagesDir, Options options, QObject *parent)
    : QObject(parent)
    , m_database(database)
    , m_folders(folders)
    , m_router(router)
    , m_imagesDir(imagesDir)
    , m_options(options)
{
    m_refreshTimer.setSingleShot(true);
    m_refreshTimer.setInterval(qMax(0, m_options.refreshDelayMs));
    connect(&m_refreshTimer, &QTimer::timeout, this, &BrowseViewModel::refresh);
    connect(&folders, &FolderService::foldersChanged, this, &BrowseViewModel::scheduleRefresh);
    connect(&scans, &ScanService::scanStateChanged, this, &BrowseViewModel::scheduleRefresh);
    connect(&matches, &MatchService::matchStateChanged, this, &BrowseViewModel::scheduleRefresh);
    connect(&matches, &MatchService::runFinished, this, &BrowseViewModel::scheduleRefresh);
    connect(&matches, &MatchService::metadataRefreshed, this, &BrowseViewModel::scheduleRefresh);
    connect(&matches, &MatchService::manualMatchApplied, this, &BrowseViewModel::scheduleRefresh);
    connect(&router, &Router::currentChanged, this, &BrowseViewModel::onRouterChanged);
}

BrowseViewModel::~BrowseViewModel() = default;

GridModel *BrowseViewModel::model(const QString &mode) const
{
    if (mode == "movies"_L1) {
        return m_movies;
    }
    if (mode == "series"_L1) {
        return m_series;
    }
    if (mode == "genre"_L1) {
        return m_genre;
    }
    if (mode == "search"_L1) {
        return m_results;
    }
    return nullptr;
}

bool BrowseViewModel::load(const QString &mode, const QString &argument)
{
    if (mode == "search"_L1) {
        if (!argument.isEmpty()) {
            setSearchText(argument);
            setSearchQuery(argument.trimmed());
        } else if (!m_results) {
            setSearchQuery({});
        }
        return true;
    }
    if (!isGridMode(mode)) {
        return false;
    }
    if (mode == "genre"_L1) {
        const int genreId = argument.toInt();
        if (genreId <= 0) {
            qCWarning(lcUi) << "browse: not a genre id:" << argument;
            return false;
        }
        m_genreId = genreId;
        readGenreName();
        if (m_genre) {
            m_genre->setGenreId(genreId);
        }
    }
    if (model(mode) || m_pendingFills.contains(mode)) {
        return true;
    }
    m_pendingFills.append(mode);
    QTimer::singleShot(qMax(0, m_options.loadDelayMs), this, [this, mode] { fill(mode); });
    return true;
}

void BrowseViewModel::fill(const QString &mode)
{
    if (!m_pendingFills.removeOne(mode) || model(mode)) {
        return;
    }
    auto *grid = new GridModel(m_database, m_folders, m_imagesDir, this);
    if (mode == "series"_L1) {
        grid->setMode(GridModel::Mode::Series); // fills the rows
        m_series = grid;
    } else if (mode == "genre"_L1) {
        grid->setGenreId(m_genreId);
        grid->setMode(GridModel::Mode::Genre);
        m_genre = grid;
    } else {
        if (!grid->reload()) {
            qCWarning(lcUi) << "browse: the movie grid stays empty";
        }
        m_movies = grid;
    }
    emit modelsChanged();
}

bool BrowseViewModel::open(const QString &mode, int row)
{
    const GridModel *grid = model(mode);
    if (!grid || row < 0 || row >= grid->items().size()) {
        return false;
    }
    const ShelfItem &item = grid->items().at(row).item;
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

void BrowseViewModel::refresh()
{
    m_refreshTimer.stop();
    // A grid that was never shown is filled when its page asks (load()).
    for (GridModel *grid : {m_movies, m_series, m_genre, m_results}) {
        if (grid) {
            grid->reload();
        }
    }
    readGenreName(); // in another language after a metadata refresh
}

void BrowseViewModel::search(const QString &text)
{
    setSearchText(text);
    const QString query = text.trimmed();
    if (query.size() >= kMinSearchLength) {
        setSearchQuery(query);
        m_router.openSearch();
    } else if (text.isEmpty()) {
        closeSearch();
    }
}

void BrowseViewModel::closeSearch()
{
    if (!m_router.closeSearch()) {
        setSearchText({}); // nothing was open
    }
}

void BrowseViewModel::onRouterChanged()
{
    if (!m_router.searchOpen() && m_results && !m_results->searchText().isEmpty()) {
        setSearchText({});
        setSearchQuery({});
    }
}

void BrowseViewModel::setSearchText(const QString &text)
{
    if (text != m_searchText) {
        m_searchText = text;
        emit searchTextChanged();
    }
}

void BrowseViewModel::setSearchQuery(const QString &query)
{
    if (!m_results) {
        auto *grid = new GridModel(m_database, m_folders, m_imagesDir, this);
        grid->setSearchText(query);
        grid->setMode(GridModel::Mode::Search); // fills the rows
        m_results = grid;
        emit modelsChanged();
        emit searchQueryChanged();
    } else if (query != m_results->searchText()) {
        m_results->setSearchText(query);
        emit searchQueryChanged();
    }
}

void BrowseViewModel::readGenreName()
{
    if (m_genreId == 0) {
        return;
    }
    const auto name = LibraryQueries(m_database).genreName(m_genreId);
    if (!name) {
        qCWarning(lcUi) << "browse: cannot read the genre:" << name.error().detail;
    } else if (*name != m_genreName) {
        m_genreName = *name;
        emit genreNameChanged();
    }
}

void BrowseViewModel::scheduleRefresh()
{
    m_refreshTimer.start();
}
