// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Makara

// Thin progress bar (proto.css .bar): 4 px track, accent fill. `value` is 0..1; set Accessible.name to the progress
// in words where it matters (e.g. "%42 izlendi"). `trackColor` for lines over images (poster: black 55 %);
// `rounded: false` for a line flush with a card's edge.
Rectangle {
    id: line

    property real value: 0
    property color trackColor: Theme.colorProgressTrack
    property bool rounded: true
    readonly property real clampedValue: Math.max(0, Math.min(1, line.value))

    implicitHeight: Theme.progressHeight
    radius: line.rounded ? line.height / 2 : 0
    color: line.trackColor
    Accessible.role: Accessible.ProgressBar

    Rectangle {
        objectName: "progressFill"
        width: line.width * line.clampedValue
        height: line.height
        radius: line.radius
        color: Theme.colorAccent
        visible: line.clampedValue > 0
    }
}
