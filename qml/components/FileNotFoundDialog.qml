// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts
import Makara

// "File not found" (s04-movie #notfound; US-022): the disk is connected, but the file to be played is not where it was
// (PlayGate.state "notFound"): the expected path and "Rescan" of its folder. It opens and closes by itself.
AppDialog {
    id: dialog

    readonly property bool wanted: !!PlayGate && PlayGate.state === "notFound"

    function openIfWanted() {
        if (dialog.wanted)
            dialog.open();
    }

    // Closed at once, before the player takes the keyboard; opened a turn later, when a dialog that asked for the file
    // (resume choice) is gone.
    onWantedChanged: {
        if (dialog.wanted)
            Qt.callLater(dialog.openIfWanted);
        else
            dialog.close();
    }

    iconName: "circle-x"
    tone: "error"
    alert: true
    //% "File not found"
    title: qsTrId("dlg_notfound_title")
    //% "Close"
    rejectText: qsTrId("close")
    //% "Rescan"
    acceptText: qsTrId("rescan")
    acceptIconName: "rotate-ccw"
    onAccepted: PlayGate.rescan()
    onRejected: {
        if (dialog.wanted)
            PlayGate.cancel();
    }

    AppText {
        objectName: "notFoundText"
        Layout.fillWidth: true
        //% "%1 is connected, but this file isn’t where it should be:"
        text: qsTrId("dlg_notfound_text").arg(Fmt.bold(PlayGate ? PlayGate.diskName : ""))
        textFormat: Text.StyledText
        color: Theme.colorTextSecondary
        wrapMode: Text.Wrap
    }

    Rectangle {
        Layout.fillWidth: true
        implicitHeight: path.implicitHeight + 2 * Theme.space2
        radius: Theme.radiusSm
        color: Theme.colorBgSurface

        AppText {
            id: path

            objectName: "notFoundPath"
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            anchors.margins: Theme.space3
            text: PlayGate ? PlayGate.expectedPath : ""
            textFormat: Text.PlainText
            color: Theme.colorTextSecondary
            font.family: Theme.fontFamilyMono
            font.pixelSize: Theme.typeCaptionSize
            wrapMode: Text.WrapAnywhere
        }
    }

    AppText {
        Layout.fillWidth: true
        //% "If the file was moved or renamed, rescan the library."
        text: qsTrId("dlg_notfound_hint")
        color: Theme.colorTextSecondary
        wrapMode: Text.Wrap
    }
}
