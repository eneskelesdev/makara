// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Makara

// "This file can't be played" (US-010, s06-player "error"): message, file path and "Back" (first focus).
Rectangle {
    id: view

    property string filePath: ""

    signal backRequested

    objectName: "errorView"
    color: Theme.colorBgPlayer
    Accessible.role: Accessible.AlertMessage
    Accessible.name: title.text
    onVisibleChanged: {
        if (view.visible)
            backButton.forceActiveFocus(Qt.OtherFocusReason);
    }

    Column {
        anchors.centerIn: parent
        width: Math.min(parent.width - 2 * Theme.space6, Theme.messageMaxWidth)
        spacing: Theme.space2

        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            width: Theme.messageIconCircle
            height: Theme.messageIconCircle
            radius: width / 2
            color: Theme.colorDangerSubtle

            AppIcon {
                anchors.centerIn: parent
                name: "circle-x"
                size: Theme.playerPlayIconSize
                color: Theme.colorDanger
            }
        }

        AppText {
            id: title

            objectName: "errorTitle"
            width: parent.width
            topPadding: Theme.space2
            horizontalAlignment: Text.AlignHCenter
            //% "This file can’t be played"
            text: qsTrId("err_unplayable")
            font.pixelSize: Theme.typeH2Size
            font.weight: Theme.fontWeightBold
            wrapMode: Text.Wrap
        }

        AppText {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            //% "The file may be damaged or its format isn’t supported."
            text: qsTrId("err_unplayable_text")
            color: Theme.colorTextSecondary
            wrapMode: Text.Wrap
        }

        AppText {
            objectName: "errorPath"
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: view.filePath
            color: Theme.colorTextTertiary
            font.family: Theme.fontFamilyMono
            font.pixelSize: Theme.typeCaptionSize
            wrapMode: Text.WrapAnywhere
        }

        Item {
            width: parent.width
            height: Theme.space2
        }

        AppButton {
            id: backButton

            objectName: "errorBackButton"
            anchors.horizontalCenter: parent.horizontalCenter
            variant: "primary"
            iconName: "arrow-left"
            //% "Back"
            text: qsTrId("back")
            onClicked: view.backRequested()
        }
    }
}
