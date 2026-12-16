// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts
import Makara

// Progress of the first library scan (s01-setup #scanning .scan-card; US-003): folder being scanned, "N / M files"
// (Fmt.count) and "N items added so far", progress line. While the folder is still being listed (total 0) a spinner
// stands in for the line. Shows `Library.scanState` / `Library.itemCount`; never writes them.
Rectangle {
    id: card

    property scanState scanState
    property int itemCount: 0
    readonly property alias titleText: titleText
    readonly property alias progressText: progressText
    readonly property alias progressLine: progressLine

    implicitHeight: layout.implicitHeight + 2 * Theme.space5
    radius: Theme.radiusMd
    color: Theme.colorBgSurface
    border.width: Theme.borderWidth
    border.color: Theme.colorBorder
    Accessible.role: Accessible.Grouping
    Accessible.name: titleText.text
    Accessible.description: progressText.text

    RowLayout {
        id: layout

        anchors.fill: parent
        anchors.margins: Theme.space5
        spacing: Theme.space4

        Rectangle {
            Layout.preferredWidth: Theme.listRowIconSize
            Layout.preferredHeight: Theme.listRowIconSize
            Layout.alignment: Qt.AlignTop
            radius: Theme.radiusSm
            color: Theme.colorBgSurface3

            AppIcon {
                anchors.centerIn: parent
                name: "folder"
                color: Theme.colorTextSecondary
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: Theme.space1

            AppText {
                id: titleText

                objectName: "scanTitle"
                Layout.fillWidth: true
                //% "Scanning %1"
                text: qsTrId("scanning_folder").arg(card.scanState.folderName)
                font.weight: Theme.fontWeightSemibold
            }

            AppText {
                id: progressText

                objectName: "scanProgress"
                Layout.fillWidth: true
                text: {
                    Fmt.revision;
                    //% "%Ln items added so far"
                    const added = qsTrId("found_so_far", card.itemCount);
                    if (card.scanState.total <= 0)
                        return added;
                    const done = Fmt.count(card.scanState.done);
                    const total = Fmt.count(card.scanState.total);
                    //% "%1 / %2 files"
                    return [qsTrId("scan_progress").arg(done).arg(total), added].join(" · ");
                }
                color: Theme.colorTextSecondary
                font.pixelSize: Theme.typeCaptionSize
            }

            Item {
                Layout.fillWidth: true
                Layout.topMargin: Theme.space2
                Layout.preferredHeight: Math.max(Theme.progressHeight, card.scanState.total > 0 ? 0 : Theme.spinnerSize)

                ProgressLine {
                    id: progressLine

                    objectName: "scanProgressLine"
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    height: Theme.progressHeight
                    visible: card.scanState.total > 0
                    value: card.scanState.total > 0 ? card.scanState.done / card.scanState.total : 0
                    Accessible.name: progressText.text
                }

                Spinner {
                    anchors.verticalCenter: parent.verticalCenter
                    visible: card.scanState.total <= 0
                }
            }
        }
    }
}
