// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Makara

// The app's mark and name (proto.css .wordmark): top bar and Settings > About (larger).
Row {
    id: wordmark

    property int markSize: Theme.wordmarkMarkSize
    property int textSize: Theme.wordmarkSize

    spacing: Theme.space2

    Rectangle {
        anchors.verticalCenter: parent.verticalCenter
        width: wordmark.markSize
        height: wordmark.markSize
        radius: width / 2
        color: "transparent"
        border.width: Theme.wordmarkMarkStroke
        border.color: Theme.colorAccent

        Rectangle {
            anchors.fill: parent
            anchors.margins: Theme.wordmarkMarkInset
            radius: width / 2
            color: Theme.colorAccent
        }
    }

    Text {
        anchors.verticalCenter: parent.verticalCenter
        //% "Makara"
        text: qsTrId("app_name")
        color: Theme.colorTextPrimary
        font.family: Theme.fontFamilyUi
        font.pixelSize: wordmark.textSize
        font.weight: Theme.fontWeightBlack
        font.letterSpacing: Theme.letterSpacingWordmark
    }
}
