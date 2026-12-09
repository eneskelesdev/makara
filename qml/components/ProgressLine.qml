// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Makara

// Thin progress bar (proto.css .bar): 4 px track, accent fill. `value` is 0..1; set Accessible.name to the progress
// in words where it matters (e.g. "%42 izlendi").
Rectangle {
    id: line

    property real value: 0
    readonly property real clampedValue: Math.max(0, Math.min(1, line.value))

    implicitHeight: Theme.progressHeight
    radius: line.height / 2
    color: Theme.colorProgressTrack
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
