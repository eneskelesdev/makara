// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Makara

// Shadow-1 of a hovered poster or card, placed below it. It is cast by a plain card of the same shape, never by the
// face itself: the face's layer already feeds its rounded-corner MultiEffect, and a second MultiEffect on the same
// layer draws a smaller copy of the image over it.
Item {
    id: hoverShadow

    property real radius: 0
    readonly property alias level: shadow.level

    ElevationShadow {
        id: shadow

        anchors.fill: card
        level: 1
        source: card
    }

    Rectangle {
        id: card

        anchors.fill: parent
        radius: hoverShadow.radius
        color: Theme.colorBgSurface2
    }
}
