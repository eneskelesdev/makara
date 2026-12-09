// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Makara

// Top bar navigation item (proto.css .nav a): pill hover, the current section underlined in accent, optional count
// badge (hidden at 0).
ControlBase {
    id: tab

    property string text: ""
    property bool current: false
    property int count: 0
    // Accessible description of the count ("3 eşleşmeyen dosya").
    property string countDescription: ""

    implicitHeight: Theme.navItemHeight
    implicitWidth: tab.implicitContentWidth + tab.leftPadding + tab.rightPadding
    horizontalPadding: Theme.space3
    Accessible.role: Accessible.PageTab
    Accessible.name: tab.text
    Accessible.description: tab.count > 0 ? tab.countDescription : ""
    Accessible.selected: tab.current

    background: Rectangle {
        radius: tab.current ? 0 : height / 2
        color: tab.hot && !tab.current ? Theme.colorNavHover : "transparent"

        Behavior on color {
            ColorAnimation {
                duration: Theme.motionFast
            }
        }

        Rectangle {
            objectName: "currentIndicator"
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: Theme.navIndicatorHeight
            color: Theme.colorAccent
            visible: tab.current
        }

        FocusRing {
            radius: Theme.radiusSm
            shown: tab.visualFocus
        }
    }

    contentItem: Row {
        spacing: Theme.space2

        AppText {
            anchors.verticalCenter: parent.verticalCenter
            text: tab.text
            color: tab.current || tab.hot ? Theme.colorTextPrimary : Theme.colorTextSecondary
            font.pixelSize: Theme.typeLabelSize
            font.weight: tab.current ? Theme.fontWeightSemibold : Theme.fontWeightMedium
        }

        Badge {
            objectName: "countBadge"
            anchors.verticalCenter: parent.verticalCenter
            variant: "count"
            text: Fmt.count(tab.count)
            visible: tab.count > 0
        }
    }
}
