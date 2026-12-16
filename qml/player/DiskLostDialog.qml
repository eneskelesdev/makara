// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts
import Makara

// "Disk disconnected" (s06-player #disk-lost, US-024): the disk of the playing file went away (DiskLoss). Opens by
// itself; "OK" / Esc closes it, then `dismissed` asks the page to leave the player.
AppDialog {
    id: dialog

    readonly property bool wanted: !!DiskLoss && DiskLoss.lost

    signal dismissed

    onWantedChanged: {
        if (dialog.wanted)
            dialog.open();
        else
            dialog.close();
    }
    // After AppDialog has given the focus back: the page below takes it when the player is gone.
    onClosed: {
        if (dialog.wanted)
            dialog.dismissed();
    }

    iconName: "unplug"
    tone: "warning"
    alert: true
    //% "Disk disconnected"
    title: qsTrId("dlg_disk_lost_title")
    rejectVisible: false
    //% "OK"
    acceptText: qsTrId("ok")

    AppText {
        objectName: "diskLostText"
        Layout.fillWidth: true
        text: {
            const disk = Fmt.bold(DiskLoss ? DiskLoss.diskName : "");
            if (!DiskLoss || DiskLoss.savedPosition < 0)
                //% "%1 was removed or lost connection."
                return qsTrId("dlg_disk_lost_text_no_position").arg(disk);
            //% "%1 was removed or lost connection. Your position was saved: %2."
            return qsTrId("dlg_disk_lost_text").arg(disk).arg(Fmt.clock(DiskLoss.savedPosition));
        }
        textFormat: Text.StyledText
        color: Theme.colorTextSecondary
        wrapMode: Text.Wrap
    }
}
