// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// QML registration of the view-model types (QML_FOREIGN pattern, T-046): the classes live in makara_services (src/ui).

#include "app/AppContext.h"
#include "platform/AppPaths.h"
#include "ui/HomeViewModel.h"
#include "ui/LaunchContext.h"
#include "ui/PlayerPageModel.h"
#include "ui/Router.h"
#include "ui/TmdbSettingsViewModel.h"
#include "ui/WindowGeometry.h"

#include <QJSEngine>
#include <QQmlEngine>
#include <QtQmlIntegration/qqmlintegration.h>

struct PlayerPageModelRegistration
{
    Q_GADGET
    QML_FOREIGN(PlayerPageModel)
    QML_NAMED_ELEMENT(PlayerPageModel)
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
struct RecentShelfModelRegistration
{
    Q_GADGET
    QML_FOREIGN(RecentShelfModel)
    QML_NAMED_ELEMENT(RecentShelfModel)
    QML_UNCREATABLE("RecentShelfModel is provided by Library.recentModel")
};

// Singleton `Library`: Home's view-model (HomeViewModel: mode, homeHero, recentModel, scanState, scanning, itemCount,
// openRecent(row), openHeroDetails(), playHero()). Like `Folders`, there is none without an AppContext.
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
