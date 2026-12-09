// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Makara

// Keyboard focus indicator (docs/03-design.md, Erişilebilirlik): 2 px accent ring outside the decorated item with a
// 2 px gap in the background color. Place it as a child of the item it decorates; `shown` is bound to the control's
// keyboard focus (T.Control.visualFocus: focus by Tab / Backtab / shortcut, never by mouse).
Item {
    id: ring

    // Corner radius of the decorated item; the ring follows it outside.
    property real radius: 0
    property bool shown: false
    readonly property int outset: Theme.focusRingOffset + Theme.focusRingWidth

    objectName: "focusRing"
    anchors.fill: parent
    anchors.margins: -ring.outset
    visible: ring.shown
    z: 1

    Rectangle {
        anchors.fill: parent
        radius: ring.radius > 0 ? ring.radius + ring.outset : 0
        color: "transparent"
        border.width: Theme.focusRingWidth
        border.color: Theme.focusRingColor
    }

    Rectangle {
        anchors.fill: parent
        anchors.margins: Theme.focusRingWidth
        radius: ring.radius > 0 ? ring.radius + Theme.focusRingOffset : 0
        color: "transparent"
        border.width: Theme.focusRingOffset
        border.color: Theme.colorBgBase
    }
}
