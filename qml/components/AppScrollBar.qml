// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Templates as T
import Makara

// Thin vertical scroll bar of the pages (proto.css scrollbar-width: thin, border-strong thumb).
T.ScrollBar {
    id: scrollBar

    implicitWidth: Theme.space2
    padding: Theme.borderWidth
    visible: scrollBar.size < 1.0
    minimumSize: Theme.space8 / Math.max(1, scrollBar.height)

    contentItem: Rectangle {
        radius: width / 2
        color: Theme.colorBorderStrong
        opacity: scrollBar.active ? 1 : Theme.skeletonOpacityMin
    }
}
