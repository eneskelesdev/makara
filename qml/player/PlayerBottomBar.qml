// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts
import Makara

// Progress bar and controls over a scrim (proto.css .p-bottom, .controls). The buttons' names carry their key.
Item {
    id: bar

    property bool tracksOpen: false
    readonly property bool hovered: hover.hovered
    readonly property bool dragging: seekBar.dragging
    readonly property alias speedMenu: speedMenu

    signal tracksToggled
    signal fullScreenToggleRequested

    function named(label: string, shortcut: string): string {
        //% "%1 (%2)"
        return qsTrId("with_shortcut").arg(label).arg(shortcut);
    }

    implicitHeight: content.height + Theme.space4 + Theme.playerBarScrimHeight

    Rectangle {
        anchors.fill: parent
        gradient: Theme.scrimPlayerBottom
    }

    Item {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: content.height + 2 * Theme.space4

        // On the parent of the controls: a hovered button would hide the hover from a sibling below it.
        HoverHandler {
            id: hover
        }

        Column {
            id: content

            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.leftMargin: Theme.playerSidePadding
            anchors.rightMargin: Theme.playerSidePadding
            anchors.bottomMargin: Theme.space4
            spacing: Theme.playerControlGap

            SeekBar {
                id: seekBar

                width: parent.width
                position: Player.position
                duration: Player.duration
                abA: Player.abA
                abB: Player.abB
                onSeekRequested: fraction => Player.seekToFraction(fraction)
            }

            RowLayout {
                id: controls

                width: parent.width
                spacing: Theme.playerControlGap

                PlayerIconButton {
                    objectName: "playButton"
                    //% "Play"
                    readonly property string playLabel: qsTrId("play")
                    //% "Pause"
                    readonly property string pauseLabel: qsTrId("pause")
                    iconName: Player.paused ? "play" : "pause"
                    iconSize: Theme.playerPlayIconSize
                    text: bar.named(Player.paused ? playLabel : pauseLabel, "Space")
                    onClicked: Player.togglePause()
                }

                PlayerIconButton {
                    objectName: "muteButton"
                    //% "Mute"
                    readonly property string muteLabel: qsTrId("mute")
                    //% "Unmute"
                    readonly property string unmuteLabel: qsTrId("unmute")
                    iconName: Player.muted ? "volume-x" : "volume-2"
                    text: bar.named(Player.muted ? unmuteLabel : muteLabel, "M")
                    onClicked: Player.toggleMute()
                }

                VolumeSlider {
                    visible: controls.width >= Theme.playerVolumeMinRoom
                }

                AppText {
                    objectName: "timeText"
                    Layout.leftMargin: Theme.space2
                    text: {
                        Fmt.revision;
                        return Fmt.clockPair(Player.position, Player.duration);
                    }
                    font.pixelSize: Theme.typeLabelSize
                    font.features: {
                        "tnum": 1
                    }
                }

                Item {
                    Layout.fillWidth: true
                }

                PlayerIconButton {
                    objectName: "abButton"
                    //% "A-B repeat"
                    readonly property string label: qsTrId("ab_loop")
                    iconName: "repeat"
                    highlighted: Player.abChipText !== ""
                    text: bar.named(label, "L")
                    onClicked: Player.abPress()
                }

                PlayerIconButton {
                    objectName: "tracksButton"
                    //% "Subtitles & audio"
                    readonly property string label: qsTrId("subs_audio")
                    iconName: "captions"
                    highlighted: bar.tracksOpen
                    text: bar.named(label, "S / A")
                    onClicked: bar.tracksToggled()
                }

                AppButton {
                    id: speedButton

                    objectName: "speedButton"
                    //% "Speed"
                    readonly property string label: qsTrId("speed")
                    implicitHeight: Theme.playerIconButtonSize
                    variant: "ghost"
                    iconName: "gauge"
                    horizontalPadding: Theme.space3
                    text: {
                        Fmt.revision;
                        return Fmt.speed(Player.speed);
                    }
                    Accessible.name: [speedButton.label, speedButton.text].join(" ") // i18n-allow: word separator
                    onClicked: speedMenu.visible ? speedMenu.close() : speedMenu.open()

                    AppToolTip {
                        above: true
                        text: bar.named(speedButton.label, "[ / ]")
                        visible: !speedMenu.visible && (speedButton.hovered || speedButton.visualFocus)
                    }

                    SpeedMenu {
                        id: speedMenu
                    }
                }

                PlayerIconButton {
                    objectName: "fullScreenButton"
                    //% "Full screen"
                    readonly property string label: qsTrId("fullscreen")
                    iconName: "maximize"
                    text: bar.named(label, "F")
                    onClicked: bar.fullScreenToggleRequested()
                }
            }
        }
    }

    component PlayerIconButton: IconButton {
        ghost: true
        size: Theme.playerIconButtonSize
        iconSize: Theme.playerIconSize
        toolTipAbove: true
    }
}
