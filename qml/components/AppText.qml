// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import Makara

// Text in the UI font. Single line by default; a truncated text ends with "…" and shows the full text as a tool tip
// on hover (docs/03-design.md: long texts, US-034).
Text {
    id: label

    color: Theme.colorTextPrimary
    font.family: Theme.fontFamilyUi
    font.pixelSize: Theme.typeBodySize
    elide: Text.ElideRight

    HoverHandler {
        id: hover

        enabled: label.truncated
    }

    Loader {
        active: hover.hovered && label.truncated
        sourceComponent: Item {
            AppToolTip {
                parent: label
                visible: true
                text: label.text
            }
        }
    }
}
