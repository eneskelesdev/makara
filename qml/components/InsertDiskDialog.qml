// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts
import Makara

// "Connect the disk" (s04-movie #disk-dialog, #disk-retry, #disk-found; US-022): a file was to be played whose disk is
// not connected. Follows PlayGate.state: waiting with a spinner, "still not found" after "Try again", "found, starting"
// in green. The same dialog explains an ID that is on several disks (US-033), without "Try again". It opens and
// closes by itself; "Cancel" / Esc drops the request.
AppDialog {
    id: dialog

    readonly property string gateState: PlayGate ? PlayGate.state : ""
    readonly property bool duplicate: dialog.gateState === "duplicate"
    readonly property bool found: dialog.gateState === "found"
    readonly property bool wanted: ["waiting", "stillMissing", "duplicate", "found"].includes(dialog.gateState)
    readonly property string boldDisk: Fmt.bold(PlayGate ? PlayGate.diskName : "")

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

    iconName: dialog.found ? "hard-drive" : "unplug"
    tone: dialog.found ? "info" : "warning"
    title: {
        if (dialog.duplicate)
            //% "Disk ID conflict"
            return qsTrId("st_dup");
        //% "Connect the disk"
        return qsTrId("dlg_insert_title");
    }
    //% "Try again"
    acceptText: dialog.duplicate ? "" : qsTrId("retry")
    acceptIconName: "rotate-ccw"
    acceptEnabled: !dialog.found
    acceptCloses: false
    onAccepted: PlayGate.retry()
    onRejected: {
        if (dialog.wanted)
            PlayGate.cancel();
    }

    AppText {
        objectName: "insertText"
        Layout.fillWidth: true
        text: {
            if (dialog.duplicate)
                //% "The ID of %1 was found on more than one connected disk (e.g. a cloned disk). Because the right one can’t be determined, affected folders are kept offline; no records were deleted. Disconnect one of the disks."
                return qsTrId("uuid_dup_text").arg(dialog.boldDisk);
            //% "This title is on %1. Connect the disk to play it."
            return qsTrId("dlg_insert_text").arg(dialog.boldDisk);
        }
        textFormat: Text.StyledText
        color: Theme.colorTextSecondary
        wrapMode: Text.Wrap
    }

    RowLayout {
        Layout.fillWidth: true
        visible: !dialog.duplicate
        spacing: Theme.space2
        Accessible.role: Accessible.StatusBar
        Accessible.name: statusText.text

        Spinner {
            objectName: "insertSpinner"
            visible: dialog.gateState === "waiting"
        }

        AppIcon {
            visible: dialog.gateState !== "waiting"
            name: dialog.found ? "check" : "info"
            size: Theme.iconSizeSm
            color: statusText.color
        }

        AppText {
            id: statusText

            objectName: "insertStatus"
            Layout.fillWidth: true
            text: {
                switch (dialog.gateState) {
                case "found":
                    //% "Disk found, starting playback…"
                    return qsTrId("disk_found_starting");
                case "stillMissing":
                    //% "Disk still not found."
                    return qsTrId("disk_still_missing");
                default:
                    //% "Waiting for the disk. Playback starts automatically when it is connected."
                    return qsTrId("waiting_disk");
                }
            }
            color: dialog.found ? Theme.colorSuccess : Theme.colorTextSecondary
            font.pixelSize: Theme.typeCaptionSize
            wrapMode: Text.Wrap
        }
    }
}
