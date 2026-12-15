// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "library/LibraryQueries.h"
#include "library/ScanService.h" // ScanState (property type)
#include "ui/RecentShelfModel.h" // complete type for the `recentModel` property

#include <QObject>
#include <QString>
#include <QTimer>

class Database;
class FolderService;
class MatchService;
class Router;

// The featured item at the top of Home (S-02 "öne çıkan alan"). QML value type `homeHero`; read-only in practice.
struct HomeHero
{
    Q_GADGET
    Q_PROPERTY(bool valid MEMBER valid FINAL)
    Q_PROPERTY(QString kind MEMBER kind FINAL)
    Q_PROPERTY(qint64 itemId MEMBER itemId FINAL)
    Q_PROPERTY(bool pending MEMBER pending FINAL)
    Q_PROPERTY(QString title MEMBER title FINAL)
    Q_PROPERTY(int year MEMBER year FINAL)
    Q_PROPERTY(QString overview MEMBER overview FINAL)
    Q_PROPERTY(QString backdropUrl MEMBER backdropUrl FINAL)

public:
    bool valid = false;   // there is an item to feature
    QString kind;         // "movie" | "series"
    qint64 itemId = 0;    // 0 while pending (no detail page)
    bool pending = false; // not matched yet: parsed title, no images
    QString title;        //
    int year = 0;         // 0 = unknown
    QString overview;     //
    QString backdropUrl;  // file:// URL; empty = gradient instead (docs/03-design.md rule 8)

    friend bool operator==(const HomeHero &, const HomeHero &) = default;
};

// View-model of Home (S-01 setup / S-02; US-002, US-003, US-004, US-005). QML singleton `Library`
// (qml/registration/UiRegistration.h); T-017 adds the other shelves and grids.
//
//   mode: "setup"     no shelf item and no first scan running: the setup screen (TMDB step, "Add library folder")
//         "preparing" the first scan of an empty library is running: progress card + the shelf filling up
//         "home"      featured item + shelves (a later scan only shows the top bar's status pill)
//   homeHero: the first "Recently added" item (T-028 puts "Continue watching" first)
//   recentModel: "Recently added", 20 items (LibraryQueries::recentlyAdded)
//   scanState / scanning: the library scan (ScanService), for the progress card and the top bar's pill
//   itemCount: shelf items in the library ("N items added so far")
//
// Follows the library: folders added / removed / changed, scan batches written, files matched. Several changes in one
// event loop turn cause one reload (Options::refreshDelayMs). Main thread only (Database).
class HomeViewModel : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QString mode READ mode NOTIFY modeChanged FINAL)
    Q_PROPERTY(int itemCount READ itemCount NOTIFY itemCountChanged FINAL)
    Q_PROPERTY(bool scanning READ scanning NOTIFY scanStateChanged FINAL)
    Q_PROPERTY(ScanState scanState READ scanState NOTIFY scanStateChanged FINAL)
    Q_PROPERTY(HomeHero homeHero READ homeHero NOTIFY homeHeroChanged FINAL)
    Q_PROPERTY(RecentShelfModel *recentModel READ recentModel CONSTANT FINAL)

public:
    struct Options
    {
        int recentLimit = 20;
        int refreshDelayMs = 0; // coalescing delay of reloads after library changes
    };

    HomeViewModel(Database &database, FolderService &folders, ScanService &scans, MatchService &matches, Router &router,
                  const QString &imagesDir, Options options, QObject *parent = nullptr);
    ~HomeViewModel() override;

    HomeViewModel(const HomeViewModel &) = delete;
    HomeViewModel &operator=(const HomeViewModel &) = delete;
    HomeViewModel(HomeViewModel &&) = delete;
    HomeViewModel &operator=(HomeViewModel &&) = delete;

    [[nodiscard]] QString mode() const;
    [[nodiscard]] int itemCount() const { return m_itemCount; }
    [[nodiscard]] bool scanning() const;
    [[nodiscard]] ScanState scanState() const;
    [[nodiscard]] HomeHero homeHero() const { return m_hero; }
    [[nodiscard]] RecentShelfModel *recentModel() const { return m_recent; }

    // Reloads the shelf, hero and item count now (a scheduled reload is dropped).
    void refresh();
    // Reloads on the next event loop turn (or after Options::refreshDelayMs), once for several calls.
    void scheduleRefresh();
    [[nodiscard]] bool refreshPending() const { return m_refreshTimer.isActive(); }

    // Opens the detail page of a "Recently added" poster (Router.openMovie / openSeries). false for a pending item
    // (no detail page yet) or a row out of range.
    Q_INVOKABLE bool openRecent(int row);
    // The featured item's "Details" (same as openRecent(0)).
    Q_INVOKABLE bool openHeroDetails();
    // The featured item's "Play": a movie's file, a series' first episode (LibraryQueries::firstPlayable) in the
    // player (Router.play). false if there is nothing to play.
    Q_INVOKABLE bool playHero();

signals:
    void modeChanged();
    void itemCountChanged();
    void scanStateChanged();
    void homeHeroChanged();

private:
    void onScanStateChanged();

    FolderService &m_folders;
    ScanService &m_scans;
    Router &m_router;
    Options m_options;
    LibraryQueries m_queries;
    RecentShelfModel *m_recent;
    QTimer m_refreshTimer;
    HomeHero m_hero;
    int m_itemCount = 0;
    bool m_wasScanning = false;
    bool m_preparing = false;
};
