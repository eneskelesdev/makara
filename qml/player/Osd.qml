// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Makara

// Short message in the middle of the picture (proto.css .osd), gone after Theme.osdDuration; a warning is amber. A new
// message replaces the old one.
Rectangle {
    id: osd

    property alias text: label.text
    property string kind: "info"
    readonly property bool shown: timer.running

    function show(message: string, messageKind: string) {
        label.text = message;
        osd.kind = messageKind;
        timer.restart();
    }

    function hide() {
        timer.stop();
    }

    objectName: "osd"
    implicitWidth: label.implicitWidth + 2 * Theme.osdPaddingX
    implicitHeight: Theme.typeOsdLine + 2 * Theme.osdPaddingY
    radius: Theme.radiusMd
    color: Theme.colorOsdBg
    opacity: osd.shown ? 1 : 0
    visible: osd.opacity > 0
    Accessible.role: Accessible.StatusBar
    Accessible.name: label.text

    Behavior on opacity {
        NumberAnimation {
            duration: Theme.motionBase
            easing.type: Theme.easeOut
        }
    }

    AppText {
        id: label

        anchors.centerIn: parent
        color: osd.kind === "warning" ? Theme.colorAccent : Theme.colorTextPrimary
        font.pixelSize: Theme.typeOsdSize
        font.weight: Theme.fontWeightSemibold
    }

    Timer {
        id: timer

        interval: Theme.osdDuration
    }
}
