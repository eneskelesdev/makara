// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts
import Makara

// Short notification at the bottom center of its parent (proto.css .toast; error or success). Closes itself after
// `duration` (Theme.toastDuration, 5 s); the countdown stops while the pointer is over it and starts again when it
// leaves (docs/03-design.md, assumption 10).
// The message is a translation ID (+ %1.. arguments), not a translated text, so an open toast follows a language
// change (US-034); an optional `detail` line (e.g. a folder path, not translated) is shown below it in mono.
//     Toast { id: toast }    toast.show(QT_TRID_NOOP("subtitle_load_failed"), "error")
//                            toast.showMessage(QT_TRID_NOOP("err_folder_dup"), "error", [], "/media/ARSIV/Filmler")
Item {
    id: toast

    property string messageId: ""
    property list<string> args: []
    property string detail: ""
    readonly property string text: {
        if (toast.messageId === "")
            return "";
        // All placeholders in one pass (like QString::arg(a, b, ...)): an argument that contains "%2" (a path)
        // stays as it is and does not take the next argument's place.
        const args = toast.args;
        return qsTrId(toast.messageId).replace(/%(\d+)/g, (match, n) => {
                                                   const index = Number(n) - 1;
                                                   return index >= 0 && index < args.length ? args[index] : match;
                                               });
    }
    // error | success
    property string kind: "error"
    property int duration: Theme.toastDuration
    readonly property bool open: toast.visible
    readonly property bool countingDown: timer.running

    signal closed

    function show(messageId: string, toastKind: string) {
        toast.showMessage(messageId, toastKind, [], "");
    }

    function showMessage(messageId: string, toastKind: string, messageArgs: list<string>, detailText: string) {
        toast.messageId = messageId;
        toast.args = messageArgs;
        toast.detail = detailText;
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
    Accessible.description: toast.detail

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
                Layout.alignment: Qt.AlignTop
                name: toast.kind === "error" ? "circle-x" : "circle-check"
                color: toast.kind === "error" ? Theme.colorDanger : Theme.colorSuccess
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.maximumWidth: Theme.toastMaxWidth - 2 * Theme.space4 - Theme.iconSizeMd - Theme.space3
                spacing: Theme.space1

                AppText {
                    objectName: "toastText"
                    Layout.fillWidth: true
                    Layout.maximumWidth: Theme.toastMaxWidth - 2 * Theme.space4 - Theme.iconSizeMd - Theme.space3
                    text: toast.text
                    font.pixelSize: Theme.typeLabelSize
                    font.weight: toast.detail !== "" ? Theme.fontWeightSemibold : Theme.fontWeightRegular
                    wrapMode: Text.Wrap
                }

                AppText {
                    objectName: "toastDetail"
                    Layout.fillWidth: true
                    Layout.maximumWidth: Theme.toastMaxWidth - 2 * Theme.space4 - Theme.iconSizeMd - Theme.space3
                    visible: toast.detail !== ""
                    text: toast.detail
                    color: Theme.colorTextSecondary
                    font.family: Theme.fontFamilyMono
                    font.pixelSize: Theme.typeCaptionSize
                    wrapMode: Text.WrapAnywhere
                }
            }
        }
    }
}
