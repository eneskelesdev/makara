// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import Makara

// Playback diagnostics (T-005, Ctrl+Shift+D): what the decoder and renderer are actually doing.
Rectangle {
    id: panel

    property playbackDiagnostics diagnostics
    property string platform: ""

    //% "unknown"
    readonly property string unknownText: qsTrId("diag_unknown")
    readonly property var rows: [
        {
            //% "hwdec requested"
            label: qsTrId("diag_hwdec_requested"),
            value: panel.textOrUnknown(panel.diagnostics.hwdecRequested)
        },
        {
            //% "hwdec active"
            label: qsTrId("diag_hwdec_current"),
            value: panel.textOrUnknown(panel.diagnostics.hwdecCurrent)
        },
        {
            //% "Interop"
            label: qsTrId("diag_interop"),
            value: panel.textOrUnknown(panel.diagnostics.hwdecInterop)
        },
        {
            //% "GL renderer"
            label: qsTrId("diag_gl_renderer"),
            value: panel.textOrUnknown(panel.diagnostics.glRenderer)
        },
        {
            //% "GL vendor"
            label: qsTrId("diag_gl_vendor"),
            value: panel.textOrUnknown(panel.diagnostics.glVendor)
        },
        {
            //% "Video codec"
            label: qsTrId("diag_codec"),
            value: panel.textOrUnknown(panel.diagnostics.videoCodec)
        },
        {
            //% "Resolution"
            label: qsTrId("diag_resolution"),
            //% "%1 × %2"
            value: panel.diagnostics.width > 0 ? qsTrId("diag_resolution_value").arg(panel.diagnostics.width).arg(
                                                     panel.diagnostics.height) : panel.unknownText
        },
        {
            //% "Frame rate"
            label: qsTrId("diag_fps"),
            value: panel.diagnostics.fps > 0 ? panel.fmt(() => Fmt.decimal(panel.diagnostics.fps, 2)) :
                                               panel.unknownText
        },
        {
            //% "Dropped frames (output / decoder)"
            label: qsTrId("diag_dropped"),
            value: panel.fmt(() => Fmt.count(panel.diagnostics.droppedFrames) + " / " + Fmt.count(
                                 panel.diagnostics.decoderDroppedFrames))
        },
        {
            //% "First frame"
            label: qsTrId("diag_first_frame"),
            //% "%1 ms"
            value: panel.diagnostics.firstFrameMs >= 0 ? qsTrId("diag_ms_value").arg(panel.fmt(() => Fmt.count(
                                                                                                   panel.diagnostics.firstFrameMs))) :
                                                         panel.unknownText
        },
        {
            //% "QPA platform"
            label: qsTrId("diag_platform"),
            value: panel.textOrUnknown(panel.platform)
        }
    ]

    function textOrUnknown(value: string): string {
        return value !== "" ? value : panel.unknownText;
    }

    // Fmt results follow the language through the revision dependency (see Fmt.h).
    function fmt(format: var): string {
        Fmt.revision;
        return format();
    }

    implicitWidth: Theme.diagnosticsPanelWidth
    implicitHeight: content.implicitHeight + 2 * Theme.space4
    radius: Theme.radiusMd
    color: Theme.colorOsdBg

    Accessible.role: Accessible.Pane
    Accessible.name: title.text

    Column {
        id: content

        anchors.fill: parent
        anchors.margins: Theme.space4
        spacing: Theme.space2

        Text {
            id: title

            width: parent.width
            //% "Diagnostics"
            text: qsTrId("diag_title")
            color: Theme.colorTextPrimary
            font.family: Theme.fontFamilyUi
            font.pixelSize: Theme.typeH3Size
            font.weight: Theme.fontWeightSemibold
            elide: Text.ElideRight
        }

        Repeater {
            model: panel.rows

            delegate: Row {
                id: row

                required property var modelData
                required property int index

                objectName: "diagRow" + row.index
                width: content.width
                spacing: Theme.space3

                Text {
                    width: Theme.diagnosticsLabelWidth
                    text: row.modelData.label
                    color: Theme.colorTextSecondary
                    font.family: Theme.fontFamilyUi
                    font.pixelSize: Theme.typeCaptionSize
                    lineHeight: Theme.typeCaptionLine
                    lineHeightMode: Text.FixedHeight
                    wrapMode: Text.Wrap
                }

                Text {
                    objectName: "value"
                    width: row.width - Theme.diagnosticsLabelWidth - row.spacing
                    text: row.modelData.value
                    color: Theme.colorTextPrimary
                    font.family: Theme.fontFamilyMono
                    font.pixelSize: Theme.typeCaptionSize
                    lineHeight: Theme.typeCaptionLine
                    lineHeightMode: Text.FixedHeight
                    wrapMode: Text.WrapAnywhere
                }
            }
        }

        Text {
            width: parent.width
            //% "Ctrl+Shift+D hides this panel"
            text: qsTrId("diag_hint")
            color: Theme.colorTextTertiary
            font.family: Theme.fontFamilyUi
            font.pixelSize: Theme.typeCaptionSize
            elide: Text.ElideRight
        }
    }
}
