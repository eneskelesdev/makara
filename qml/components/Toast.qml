// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts
import Makara

// Short notification at the bottom center of its parent (proto.css .toast; error or success). Closes itself after
// `duration` (Theme.toastDuration, 5 s); the countdown stops while the pointer is over it and starts again when it
// leaves (docs/03-design.md, assumption 10).
//     Toast { id: toast }    toast.show(qsTrId("subtitle_load_failed"), "error")
Item {
    id: toast

    property string text: ""
    // error | success
    property string kind: "error"
    property int duration: Theme.toastDuration
    readonly property bool open: toast.visible
    readonly property bool countingDown: timer.running

    signal closed

    function show(message: string, toastKind: string) {
        toast.text = message;
        if (toastKind !== "")
            toast.kind = toastKind;
        toast.visible = true;
        // A new message restarts the countdown, unless the pointer already rests on the toast: then it starts
        // when the pointer leaves (the `running` binding).
        if (hover.hovered)
            timer.stop();
        else
            timer.restart();
    }

    function close() {
        if (!toast.visible)
            return;
        timer.stop();
        toast.visible = false;
        toast.closed();
    }

    anchors.horizontalCenter: parent ? parent.horizontalCenter : undefined
    anchors.bottom: parent ? parent.bottom : undefined
    anchors.bottomMargin: Theme.toastBottomOffset
    width: card.width
    height: card.height
    visible: false
    z: 10
    Accessible.role: Accessible.AlertMessage
    Accessible.name: toast.text

    HoverHandler {
        id: hover
    }

    Timer {
        id: timer

        interval: toast.duration
        running: toast.visible && !hover.hovered
        onTriggered: toast.close()
    }

    ElevationShadow {
        anchors.fill: card
        source: card
    }

    Rectangle {
        id: card

        width: Math.min(Theme.toastMaxWidth, layout.implicitWidth + 2 * Theme.space4)
        height: layout.implicitHeight + 2 * Theme.space3
        radius: Theme.radiusMd
        color: Theme.colorBgSurface2
        border.width: Theme.borderWidth
        border.color: toast.kind === "error" ? Theme.colorToastErrorBorder : Theme.colorBorder

        RowLayout {
            id: layout

            anchors.fill: parent
            anchors.leftMargin: Theme.space4
            anchors.rightMargin: Theme.space4
            anchors.topMargin: Theme.space3
            anchors.bottomMargin: Theme.space3
            spacing: Theme.space3

            AppIcon {
                name: toast.kind === "error" ? "circle-x" : "circle-check"
                color: toast.kind === "error" ? Theme.colorDanger : Theme.colorSuccess
            }

            AppText {
                Layout.fillWidth: true
                Layout.maximumWidth: Theme.toastMaxWidth - 2 * Theme.space4 - Theme.iconSizeMd - Theme.space3
                text: toast.text
                font.pixelSize: Theme.typeLabelSize
                wrapMode: Text.Wrap
            }
        }
    }
}
