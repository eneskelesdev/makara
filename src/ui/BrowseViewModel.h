// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "ui/GridModel.h" // complete type for the model properties

#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>

class Database;
class FolderService;
class MatchService;
class Router;
class ScanService;

// View-model of the browsing grids (S-03, US-006; T-019 BrowsePage). QML singleton `Browse`
// (qml/registration/UiRegistration.h).
//
//   movies / series: one GridModel per page, alive for the rest of the session once filled, so a page's sort choice
//                    is remembered while the application runs (the page itself is created anew on every tab change
//                    and starts at the top; detail -> Back returns to the same page instance with its scroll
//                    position). nullptr until the first fill.
//   load(mode):      the page asks for its rows. The first fill is queued (Options::loadDelayMs): the page shows its
//                    skeleton grid and its push transition first, then the model appears (modelsChanged). A model
//                    that was filled once stays and follows the library.
//   open(mode, row): the detail page of a poster (Router.openMovie / openSeries); false for a pending item.
//
// Follows the library like Home: folders added / removed / changed, scan batches written, files matched. Several
// changes in one event loop turn cause one in-place reload of every filled model (Options::refreshDelayMs; positions
// and focus are kept, GridModel::reload). Main thread only.
class BrowseViewModel : public QObject
{
    Q_OBJECT

    Q_PROPERTY(GridModel *movies READ movies NOTIFY modelsChanged FINAL)
    Q_PROPERTY(GridModel *series READ series NOTIFY modelsChanged FINAL)
    Q_PROPERTY(GridModel *genre READ genre NOTIFY modelsChanged FINAL)
    Q_PROPERTY(QString genreName READ genreName NOTIFY genreNameChanged FINAL)
    Q_PROPERTY(GridModel *results READ results NOTIFY modelsChanged FINAL)
    Q_PROPERTY(QString searchText READ searchText NOTIFY searchTextChanged FINAL)
    Q_PROPERTY(QString searchQuery READ searchQuery NOTIFY searchQueryChanged FINAL)

public:
    static constexpr int kMinSearchLength = 2;

    struct Options
    {
        int refreshDelayMs = 0; // coalescing delay of reloads after library changes
        int loadDelayMs = 0;    // delay of a grid's first fill after load()
    };

    BrowseViewModel(Database &database, FolderService &folders, ScanService &scans, MatchService &matches,
                    Router &router, const QString &imagesDir, Options options, QObject *parent = nullptr);
    ~BrowseViewModel() override;

    BrowseViewModel(const BrowseViewModel &) = delete;
    BrowseViewModel &operator=(const BrowseViewModel &) = delete;
    BrowseViewModel(BrowseViewModel &&) = delete;
    BrowseViewModel &operator=(BrowseViewModel &&) = delete;

    [[nodiscard]] GridModel *movies() const { return m_movies; }
    [[nodiscard]] GridModel *series() const { return m_series; }
    [[nodiscard]] GridModel *genre() const { return m_genre; }
    // Name of the genre loaded last, in the interface language.
    [[nodiscard]] QString genreName() const { return m_genreName; }

    [[nodiscard]] GridModel *results() const { return m_results; }
    // What the search field of the top bar shows; empty once the results are left.
    [[nodiscard]] QString searchText() const { return m_searchText; }
    // What the results are for: the last searchText with at least kMinSearchLength characters, trimmed.
    [[nodiscard]] QString searchQuery() const { return m_results ? m_results->searchText() : QString(); }

    // The search field was edited (US-029): from kMinSearchLength characters on the results are filled at once and
    // shown (Router::openSearch); an empty text closes them; a text in between leaves the page as it is.
    Q_INVOKABLE void search(const QString &text);
    // Empties the field and returns to the page before the results.
    Q_INVOKABLE void closeSearch();

    // The grid of a page mode: "movies" | "series" | "genre" | "search" (nullptr until filled); nullptr for any other
    // mode.
    Q_INVOKABLE [[nodiscard]] GridModel *model(const QString &mode) const;
    // Fills the mode's grid (queued) unless it is filled already or a fill is pending. `argument`: the genre's TMDB id
    // for "genre"; that grid is shared by all genres and changes to it at once when it is filled. For "search" the text
    // to look for (empty: keep the current one), filled at once. false for an unknown mode or genre argument.
    Q_INVOKABLE bool load(const QString &mode, const QString &argument = {});
    // Opens the detail page of the poster at `row` of the mode's grid. false for a pending item (no detail page yet),
    // a row out of range or an unknown mode.
    Q_INVOKABLE bool open(const QString &mode, int row);

    // Reloads every filled grid now (a scheduled reload is dropped).
    void refresh();
    // Reloads on the next event loop turn (or after Options::refreshDelayMs), once for several calls.
    void scheduleRefresh();
    [[nodiscard]] bool refreshPending() const { return m_refreshTimer.isActive(); }

signals:
    void modelsChanged();
    void genreNameChanged();
    void searchTextChanged();
    void searchQueryChanged();

private:
    void fill(const QString &mode);
    void readGenreName();
    void setSearchText(const QString &text);
    void setSearchQuery(const QString &query);
    void onRouterChanged();

    Database &m_database;
    FolderService &m_folders;
    Router &m_router;
    QString m_imagesDir;
    Options m_options;
    GridModel *m_movies = nullptr;
    GridModel *m_series = nullptr;
    GridModel *m_genre = nullptr;
    int m_genreId = 0;
    QString m_genreName;
    GridModel *m_results = nullptr;
    QString m_searchText;
    QTimer m_refreshTimer;
    QStringList m_pendingFills;
};
