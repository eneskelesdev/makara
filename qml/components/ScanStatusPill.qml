// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts
import Makara

// Top bar status pill while the library is scanned (proto.css .status-pill, s02-home #scanning; US-003): spinner,
// "N / M files" (Fmt.count) and a small progress track. While the folder is still being listed (total 0) it says
// which folder is scanned instead. Shows a `scanState`; the top bar shows it only while a scan runs. Without enough
// room (`availableWidth`) the track goes first, then the text ends in "…" (tool tip, Accessible.name).
Rectangle {
    id: pill

    property scanState scanState
    // Room the pill may take (top bar); it drops the progress track first, then elides the text.
    property real availableWidth: Theme.statusPillMaxWidth
    readonly property bool counting: pill.scanState.total > 0
    readonly property real room: Math.min(pill.availableWidth, Theme.statusPillMaxWidth)
    readonly property real textWidth: 2 * Theme.statusPillPadding + Theme.spinnerSize + Theme.space2 + Math.ceil(
                                          label.implicitWidth)
    readonly property real fullWidth: pill.textWidth + (pill.counting ? Theme.space2 + Theme.statusPillBarWidth : 0)
    readonly property bool barShown: pill.counting && pill.fullWidth <= pill.room
    readonly property alias label: label

    width: Math.min(pill.room, pill.barShown ? pill.fullWidth : pill.textWidth)
    implicitHeight: Theme.statusPillHeight
    radius: pill.height / 2
    color: Theme.colorBgSurface2
    Accessible.role: Accessible.Indicator
    Accessible.name: label.text

    RowLayout {
        id: row

        anchors.fill: parent
        anchors.leftMargin: Theme.statusPillPadding
        anchors.rightMargin: Theme.statusPillPadding
        spacing: Theme.space2

        Spinner {}

        AppText {
            id: label

            objectName: "statusPillText"
            Layout.fillWidth: true
            text: {
                Fmt.revision;
                if (!pill.counting)
                    //% "Scanning %1"
                    return qsTrId("scanning_folder").arg(pill.scanState.folderName);
                //% "%1 / %2 files"
                return qsTrId("scan_progress").arg(Fmt.count(pill.scanState.done)).arg(Fmt.count(pill.scanState.total));
            }
            color: Theme.colorTextSecondary
            font.pixelSize: Theme.typeCaptionSize
        }

        ProgressLine {
            objectName: "statusPillBar"
            Layout.preferredWidth: Theme.statusPillBarWidth
            Layout.preferredHeight: Theme.progressHeight
            visible: pill.barShown
            color: Theme.colorBgSurface3
            value: pill.counting ? pill.scanState.done / pill.scanState.total : 0
        }
    }
}
