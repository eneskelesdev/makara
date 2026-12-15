// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Templates as T
import Makara

// Tool tip in the application style (below its parent, centered). Shown after Theme.tooltipDelay.
T.ToolTip {
    id: tip

    // Above the parent instead of below it (controls at the bottom edge of the window).
    property bool above: false

    x: tip.parent ? (tip.parent.width - tip.implicitWidth) / 2 : 0
    y: tip.above ? -tip.implicitHeight - Theme.space1 : tip.parent ? tip.parent.height + Theme.space1 : 0
    implicitWidth: Math.max(tip.implicitBackgroundWidth, tip.implicitContentWidth + tip.leftPadding + tip.rightPadding)
    implicitHeight: Math.max(tip.implicitBackgroundHeight, tip.implicitContentHeight + tip.topPadding
                             + tip.bottomPadding)
    delay: Theme.tooltipDelay
    horizontalPadding: Theme.space2
    verticalPadding: Theme.space1
    closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutsideParent | T.Popup.CloseOnReleaseOutsideParent

    contentItem: Text {
        text: tip.text
        color: Theme.colorTextPrimary
        font.family: Theme.fontFamilyUi
        font.pixelSize: Theme.typeCaptionSize
        lineHeight: Theme.typeCaptionLine
        lineHeightMode: Text.FixedHeight
        wrapMode: Text.Wrap
    }

    background: Rectangle {
        color: Theme.colorBgSurface3
        radius: Theme.radiusXs
        border.width: Theme.borderWidth
        border.color: Theme.colorBorder
    }
}
