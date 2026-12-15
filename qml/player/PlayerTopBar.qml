// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Makara

// Back button and title over a scrim (proto.css .p-top).
Item {
    id: bar

    property string title: ""
    // Part of the bar whose hover keeps the controls visible.
    readonly property bool hovered: hover.hovered

    signal backRequested

    implicitHeight: Theme.playerTopScrimHeight

    Rectangle {
        anchors.fill: parent
        gradient: Theme.scrimPlayerTop
    }

    Item {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: Theme.space5 + Theme.playerIconButtonSize + Theme.space2

        HoverHandler {
            id: hover
        }

        IconButton {
            id: backButton

            objectName: "backButton"
            anchors.left: parent.left
            anchors.leftMargin: Theme.playerSidePadding
            anchors.top: parent.top
            anchors.topMargin: Theme.space5
            iconName: "arrow-left"
            //% "Back"
            readonly property string label: qsTrId("back")
            //% "%1 (%2)"
            text: qsTrId("with_shortcut").arg(backButton.label).arg("Esc")
            ghost: true
            size: Theme.playerIconButtonSize
            iconSize: Theme.playerIconSize
            onClicked: bar.backRequested()
        }

        AppText {
            objectName: "playerTitle"
            anchors.left: backButton.right
            anchors.leftMargin: Theme.space4
            anchors.right: parent.right
            anchors.rightMargin: Theme.playerSidePadding
            anchors.verticalCenter: backButton.verticalCenter
            text: bar.title
            font.pixelSize: Theme.typeH3Size
            font.weight: Theme.fontWeightSemibold
        }
    }
}
