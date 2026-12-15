// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Makara

// "How far along" under the buttons of a detail page (proto.css .hero-progress): a progress bar and a text ("52 min
// left"). Position and duration in seconds.
Row {
    id: progress

    property real position: 0
    property real duration: 0
    // Text before the remaining time ("S2 E5"); "" = none.
    property string label: ""
    property int barWidth: Theme.detailProgressWidth
    readonly property string text: {
        Fmt.revision;
        const minutes = Math.ceil(Math.max(0, progress.duration - progress.position) / 60);
        //% "%1 min left"
        const left = qsTrId("min_left").arg(Fmt.count(minutes));
        return progress.label === "" ? left : [progress.label, left].join(
                                           " · "); // i18n-allow: separator, same in TR and EN
    }

    spacing: Theme.detailProgressGap
    visible: progress.position > 0 && progress.duration > 0

    ProgressLine {
        objectName: "detailProgress"
        anchors.verticalCenter: parent.verticalCenter
        width: progress.barWidth
        value: progress.duration > 0 ? progress.position / progress.duration : 0
        Accessible.name: progress.text
    }

    AppText {
        objectName: "detailProgressText"
        text: progress.text
        color: Theme.colorTextSecondary
        font.pixelSize: Theme.typeCaptionSize
        lineHeight: Theme.typeCaptionLine
        lineHeightMode: Text.FixedHeight
    }
}
