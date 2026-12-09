// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Effects
import Makara

// Single-layer drop shadow (tokens --shadow-1 / --shadow-2, MultiEffect). Declare it before (below) the item it
// shades: `ElevationShadow { source: card; anchors.fill: card }`.
MultiEffect {
    id: shadow

    // 1: hovered poster, 2: menu / dialog / panel / toast.
    property int level: 2

    shadowEnabled: true
    shadowColor: shadow.level === 1 ? Theme.shadow1Color : Theme.shadow2Color
    shadowBlur: shadow.level === 1 ? Theme.shadow1Blur : Theme.shadow2Blur
    shadowVerticalOffset: shadow.level === 1 ? Theme.shadow1VerticalOffset : Theme.shadow2VerticalOffset
    shadowHorizontalOffset: 0
    autoPaddingEnabled: true
}
