// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import Makara

// Progress bar of the player (proto.css .seek): click or drag jumps, the time under the pointer is shown while
// hovering, A-B points (US-012) are marked in the info color. Left / Right are the player's own keys.
Item {
    id: bar

    property real position: 0
    property real duration: 0
    // A-B points in seconds, -1 = not set.
    property real abA: -1
    property real abB: -1
    readonly property bool dragging: mouseArea.pressed
    // The knob stays where the user put it until the engine reports the new position.
    property real heldFraction: -1
    readonly property real fraction: bar.heldFraction >= 0 ? bar.heldFraction : bar.duration > 0 ? Math.min(1,
                                                                                                            bar.position
                                                                                                            / bar.duration) :
                                                                                                   0
    readonly property real hoverFraction: bar.width > 0 ? Math.max(0, Math.min(1, mouseArea.mouseX / bar.width)) : 0

    signal seekRequested(real fraction)

    function pointOf(seconds: real): real {
        return bar.duration > 0 ? track.width * Math.max(0, Math.min(1, seconds / bar.duration)) : 0;
    }

    objectName: "seekBar"
    implicitHeight: Theme.seekBarHeight
    activeFocusOnTab: true
    Accessible.role: Accessible.Slider
    //% "Playback position"
    Accessible.name: qsTrId("seek")
    Accessible.description: Fmt.clock(bar.position)
    onPositionChanged: {
        if (!bar.dragging)
        bar.heldFraction = -1;
    }

    Rectangle {
        id: track

        objectName: "seekTrack"
        anchors.verticalCenter: parent.verticalCenter
        width: parent.width
        height: mouseArea.containsMouse || bar.dragging ? Theme.seekTrackHoverHeight : Theme.seekTrackHeight
        radius: height / 2
        color: Theme.colorSeekTrack

        Behavior on height {
            NumberAnimation {
                duration: Theme.motionFast
            }
        }

        Rectangle {
            width: track.width * bar.fraction
            height: parent.height
            radius: parent.radius
            color: Theme.colorAccent
        }

        Rectangle {
            objectName: "abRange"
            visible: bar.abB >= 0
            x: bar.pointOf(bar.abA)
            y: -Theme.abRangeOverhang
            width: bar.pointOf(bar.abB) - x
            height: parent.height + 2 * Theme.abRangeOverhang
            color: Theme.colorAbRange
        }
    }

    AbMark {
        objectName: "abMarkA"
        seconds: bar.abA
        letter: "A"
    }

    AbMark {
        objectName: "abMarkB"
        seconds: bar.abB
        letter: "B"
    }

    Rectangle {
        objectName: "seekKnob"
        x: track.width * bar.fraction - width / 2
        anchors.verticalCenter: parent.verticalCenter
        width: Theme.seekKnobSize
        height: Theme.seekKnobSize
        radius: width / 2
        color: Theme.colorAccent

        FocusRing {
            radius: parent.radius
            shown: bar.activeFocus
        }
    }

    Rectangle {
        objectName: "seekTip"
        visible: bar.duration > 0 && (mouseArea.containsMouse || bar.dragging)
        x: Math.max(0, Math.min(bar.width - width, bar.width * bar.hoverFraction - width / 2))
        y: bar.height - Theme.seekTipGap - height
        width: tipText.implicitWidth + 2 * Theme.space2
        height: Theme.typeCaptionLine + Theme.space1
        radius: Theme.radiusXs
        color: Theme.colorOsdBg

        AppText {
            id: tipText

            objectName: "seekTipText"
            anchors.centerIn: parent
            text: Fmt.clock(bar.hoverFraction * bar.duration)
            font.pixelSize: Theme.typeCaptionSize
            font.features: {
                "tnum": 1
            }
        }
    }

    MouseArea {
        id: mouseArea

        property real sentFraction: -1

        function fractionAt(x: real): real {
            return Math.max(0, Math.min(1, x / bar.width));
        }

        function send() {
            if (mouseArea.sentFraction === bar.heldFraction)
                return;
            mouseArea.sentFraction = bar.heldFraction;
            bar.seekRequested(bar.heldFraction);
        }

        anchors.fill: parent
        hoverEnabled: true
        enabled: bar.duration > 0
        cursorShape: Qt.PointingHandCursor
        // The event's own x: mouseX is updated after these handlers.
        onPressed: mouse => {
            mouseArea.sentFraction = -1;
            bar.heldFraction = mouseArea.fractionAt(mouse.x);
            mouseArea.send();
        }
        onPositionChanged: mouse => {
            if (mouseArea.pressed)
            bar.heldFraction = mouseArea.fractionAt(mouse.x);
        }
        onReleased: mouseArea.send()
        onCanceled: bar.heldFraction = -1
    }

    Timer {
        interval: Theme.seekPreviewInterval
        repeat: true
        running: bar.dragging
        onTriggered: mouseArea.send()
    }

    component AbMark: Rectangle {
        id: mark

        property real seconds: -1
        property string letter: ""

        visible: mark.seconds >= 0
        x: bar.pointOf(mark.seconds) - width / 2
        y: bar.height - Theme.abMarkGap - height
        width: markText.implicitWidth + 2 * Theme.space1
        height: Theme.typeBadgeLine
        radius: Theme.abMarkRadius
        color: Theme.colorInfo

        AppText {
            id: markText

            anchors.centerIn: parent
            text: mark.letter
            color: Theme.colorTextOnInfo
            font.pixelSize: Theme.typeBadgeSize
            font.weight: Theme.fontWeightBold
        }
    }
}
