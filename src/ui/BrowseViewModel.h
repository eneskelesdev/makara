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
// and focus are kept, GridModel::reload). Genre (T-040) and search (T-041) grids are not here yet. Main thread only.
class BrowseViewModel : public QObject
{
    Q_OBJECT

    Q_PROPERTY(GridModel *movies READ movies NOTIFY modelsChanged FINAL)
    Q_PROPERTY(GridModel *series READ series NOTIFY modelsChanged FINAL)

public:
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

    // The grid of a page mode: "movies" | "series" (nullptr until filled); nullptr for any other mode ("genre",
    // "search": later tasks).
    Q_INVOKABLE [[nodiscard]] GridModel *model(const QString &mode) const;
    // Fills the mode's grid (queued) unless it is filled already or a fill is pending. false for an unknown mode.
    Q_INVOKABLE bool load(const QString &mode);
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

private:
    void fill(const QString &mode);

    Database &m_database;
    FolderService &m_folders;
    Router &m_router;
    QString m_imagesDir;
    Options m_options;
    GridModel *m_movies = nullptr;
    GridModel *m_series = nullptr;
    QTimer m_refreshTimer;
    QStringList m_pendingFills;
};
