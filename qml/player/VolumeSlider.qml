// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Makara

// Volume track next to the speaker button (proto.css .v-track): click or drag; the keys are the player's Up / Down.
Item {
    id: slider

    objectName: "volumeSlider"
    implicitWidth: Theme.playerVolumeWidth
    implicitHeight: Theme.playerIconButtonSize
    Accessible.role: Accessible.Slider
    //% "Volume"
    Accessible.name: qsTrId("volume")
    Accessible.description: {
        Fmt.revision;
        return Fmt.count(Player.volume);
    }

    Rectangle {
        anchors.verticalCenter: parent.verticalCenter
        width: parent.width
        height: Theme.seekTrackHeight
        radius: height / 2
        color: Theme.colorSeekTrack

        Rectangle {
            objectName: "volumeFill"
            width: Player.muted ? 0 : parent.width * Player.volume / 100
            height: parent.height
            radius: parent.radius
            color: Theme.colorTextPrimary
        }
    }

    MouseArea {
        function apply(x: real) {
            Player.setVolume(Math.round(100 * x / width));
        }

        anchors.fill: parent
        cursorShape: Qt.PointingHandCursor
        onPressed: mouse => apply(mouse.x)
        onPositionChanged: mouse => apply(mouse.x)
    }
}
