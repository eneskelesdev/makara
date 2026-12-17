// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// QML registration of the view-model types (QML_FOREIGN pattern, T-046): the classes live in makara_services (src/ui).

#include "app/AppContext.h"
#include "platform/AppPaths.h"
#include "ui/AboutInfo.h"
#include "ui/BrowseViewModel.h"
#include "ui/DetailsViewModel.h"
#include "ui/EpisodeListModel.h"
#include "ui/FileOpener.h"
#include "ui/FixMatchViewModel.h"
#include "ui/GenreShelvesModel.h"
#include "ui/GridModel.h"
#include "ui/HomeViewModel.h"
#include "ui/LaunchContext.h"
#include "ui/MovieDetailModel.h"
#include "ui/NextEpisodeController.h"
#include "ui/PlayGate.h"
#include "ui/Router.h"
#include "ui/SeriesDetailModel.h"
#include "ui/SubtitleSearchModel.h"
#include "ui/SubtitleSettingsViewModel.h"
#include "ui/TmdbSettingsViewModel.h"
#include "ui/TrackListModel.h"
#include "ui/UnmatchedModel.h"
#include "ui/WindowGeometry.h"

#include <QJSEngine>
#include <QQmlEngine>
#include <QtQmlIntegration/qqmlintegration.h>

struct TrackListModelRegistration
{
    Q_GADGET
    QML_FOREIGN(TrackListModel)
    QML_NAMED_ELEMENT(TrackListModel)
};

struct ThirdPartyComponentRegistration
{
    Q_GADGET
    QML_FOREIGN(ThirdPartyComponent)
    QML_VALUE_TYPE(thirdPartyComponent)
};

// Singleton `About`: version, licence and components for Settings > About (AboutInfo), one per engine.
struct AboutRegistration
{
    Q_GADGET
    QML_FOREIGN(AboutInfo)
    QML_NAMED_ELEMENT(About)
    QML_SINGLETON

public:
    static AboutInfo *create(QQmlEngine * /*qmlEngine*/, QJSEngine * /*jsEngine*/) { return new AboutInfo(); }
};

// Singleton `Launch`: the LaunchContext main.cpp installed, or an empty one (QML tests, tools).
struct LaunchRegistration
{
    Q_GADGET
    QML_FOREIGN(LaunchContext)
    QML_NAMED_ELEMENT(Launch)
    QML_SINGLETON

public:
    static LaunchContext *create(QQmlEngine * /*qmlEngine*/, QJSEngine * /*jsEngine*/)
    {
        if (LaunchContext *context = LaunchContext::current()) {
            QJSEngine::setObjectOwnership(context, QJSEngine::CppOwnership);
            return context;
        }
        return new LaunchContext(); // owned by the QML engine
    }
};

// Singleton `Router`: page navigation of the shell (Main.qml mirrors it in a StackView): the AppContext's instance,
// or one per engine without an AppContext (tools, tests that load QML without TestAppContext).
struct RouterRegistration
{
    Q_GADGET
    QML_FOREIGN(Router)
    QML_NAMED_ELEMENT(Router)
    QML_SINGLETON

public:
    static Router *create(QQmlEngine * /*qmlEngine*/, QJSEngine * /*jsEngine*/)
    {
        if (AppContext *context = AppContext::current()) {
            QJSEngine::setObjectOwnership(&context->router(), QJSEngine::CppOwnership);
            return &context->router();
        }
        return new Router(); // owned by the QML engine
    }
};

// Singleton `WindowGeometry`: main window size/position/maximized state in the settings file (AppPaths): the
// AppContext's instance, or one per engine without an AppContext.
struct WindowGeometryRegistration
{
    Q_GADGET
    QML_FOREIGN(WindowGeometry)
    QML_NAMED_ELEMENT(WindowGeometry)
    QML_SINGLETON

public:
    static WindowGeometry *create(QQmlEngine * /*qmlEngine*/, QJSEngine * /*jsEngine*/)
    {
        if (AppContext *context = AppContext::current()) {
            QJSEngine::setObjectOwnership(&context->windowGeometry(), QJSEngine::CppOwnership);
            return &context->windowGeometry();
        }
        return new WindowGeometry(AppPaths::settingsFile()); // owned by the QML engine
    }
};

// Singleton `SubtitleSearch`: the player's online subtitle search (T-039); none without an AppContext.
struct SubtitleSearchRegistration
{
    Q_GADGET
    QML_FOREIGN(SubtitleSearchModel)
    QML_NAMED_ELEMENT(SubtitleSearch)
    QML_SINGLETON

public:
    static SubtitleSearchModel *create(QQmlEngine * /*qmlEngine*/, QJSEngine * /*jsEngine*/)
    {
        AppContext *context = AppContext::current();
        if (!context) {
            return nullptr;
        }
        QJSEngine::setObjectOwnership(&context->subtitleSearch(), QJSEngine::CppOwnership);
        return &context->subtitleSearch();
    }
};

