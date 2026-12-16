// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// QML registration of the player types (QML_FOREIGN pattern, T-046): the classes live in makara_services
// (src/player); only these registration structs belong to the Makara QML module.

#include "app/AppContext.h"
#include "platform/LanguageManager.h"
#include "player/DiskLossWatch.h"
#include "player/MpvVideoItem.h"
#include "player/PlayerController.h"
#include "player/PlayerEngine.h"

#include <QJSEngine>
#include <QQmlEngine>
#include <QtQmlIntegration/qqmlintegration.h>

// Base class of VideoSurface; known to QML so its QQuickItem properties (anchors, width, ...) resolve.
struct MpvAbstractItemRegistration
{
    Q_GADGET
    QML_FOREIGN(MpvAbstractItem)
    QML_ANONYMOUS
};

struct VideoSurfaceRegistration
{
    Q_GADGET
    QML_FOREIGN(MpvVideoItem)
    QML_NAMED_ELEMENT(VideoSurface)
};

struct PlayerEngineRegistration
{
    Q_GADGET
    QML_FOREIGN(PlayerEngine)
    QML_NAMED_ELEMENT(PlayerEngine)
    QML_UNCREATABLE("PlayerEngine is provided by VideoSurface.engine")
};

// PlaybackDiagnostics as a QML value type (`diagnostics.hwdecCurrent`, ...), read-only in practice.
struct PlaybackDiagnosticsRegistration
{
    Q_GADGET
    QML_FOREIGN(PlaybackDiagnostics)
    QML_VALUE_TYPE(playbackDiagnostics)
};

// TrackInfo as a QML value type (`track.lang`, ...), read-only in practice.
struct TrackInfoRegistration
{
    Q_GADGET
    QML_FOREIGN(TrackInfo)
    QML_VALUE_TYPE(trackInfo)
};

// Singleton `DiskLoss`: the disk of the playing file went away (DiskLossWatch). There is none without an AppContext.
struct DiskLossRegistration
{
    Q_GADGET
    QML_FOREIGN(DiskLossWatch)
    QML_NAMED_ELEMENT(DiskLoss)
    QML_SINGLETON

public:
    static DiskLossWatch *create(QQmlEngine * /*qmlEngine*/, QJSEngine * /*jsEngine*/)
    {
        AppContext *context = AppContext::current();
        if (!context) {
            return nullptr;
        }
        QJSEngine::setObjectOwnership(&context->diskLoss(), QJSEngine::CppOwnership);
        return &context->diskLoss();
    }
};

// Singleton `Player`: the AppContext's controller; without an AppContext the one main.cpp set (T-052), else
// one per engine (no stored volume).
struct PlayerControllerRegistration
{
    Q_GADGET
    QML_FOREIGN(PlayerController)
    QML_NAMED_ELEMENT(Player)
    QML_SINGLETON

public:
    static PlayerController *create(QQmlEngine * /*qmlEngine*/, QJSEngine * /*jsEngine*/)
    {
        if (AppContext *context = AppContext::current()) {
            QJSEngine::setObjectOwnership(&context->player(), QJSEngine::CppOwnership);
            return &context->player();
        }
        if (PlayerController *player = PlayerController::current()) {
            QJSEngine::setObjectOwnership(player, QJSEngine::CppOwnership);
            return player;
        }
        return new PlayerController({}, LanguageManager::current()); // owned by the QML engine
    }
};
