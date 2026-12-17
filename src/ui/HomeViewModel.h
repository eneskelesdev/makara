// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "library/LibraryQueries.h"
#include "library/ScanService.h" // ScanState (property type)
#include "ui/BannerModel.h"      // complete types for the model properties
#include "ui/ContinueShelfModel.h"
#include "ui/GenreShelvesModel.h"
#include "ui/RecentShelfModel.h"

#include <QObject>
#include <QString>
#include <QTimer>

class Database;
class FolderService;
class MatchService;
class PlayGate;
class Router;
class WatchStateService;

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
    Q_PROPERTY(bool continuing MEMBER continuing FINAL)
    Q_PROPERTY(bool available MEMBER available FINAL)
    Q_PROPERTY(int season MEMBER season FINAL)
    Q_PROPERTY(int episode MEMBER episode FINAL)
    Q_PROPERTY(double position MEMBER position FINAL)
    Q_PROPERTY(double duration MEMBER duration FINAL)

public:
    bool valid = false;   // there is an item to feature
    QString kind;         // "movie" | "series"
    qint64 itemId = 0;    // 0 while pending (no detail page)
    bool pending = false; // not matched yet: parsed title, no images
    QString title;        //
    int year = 0;         // 0 = unknown
    QString overview;     //
    QString backdropUrl;  // file:// URL; empty = gradient instead (docs/03-design.md rule 8)
    // What "Play" does: `position` > 0 = "Resume" from there; `season` / `episode` name a series' episode (0 / 0: not
    // named).
    bool continuing = false; // the first "Continue watching" card, otherwise the newest item
    bool available = true;   // false: that file's disk is not connected
    int season = 0;
    int episode = 0;
    double position = 0.0; // seconds
    double duration = 0.0;

    friend bool operator==(const HomeHero &, const HomeHero &) = default;
};

// View-model of Home (S-01 setup / S-02; US-002, US-003, US-004, US-005). QML singleton `Library`
// (qml/registration/UiRegistration.h).
//
//   mode: "setup"     no shelf item and no first scan running: the setup screen (TMDB step, "Add library folder")
//         "preparing" the first scan of an empty library is running: progress card + the shelf filling up
//         "home"      featured item + shelves (a later scan only shows the top bar's status pill)
//   homeHero: the item watched last ("Continue watching"), without one the first "Recently added" item
//   continueModel: "Continue watching", 20 cards (LibraryQueries::continueWatching)
//   recentModel: "Recently added", 20 items (LibraryQueries::recentlyAdded)
//   genreShelves: the 8 genres with the most items (3 at least), 20 items each (LibraryQueries::genreShelves)
//   banners: notices about disks that are not connected or share their ID (BannerModel)
//   scanState / scanning: the library scan (ScanService), for the progress card and the top bar's pill
//   itemCount: shelf items in the library ("N items added so far")
//   hasFolders: there is a library folder, connected or not. In "setup" mode: nothing in them belongs on a shelf
//   unmatchedCount: files without a match, extras not counted (top bar badge, setup screen's link)
//
// Follows the library: folders added / removed / changed, scan batches written, files matched. Several changes in one
// event loop turn cause one reload (Options::refreshDelayMs). Main thread only (Database).
class HomeViewModel : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QString mode READ mode NOTIFY modeChanged FINAL)
    Q_PROPERTY(int itemCount READ itemCount NOTIFY itemCountChanged FINAL)
    Q_PROPERTY(bool hasFolders READ hasFolders NOTIFY hasFoldersChanged FINAL)
    Q_PROPERTY(int unmatchedCount READ unmatchedCount NOTIFY unmatchedCountChanged FINAL)
    Q_PROPERTY(bool scanning READ scanning NOTIFY scanStateChanged FINAL)
    Q_PROPERTY(ScanState scanState READ scanState NOTIFY scanStateChanged FINAL)
    Q_PROPERTY(HomeHero homeHero READ homeHero NOTIFY homeHeroChanged FINAL)
    Q_PROPERTY(BannerModel *banners READ banners CONSTANT FINAL)
    Q_PROPERTY(ContinueShelfModel *continueModel READ continueModel CONSTANT FINAL)
    Q_PROPERTY(RecentShelfModel *recentModel READ recentModel CONSTANT FINAL)
    Q_PROPERTY(GenreShelvesModel *genreShelves READ genreShelves CONSTANT FINAL)

