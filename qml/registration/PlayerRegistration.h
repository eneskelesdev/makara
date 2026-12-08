// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// QML registration of the player types (QML_FOREIGN pattern, T-046): the classes live in makara_services
// (src/player); only these registration structs belong to the Makara QML module.

#include "player/MpvVideoItem.h"
#include "player/PlayerEngine.h"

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
