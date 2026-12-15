// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Makara

// Round icon button (proto.css .icon-btn): 40 px (player 44, small 32). `text` is both the tool tip and the
// accessible name and must say what the button does, with its shortcut if any ("Duraklat (Space)").
// `highlighted` = pressed / open state (accent-subtle background, accent icon); `ghost` = no background until hover.
ControlBase {
    id: control

    property string iconName: ""
    property string text: ""
    property bool ghost: false
    property bool highlighted: false
    property int size: Theme.iconButtonSize
    property int iconSize: Theme.iconSizeMd
    property bool toolTipAbove: false

    implicitWidth: control.size
    implicitHeight: control.size
    opacity: control.enabled ? 1 : Theme.opacityDisabled
    Accessible.name: control.text
    Accessible.checkable: control.highlighted
    Accessible.checked: control.highlighted

    background: Rectangle {
        radius: width / 2
        color: {
            if (control.highlighted)
                return Theme.colorAccentSubtle;
            if (control.ghost)
                return control.hot ? Theme.colorHoverOverlay : "transparent";
            return control.hot ? Theme.colorControlSecondaryHover : Theme.colorControlSecondary;
        }

        Behavior on color {
            ColorAnimation {
                duration: Theme.motionFast
            }
        }

        FocusRing {
            radius: parent.width / 2
            shown: control.visualFocus
        }
    }

    contentItem: Item {
        AppIcon {
            anchors.centerIn: parent
            name: control.iconName
            size: control.iconSize
            color: control.highlighted ? Theme.colorAccent : Theme.colorTextPrimary
        }
    }

    AppToolTip {
        objectName: "toolTip"
        text: control.text
        above: control.toolTipAbove
        visible: control.text !== "" && (control.hovered || control.visualFocus)
    }
}