public:
    struct Options
    {
        int recentLimit = 20;
        int continueLimit = 20;
        int refreshDelayMs = 0; // coalescing delay of reloads after library changes
    };

    HomeViewModel(Database &database, FolderService &folders, ScanService &scans, MatchService &matches,
                  WatchStateService &watchState, Router &router, PlayGate &gate, const QString &imagesDir,
                  Options options, QObject *parent = nullptr);
    ~HomeViewModel() override;

    HomeViewModel(const HomeViewModel &) = delete;
    HomeViewModel &operator=(const HomeViewModel &) = delete;
    HomeViewModel(HomeViewModel &&) = delete;
    HomeViewModel &operator=(HomeViewModel &&) = delete;

    [[nodiscard]] QString mode() const;
    [[nodiscard]] int itemCount() const { return m_itemCount; }
    [[nodiscard]] bool hasFolders() const { return m_hasFolders; }
    [[nodiscard]] int unmatchedCount() const { return m_unmatchedCount; }
    [[nodiscard]] bool scanning() const;
    [[nodiscard]] ScanState scanState() const;
    [[nodiscard]] HomeHero homeHero() const { return m_hero; }
    [[nodiscard]] BannerModel *banners() const { return m_banners; }
    [[nodiscard]] ContinueShelfModel *continueModel() const { return m_continue; }
    [[nodiscard]] RecentShelfModel *recentModel() const { return m_recent; }
    [[nodiscard]] GenreShelvesModel *genreShelves() const { return m_genres; }

    // Reloads the shelf, hero and item count now (a scheduled reload is dropped).
    void refresh();
    // Reloads on the next event loop turn (or after Options::refreshDelayMs), once for several calls.
    void scheduleRefresh();
    [[nodiscard]] bool refreshPending() const { return m_refreshTimer.isActive(); }

    // Opens the detail page of a "Recently added" poster (Router.openMovie / openSeries). false for a pending item
    // (no detail page yet) or a row out of range.
    Q_INVOKABLE bool openRecent(int row);
    // The same for a poster of a genre shelf; openGenre(): the grid with everything of the genre.
    Q_INVOKABLE bool openGenreItem(int genreId, int row);
    Q_INVOKABLE bool openGenre(int genreId);
    // A "Continue watching" card: plays without asking, a half-watched file from its saved position, the next episode
    // from the beginning. false if the row or its folder is gone.
    Q_INVOKABLE bool playContinue(int row);
    // Its menu. `key`: ContinueShelfModel's role, the row may have moved since the menu opened. "Watched" marks the
    // movie / the card's episode.
    Q_INVOKABLE bool openContinueDetails(const QString &key);
    Q_INVOKABLE bool markContinueWatched(const QString &key);
    Q_INVOKABLE bool removeFromContinue(const QString &key);
    // The featured item's "Details"; false for a pending item.
    Q_INVOKABLE bool openHeroDetails();
    // The featured item's "Play" / "Resume": playContinue(0), or the newest item: a movie's file, the episode a series
    // goes on with, the first one of a pending item. false if there is nothing to play.
    Q_INVOKABLE bool playHero();

signals:
    void modeChanged();
    void itemCountChanged();
    void hasFoldersChanged();
    void unmatchedCountChanged();
    void scanStateChanged();
    void homeHeroChanged();

private:
    void onScanStateChanged();
    [[nodiscard]] HomeHero continueHero(const ContinueShelfModel::Row &row) const;
    [[nodiscard]] HomeHero recentHero(const ShelfItem &item) const;
    bool openDetails(ShelfItem::Kind kind, qint64 itemId);

    FolderService &m_folders;
    ScanService &m_scans;
    WatchStateService &m_watchState;
    Router &m_router;
    PlayGate &m_gate;
    Options m_options;
    LibraryQueries m_queries;
    BannerModel *m_banners;
    ContinueShelfModel *m_continue;
    RecentShelfModel *m_recent;
    GenreShelvesModel *m_genres;
    QTimer m_refreshTimer;
    HomeHero m_hero;
    int m_itemCount = 0;
    int m_unmatchedCount = 0;
    bool m_hasFolders = false;
    bool m_wasScanning = false;
    bool m_preparing = false;
};