// Singleton `SubtitleSettings`: Settings > Subtitles (T-038); none without an AppContext, like `TmdbSettings`.
struct SubtitleSettingsRegistration
{
    Q_GADGET
    QML_FOREIGN(SubtitleSettingsViewModel)
    QML_NAMED_ELEMENT(SubtitleSettings)
    QML_SINGLETON

public:
    static SubtitleSettingsViewModel *create(QQmlEngine * /*qmlEngine*/, QJSEngine * /*jsEngine*/)
    {
        AppContext *context = AppContext::current();
        if (!context) {
            return nullptr;
        }
        QJSEngine::setObjectOwnership(&context->subtitleSettings(), QJSEngine::CppOwnership);
        return &context->subtitleSettings();
    }
};

// Singleton `TmdbSettings`: Settings > TMDB and Home's "no TMDB key" banner (T-014). Like `Folders`, there is none
// without an AppContext.
struct TmdbSettingsRegistration
{
    Q_GADGET
    QML_FOREIGN(TmdbSettingsViewModel)
    QML_NAMED_ELEMENT(TmdbSettings)
    QML_SINGLETON

public:
    static TmdbSettingsViewModel *create(QQmlEngine * /*qmlEngine*/, QJSEngine * /*jsEngine*/)
    {
        AppContext *context = AppContext::current();
        if (!context) {
            return nullptr;
        }
        QJSEngine::setObjectOwnership(&context->tmdbSettings(), QJSEngine::CppOwnership);
        return &context->tmdbSettings();
    }
};

// `Library.homeHero` (valid, kind, itemId, pending, title, year, overview, backdropUrl): read-only value type (T-016).
struct HomeHeroRegistration
{
    Q_GADGET
    QML_FOREIGN(HomeHero)
    QML_VALUE_TYPE(homeHero)
};

// `Library.recentModel` (roles: itemId, kind, title, year, posterUrl, pending).
struct ContinueShelfModelRegistration
{
    Q_GADGET
    QML_FOREIGN(ContinueShelfModel)
    QML_NAMED_ELEMENT(ContinueShelfModel)
    QML_UNCREATABLE("ContinueShelfModel is provided by Library.continueModel")
};

// `Library.banners` (roles: duplicate, diskName).
struct BannerModelRegistration
{
    Q_GADGET
    QML_FOREIGN(BannerModel)
    QML_NAMED_ELEMENT(BannerModel)
    QML_UNCREATABLE("BannerModel is provided by Library.banners")
};

struct RecentShelfModelRegistration
{
    Q_GADGET
    QML_FOREIGN(RecentShelfModel)
    QML_NAMED_ELEMENT(RecentShelfModel)
    QML_UNCREATABLE("RecentShelfModel is provided by Library.recentModel")
};

struct GenreShelvesModelRegistration
{
    Q_GADGET
    QML_FOREIGN(GenreShelvesModel)
    QML_NAMED_ELEMENT(GenreShelvesModel)
    QML_UNCREATABLE("GenreShelvesModel is provided by Library.genreShelves")
};

// Browsing models (T-017). The view-models of the browse and detail pages (T-019 - T-021) provide them; registered
// here so QML knows their types and enums (GridModel.ByTitle, ...).
struct GridModelRegistration
{
    Q_GADGET
    QML_FOREIGN(GridModel)
    QML_NAMED_ELEMENT(GridModel)
    QML_UNCREATABLE("GridModel is provided by a view-model")
};

struct EpisodeListModelRegistration
{
    Q_GADGET
    QML_FOREIGN(EpisodeListModel)
    QML_NAMED_ELEMENT(EpisodeListModel)
    QML_UNCREATABLE("EpisodeListModel is provided by SeriesDetailModel.episodes")
};

struct MovieDetailModelRegistration
{
    Q_GADGET
    QML_FOREIGN(MovieDetailModel)
    QML_NAMED_ELEMENT(MovieDetailModel)
    QML_UNCREATABLE("MovieDetailModel is provided by a view-model")
};

struct SeriesDetailModelRegistration
{
    Q_GADGET
    QML_FOREIGN(SeriesDetailModel)
    QML_NAMED_ELEMENT(SeriesDetailModel)
    QML_UNCREATABLE("SeriesDetailModel is provided by a view-model")
};

// Singleton `Library`: Home's view-model (HomeViewModel: mode, homeHero, recentModel, scanState, scanning, itemCount,
// openRecent(row), openHeroDetails(), playHero(), continueModel, playContinue(row), openContinueDetails(key),
// markContinueWatched(key), removeFromContinue(key)). Like `Folders`, there is none without an AppContext.
struct LibrarySingletonRegistration
{
    Q_GADGET
    QML_FOREIGN(HomeViewModel)
    QML_NAMED_ELEMENT(Library)
    QML_SINGLETON

public:
    static HomeViewModel *create(QQmlEngine * /*qmlEngine*/, QJSEngine * /*jsEngine*/)
    {
        AppContext *context = AppContext::current();
        if (!context) {
            return nullptr;
        }
        QJSEngine::setObjectOwnership(&context->home(), QJSEngine::CppOwnership);
        return &context->home();
    }
};

