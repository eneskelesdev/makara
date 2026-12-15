// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Makara

// Subtitle delay (US-014; proto.css .stepper): − / + by 100 ms, a typed value in seconds, reset. Disabled while no
// subtitle is shown.
Item {
    id: control

    readonly property bool available: Player.subtitleTrack !== 0
    // The input field has the focus: the player's letter keys must not fire.
    readonly property bool typing: input.activeFocus

    implicitHeight: box.height + help.height + Theme.space2 + head.height + Theme.playerControlGap

    Item {
        id: head

        width: parent.width
        height: Theme.typeCaptionLine

        AppText {
            anchors.left: parent.left
            anchors.leftMargin: Theme.space1
            //% "Subtitle delay"
            text: qsTrId("sub_delay")
            color: Theme.colorTextTertiary
            font.pixelSize: Theme.typeCaptionSize
        }

        AppText {
            anchors.right: parent.right
            anchors.rightMargin: Theme.space1
            text: "Z / X · Shift+Z" // i18n-allow: key names
            color: Theme.colorTextTertiary
            font.pixelSize: Theme.typeCaptionSize
        }
    }

    Rectangle {
        id: box

        anchors.top: head.bottom
        anchors.topMargin: Theme.playerControlGap
        width: parent.width
        height: Theme.controlHeightSm + 2 * Theme.space2
        radius: Theme.space2
        color: Theme.colorHoverOverlay

        Row {
            anchors.left: parent.left
            anchors.leftMargin: Theme.space2
            anchors.verticalCenter: parent.verticalCenter
            spacing: Theme.space2

            IconButton {
                objectName: "delayMinus"
                iconName: "minus"
                //% "100 ms earlier"
                text: qsTrId("delay_minus")
                ghost: true
                size: Theme.controlHeightSm
                iconSize: Theme.iconSizeSm
                enabled: control.available
                onClicked: Player.subDelayStep(-1)
            }

            AppTextField {
                id: input

                function reset() {
                    input.text = Qt.binding(() => {
                                                Fmt.revision;
                                                return Fmt.signedTenths(Player.subDelay);
                                            });
                }

                objectName: "delayInput"
                implicitWidth: Theme.delayInputWidth
                implicitHeight: Theme.controlHeightSm
                horizontalAlignment: TextInput.AlignHCenter
                enabled: control.available
                //% "Subtitle delay, seconds"
                Accessible.name: qsTrId("sub_delay_sec")
                Component.onCompleted: input.reset()
                // Enter or leaving the field applies the value; anything that is no number falls back to the old one.
                onEditingFinished: {
                    if (input.text !== Fmt.signedTenths(Player.subDelay))
                        Player.setSubDelayText(input.text);
                    input.reset();
                }
            }

            AppText {
                anchors.verticalCenter: parent.verticalCenter
                //% "s"
                text: qsTrId("sec_short")
                color: Theme.colorTextTertiary
                font.pixelSize: Theme.typeLabelSize
            }

            IconButton {
                objectName: "delayPlus"
                iconName: "plus"
                //% "100 ms later"
                text: qsTrId("delay_plus")
                ghost: true
                size: Theme.controlHeightSm
                iconSize: Theme.iconSizeSm
                enabled: control.available
                onClicked: Player.subDelayStep(1)
            }
        }

        AppButton {
            objectName: "delayReset"
            anchors.right: parent.right
            anchors.rightMargin: Theme.space2
            anchors.verticalCenter: parent.verticalCenter
            variant: "ghost"
            size: "sm"
            iconName: "rotate-ccw"
            //% "Reset"
            text: qsTrId("reset")
            enabled: control.available
            onClicked: Player.resetSubDelay()
        }
    }

    AppText {
        id: help

        anchors.top: box.bottom
        anchors.topMargin: Theme.space2
        width: parent.width
        leftPadding: Theme.space1
        //% "A positive value shows subtitles later. Range −60 to +60 s."
        text: qsTrId("delay_help")
        color: Theme.colorTextTertiary
        font.pixelSize: Theme.typeCaptionSize
        wrapMode: Text.Wrap
    }
}
