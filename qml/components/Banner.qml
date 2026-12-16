// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts
import Makara

// Full-width notice strip under the top bar (proto.css .banner): info / warning / error, optional action button and
// close button. It does not hide itself: the owner reacts to `dismissed` (and may remember it, ADR-003).
Rectangle {
    id: banner

    // info | warning | error
    property string kind: "info"
    property string text: ""
    // What a screen reader says; set it when `text` has markup.
    property string plainText: banner.text
    // Text.PlainText by default; Text.StyledText for a bold disk name (escape user data first).
    property int textFormat: Text.PlainText
    // Default icon per kind; override for a specific one (e.g. "key").
    property string iconName: {
        switch (banner.kind) {
        case "error":
            return "circle-x";
        case "warning":
            return "triangle-alert";
        default:
            return "info";
        }
    }

    property string actionText: ""
    property string actionVariant: "secondary"
    property bool closable: false
    property int horizontalPadding: Theme.pageGutterSm

    readonly property alias closeButton: closeButton

    signal actionTriggered
    signal dismissed

    implicitHeight: Math.max(Theme.bannerHeight, layout.implicitHeight + 2 * Theme.space2)
    color: Theme.colorBgSurface2
    Accessible.role: Accessible.StatusBar
    Accessible.name: banner.plainText

    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: Theme.borderWidth
        color: Theme.colorBorder
    }

    RowLayout {
        id: layout

        anchors.fill: parent
        anchors.leftMargin: banner.horizontalPadding
        anchors.rightMargin: banner.horizontalPadding
        anchors.topMargin: Theme.space2
        anchors.bottomMargin: Theme.space2
        spacing: Theme.space3

        AppIcon {
            name: banner.iconName
            color: {
                switch (banner.kind) {
                case "error":
                    return Theme.colorDanger;
                case "warning":
                    return Theme.colorAccent;
                default:
                    return Theme.colorInfo;
                }
            }
        }

        AppText {
            objectName: "bannerText"
            Layout.fillWidth: true
            text: banner.text
            textFormat: banner.textFormat
            font.pixelSize: Theme.typeLabelSize
            lineHeight: Theme.typeLabelLine
            lineHeightMode: Text.FixedHeight
            wrapMode: Text.Wrap
            maximumLineCount: 2
        }

        AppButton {
            objectName: "bannerAction"
            text: banner.actionText
            variant: banner.actionVariant
            size: "sm"
            visible: banner.actionText !== ""
            onClicked: banner.actionTriggered()
        }

        IconButton {
            id: closeButton

            objectName: "bannerClose"
            iconName: "x"
            //% "Close"
            text: qsTrId("close")
            ghost: true
            size: Theme.iconButtonSizeSm
            iconSize: Theme.iconSizeSm
            visible: banner.closable
            onClicked: banner.dismissed()
        }
    }
}