// Singleton `Unmatched`: the Unmatched page's rows (UnmatchedModel). There is none without an AppContext.
struct UnmatchedSingletonRegistration
{
    Q_GADGET
    QML_FOREIGN(UnmatchedModel)
    QML_NAMED_ELEMENT(Unmatched)
    QML_SINGLETON

public:
    static UnmatchedModel *create(QQmlEngine * /*qmlEngine*/, QJSEngine * /*jsEngine*/)
    {
        AppContext *context = AppContext::current();
        if (!context) {
            return nullptr;
        }
        QJSEngine::setObjectOwnership(&context->unmatched(), QJSEngine::CppOwnership);
        return &context->unmatched();
    }
};

// Singleton `FixMatch`: the "Fix match" dialog (FixMatchViewModel). There is none without an AppContext.
struct FixMatchSingletonRegistration
{
    Q_GADGET
    QML_FOREIGN(FixMatchViewModel)
    QML_NAMED_ELEMENT(FixMatch)
    QML_SINGLETON

public:
    static FixMatchViewModel *create(QQmlEngine * /*qmlEngine*/, QJSEngine * /*jsEngine*/)
    {
        AppContext *context = AppContext::current();
        if (!context) {
            return nullptr;
        }
        QJSEngine::setObjectOwnership(&context->fixMatch(), QJSEngine::CppOwnership);
        return &context->fixMatch();
    }
};

// Singleton `PlayGate`: the dialogs shown instead of the player (disk not connected, file not found). There is none
// without an AppContext.
struct PlayGateSingletonRegistration
{
    Q_GADGET
    QML_FOREIGN(PlayGate)
    QML_NAMED_ELEMENT(PlayGate)
    QML_SINGLETON

public:
    static PlayGate *create(QQmlEngine * /*qmlEngine*/, QJSEngine * /*jsEngine*/)
    {
        AppContext *context = AppContext::current();
        if (!context) {
            return nullptr;
        }
        QJSEngine::setObjectOwnership(&context->playGate(), QJSEngine::CppOwnership);
        return &context->playGate();
    }
};

// Singleton `FileOpener`: opens a video file from anywhere (Ctrl+O, drop, command line). There is none without an
// AppContext.
struct FileOpenerRegistration
{
    Q_GADGET
    QML_FOREIGN(FileOpener)
    QML_NAMED_ELEMENT(FileOpener)
    QML_SINGLETON

public:
    static FileOpener *create(QQmlEngine * /*qmlEngine*/, QJSEngine * /*jsEngine*/)
    {
        AppContext *context = AppContext::current();
        if (!context) {
            return nullptr;
        }
        QJSEngine::setObjectOwnership(&context->fileOpener(), QJSEngine::CppOwnership);
        return &context->fileOpener();
    }
};

// Singleton `NextEpisode`: the "Up next" card of the player and its setting. There is none without an AppContext.
struct NextEpisodeRegistration
{
    Q_GADGET
    QML_FOREIGN(NextEpisodeController)
    QML_NAMED_ELEMENT(NextEpisode)
    QML_SINGLETON

public:
    static NextEpisodeController *create(QQmlEngine * /*qmlEngine*/, QJSEngine * /*jsEngine*/)
    {
        AppContext *context = AppContext::current();
        if (!context) {
            return nullptr;
        }
        QJSEngine::setObjectOwnership(&context->nextEpisode(), QJSEngine::CppOwnership);
        return &context->nextEpisode();
    }
};

// Singleton `Browse`: the Movies / TV Shows grids (BrowseViewModel: movies, series, model(mode), load(mode),
// open(mode, row)). Like `Library`, there is none without an AppContext.
struct BrowseSingletonRegistration
{
    Q_GADGET
    QML_FOREIGN(BrowseViewModel)
    QML_NAMED_ELEMENT(Browse)
    QML_SINGLETON

public:
    static BrowseViewModel *create(QQmlEngine * /*qmlEngine*/, QJSEngine * /*jsEngine*/)
    {
        AppContext *context = AppContext::current();
        if (!context) {
            return nullptr;
        }
        QJSEngine::setObjectOwnership(&context->browse(), QJSEngine::CppOwnership);
        return &context->browse();
    }
};

// Singleton `Details`: the detail pages (DetailsViewModel: movie, series, playMovie(resume), playNextEpisode(),
// playEpisode(fileId, resume), markMovieWatched(watched), markEpisodeWatched(fileId, watched),
// markSeasonWatched(season)). Like `Library`, there is none without an AppContext.
struct DetailsSingletonRegistration
{
    Q_GADGET
    QML_FOREIGN(DetailsViewModel)
    QML_NAMED_ELEMENT(Details)
    QML_SINGLETON

public:
    static DetailsViewModel *create(QQmlEngine * /*qmlEngine*/, QJSEngine * /*jsEngine*/)
    {
        AppContext *context = AppContext::current();
        if (!context) {
            return nullptr;
        }
        QJSEngine::setObjectOwnership(&context->details(), QJSEngine::CppOwnership);
        return &context->details();
    }
};
