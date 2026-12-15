// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts
import Makara

// Top bar status pill for work in the background (proto.css .status-pill): spinner, text and, when `total` is known, a
// small progress track. Without enough room (`availableWidth`) the track goes first, then the text ends in "…" (tool
// tip, Accessible.name).
Rectangle {
    id: pill

    property string text: ""
    // Shown instead when `text` does not fit (e.g. the numbers alone); Accessible.name stays the full text.
    property string shortText: ""
    property int done: 0
    property int total: 0
    // Room the pill may take (top bar); it drops the progress track first, then shows `shortText` or elides the text.
    property real availableWidth: Theme.statusPillMaxWidth
    readonly property bool counting: pill.total > 0
    readonly property real room: Math.min(pill.availableWidth, Theme.statusPillMaxWidth)
    readonly property real textWidth: 2 * Theme.statusPillPadding + Theme.spinnerSize + Theme.space2 + Math.ceil(
                                          fullText.implicitWidth)
    readonly property real fullWidth: pill.textWidth + (pill.counting ? Theme.space2 + Theme.statusPillBarWidth : 0)
    readonly property bool barShown: pill.counting && pill.fullWidth <= pill.room
    readonly property bool shortened: pill.shortText !== "" && pill.textWidth > pill.room
    readonly property alias label: label

    width: pill.shortened ? Math.min(pill.room, pill.textWidth - Math.ceil(fullText.implicitWidth) + Math.ceil(
                                         label.implicitWidth)) : Math.min(pill.room, pill.barShown ? pill.fullWidth :
                                                                                                     pill.textWidth)

    implicitHeight: Theme.statusPillHeight
    radius: pill.height / 2
    color: Theme.colorBgSurface2
    Accessible.role: Accessible.Indicator
    Accessible.name: pill.text

    // Measures the full text (TextMetrics is a few pixels off what Text needs).
    AppText {
        id: fullText

        visible: false
        font: label.font
        text: pill.text
    }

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
            text: pill.shortened ? pill.shortText : pill.text
            color: Theme.colorTextSecondary
            font.pixelSize: Theme.typeCaptionSize
        }

        ProgressLine {
            objectName: "statusPillBar"
            Layout.preferredWidth: Theme.statusPillBarWidth
            Layout.preferredHeight: Theme.progressHeight
            visible: pill.barShown
            color: Theme.colorBgSurface3
            value: pill.counting ? pill.done / pill.total : 0
        }
    }
}
