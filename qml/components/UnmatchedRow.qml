// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts
import Makara

// One file of the Unmatched page (proto.css .list .row; s07-unmatched): icon tile, file name (mono) over its folder,
// why it has no match, "Play" / "Resume (12:40)" and "Match". A file on a disk that is not connected is dimmed, has
// the "Not connected" badge and cannot be played. Rows form one card: `first` / `last` round its corners.
// Keyboard: only the `current` row's buttons are Tab stops; the list moves between rows.
Rectangle {
    id: row

    property string fileName: ""
    property string folderPath: ""
    // "unparsed" | "noresult" | "ambiguous"; "" = no badge (extras).
    property string reason: ""
    property bool isEpisode: false
    // Seconds; 0 = play from the beginning.
    property real savedPosition: 0
    property bool available: true
    property bool first: false
    property bool last: false
    property bool current: false
    readonly property alias playButton: playButton
    readonly property alias matchButton: matchButton
    readonly property string reasonText: {
        switch (row.reason) {
        case "unparsed":
            //% "Couldn’t parse name"
            return qsTrId("reason_unparsed");
        case "ambiguous":
            //% "Several candidates"
            return qsTrId("reason_ambiguous");
        case "noresult":
            //% "Not found on TMDB"
            return qsTrId("reason_noresult");
        default:
            return "";
        }
    }

    signal playClicked
    signal matchClicked

    implicitHeight: layout.implicitHeight + 2 * Theme.unmatchedRowPadding
    // The card's border: the surface inside leaves it free.
    color: Theme.colorBorder
    topLeftRadius: row.first ? Theme.radiusMd : 0
    topRightRadius: row.topLeftRadius
    bottomLeftRadius: row.last ? Theme.radiusMd : 0
    bottomRightRadius: row.bottomLeftRadius
    Accessible.role: Accessible.ListItem
    Accessible.name: {
        const parts = [row.fileName, row.folderPath, row.reasonText];
        if (!row.available) {
            //% "Not connected"
            parts.push(qsTrId("not_connected"));
        }
        return parts.filter(part => part !== "").join(", "); // i18n-allow: list separator, the same in TR and EN
    }

    Rectangle {
        anchors.fill: parent
        anchors.margins: Theme.borderWidth
        anchors.bottomMargin: row.last ? Theme.borderWidth : 0
        topLeftRadius: row.topLeftRadius
        topRightRadius: row.topLeftRadius
        bottomLeftRadius: row.bottomLeftRadius
        bottomRightRadius: row.bottomLeftRadius
        color: hover.hovered ? Theme.colorListRowHover : Theme.colorBgSurface
    }

    HoverHandler {
        id: hover
    }

    RowLayout {
        id: layout

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.leftMargin: Theme.space4
        anchors.rightMargin: Theme.space4
        spacing: Theme.space4

        Rectangle {
            Layout.preferredWidth: Theme.listRowIconSize
            Layout.preferredHeight: Theme.listRowIconSize
            radius: Theme.radiusSm
            color: Theme.colorBgSurface3
            opacity: row.available ? 1 : Theme.gridOfflineTextOpacity

            AppIcon {
                anchors.centerIn: parent
                name: row.isEpisode ? "tv" : "film"
                size: Theme.iconSizeMd
                color: Theme.colorTextSecondary
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            opacity: row.available ? 1 : Theme.gridOfflineTextOpacity

            AppText {
                objectName: "unmatchedFileName"
                Layout.fillWidth: true
                text: row.fileName
                textFormat: Text.PlainText
                font.family: Theme.fontFamilyMono
                font.pixelSize: Theme.typeLabelSize
                font.weight: Theme.fontWeightSemibold
                lineHeight: Theme.typeLabelLine
                lineHeightMode: Text.FixedHeight
            }

            AppText {
                objectName: "unmatchedFolder"
                Layout.fillWidth: true
                text: row.folderPath
                textFormat: Text.PlainText
                color: Theme.colorTextTertiary
                font.pixelSize: Theme.typeCaptionSize
                lineHeight: Theme.typeCaptionLine
                lineHeightMode: Text.FixedHeight
            }
        }

        OfflineBadge {
            visible: !row.available
        }

        Badge {
            objectName: "reasonBadge"
            visible: row.reason !== ""
            variant: row.reason === "unparsed" ? "neutral" : "accent"
            text: row.reasonText
        }

        Row {
            spacing: Theme.space2

            AppButton {
                id: playButton

                objectName: "unmatchedPlay"
                variant: "ghost"
                size: "sm"
                iconName: "play"
                enabled: row.available
                focusPolicy: row.current ? Qt.TabFocus : Qt.NoFocus
                text: {
                    Fmt.revision;
                    if (row.savedPosition > 0) {
                        //% "Resume (%1)"
                        return qsTrId("resume_at").arg(Fmt.clock(row.savedPosition));
                    }
                    //% "Play"
                    return qsTrId("play");
                }
                Accessible.description: row.fileName
                onClicked: row.playClicked()
            }

            AppButton {
                id: matchButton

                objectName: "unmatchedMatch"
                variant: "secondary"
                size: "sm"
                iconName: "link"
                focusPolicy: row.current ? Qt.TabFocus : Qt.NoFocus
                //% "Match"
                text: qsTrId("match")
                Accessible.description: row.fileName
                onClicked: row.matchClicked()
            }
        }
    }
}
