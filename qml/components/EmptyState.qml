// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Makara

// Centered empty state (docs/03-design.md "Boş / yükleniyor / hata durumları", proto.css .empty): the icon in a
// surface-2 circle, title, explanation (at most Theme.emptyTextMaxWidth wide) and an optional secondary button
// (`actionText`, actionTriggered).
Column {
    id: empty

    property string iconName: ""
    property color iconColor: Theme.colorTextTertiary
    property string title: ""
    property string text: ""
    property string actionText: ""
    property string actionIconName: ""
    readonly property alias actionButton: actionButton

    signal actionTriggered

    spacing: Theme.space3

    Rectangle {
        objectName: "emptyIcon"
        anchors.horizontalCenter: parent.horizontalCenter
        width: Theme.emptyIconCircle
        height: Theme.emptyIconCircle
        radius: width / 2
        color: Theme.colorBgSurface2
        visible: empty.iconName !== ""

        AppIcon {
            anchors.centerIn: parent
            name: empty.iconName
            size: Theme.iconSizeXl
            color: empty.iconColor
        }
    }

    AppText {
        objectName: "emptyTitle"
        width: empty.width
        horizontalAlignment: Text.AlignHCenter
        text: empty.title
        font.pixelSize: Theme.typeH2Size
        font.weight: Theme.fontWeightSemibold
        lineHeight: Theme.typeH2Line
        lineHeightMode: Text.FixedHeight
        wrapMode: Text.Wrap
        Accessible.role: Accessible.Heading
    }

    AppText {
        objectName: "emptyText"
        anchors.horizontalCenter: parent.horizontalCenter
        width: Math.min(empty.width, Theme.emptyTextMaxWidth)
        horizontalAlignment: Text.AlignHCenter
        text: empty.text
        color: Theme.colorTextSecondary
        lineHeight: Theme.typeBodyLine
        lineHeightMode: Text.FixedHeight
        wrapMode: Text.Wrap
        visible: empty.text !== ""
    }

    // Extra room above the action (proto.css .empty .actions margin-top).
    Item {
        width: 1
        height: Theme.space3 - empty.spacing
        visible: actionButton.visible
    }

    AppButton {
        id: actionButton

        objectName: "emptyAction"
        anchors.horizontalCenter: parent.horizontalCenter
        visible: empty.actionText !== ""
        variant: "secondary"
        text: empty.actionText
        iconName: empty.actionIconName
        onClicked: empty.actionTriggered()
    }
}
