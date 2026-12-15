// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Makara

// Rounded-corner mask of a poster face (Poster.qml MultiEffect maskSource): an invisible layered rectangle. One per
// poster, or one per grid shared by all its posters (Poster.sharedMask).
Rectangle {
    radius: Theme.radiusSm
    antialiasing: true
    visible: false
    layer.enabled: true
}
