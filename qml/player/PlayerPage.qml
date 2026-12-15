// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import Makara

// Spike player page (T-005, s06-player): video, play/pause, seek bar, elapsed/total time, full screen, diagnostics
// panel and the "can't be played" view. T-023 turns it into the full player (overlay, all shortcuts, OSD).
FocusScope {
    id: page

    // Video file to play (absolute path).
    property string filePath: ""
    // Start position in seconds ("Resume").
    property real startPosition: 0
    // false: no VideoSurface (QML tests set `engine` to a FakePlayerEngine instead).
    property bool useVideoSurface: true
    // The VideoSurface's engine once its render context exists (MpvQt `ready`): a file loaded earlier would play
    // without video (vo=libmpv has no render context yet).
    property PlayerEngine engine: surfaceLoader.surfaceReady ? (surfaceLoader.item as VideoSurface).engine : null
    property bool fullScreen: false
    // Spike: the diagnostics panel starts open (T-023: closed).
    property bool diagnosticsVisible: true
    readonly property alias model: pageModel

    signal backRequested
    signal fullScreenToggleRequested
    signal exitFullScreenRequested

    focus: true
    Accessible.role: Accessible.Pane
    //% "Video player"
    Accessible.name: qsTrId("player_label")

    // Hand the engine to C++ observers (--diag-run) before the model loads the file (it loads queued).
    onEngineChanged: {
        if (page.engine)
        Launch.attachPlayer(page.engine);
    }

    PlayerPageModel {
        id: pageModel

        engine: page.engine
        filePath: page.filePath
        startPosition: page.startPosition
    }

    Rectangle {
        anchors.fill: parent
        color: Theme.colorBgPlayer
    }

    Loader {
        id: surfaceLoader

        property bool surfaceReady: false

        anchors.fill: parent
        active: page.useVideoSurface
        sourceComponent: Component {
            VideoSurface {
                onReady: surfaceLoader.surfaceReady = true
            }
        }
    }

    MouseArea {
        objectName: "videoArea"
        anchors.fill: parent
        onDoubleClicked: page.fullScreenToggleRequested()
    }

    // ---------------------------------------------------------------- bottom bar
    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: bottomBar.height + Theme.playerBarScrimHeight
        gradient: Theme.scrimPlayerBottom
        visible: !pageModel.failed
    }

    Column {
        id: bottomBar

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.leftMargin: Theme.space6
        anchors.rightMargin: Theme.space6
        anchors.bottomMargin: Theme.space4
        spacing: Theme.space2
        visible: !pageModel.failed

        Item {
            id: seekBar

            readonly property real progress: pageModel.duration > 0 ? Math.min(1, pageModel.position
                                                                               / pageModel.duration) : 0

            objectName: "seekBar"
            width: parent.width
            height: Theme.seekBarHeight
            activeFocusOnTab: true
            Accessible.role: Accessible.Slider
            //% "Playback position"
            Accessible.name: qsTrId("seek")
            Keys.onLeftPressed: pageModel.seekBy(-5)
            Keys.onRightPressed: pageModel.seekBy(5)

            Rectangle {
                id: track

                anchors.verticalCenter: parent.verticalCenter
                width: parent.width
                height: Theme.seekTrackHeight
                radius: height / 2
                color: Theme.colorSeekTrack

                Rectangle {
                    width: track.width * seekBar.progress
                    height: parent.height
                    radius: parent.radius
                    color: Theme.colorAccent
                }
            }

            Rectangle {
                x: track.width * seekBar.progress - width / 2
                anchors.verticalCenter: parent.verticalCenter
                width: Theme.seekKnobSize
                height: Theme.seekKnobSize
                radius: width / 2
                color: Theme.colorAccent
                border.width: seekBar.activeFocus ? Theme.focusRingWidth : 0
                border.color: Theme.colorTextPrimary
                visible: pageModel.loaded
            }

            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: mouse => pageModel.seekToFraction(mouse.x / width)
            }
        }

        Row {
            width: parent.width
            spacing: Theme.space3

            PlayerButton {
                id: playButton

                objectName: "playButton"
                text: {
                    //% "Play"
                    const playText = qsTrId("play");
                    //% "Pause"
                    const pauseText = qsTrId("pause");
                    return pageModel.paused ? playText : pauseText;
                }
                onClicked: pageModel.togglePause()
            }

            Text {
                id: timeText

                objectName: "timeText"
                anchors.verticalCenter: parent.verticalCenter
                text: {
                    Fmt.revision;
                    return Fmt.clock(pageModel.position) + " / " + Fmt.clock(pageModel.duration);
                }
                color: Theme.colorTextPrimary
                font.family: Theme.fontFamilyUi
                font.pixelSize: Theme.typeLabelSize
                font.features: {
                    "tnum": 1
                }
            }

            Item {
                width: parent.width - playButton.width - timeText.width - fullScreenButton.width - 3 * parent.spacing
                height: 0
            }

            PlayerButton {
                id: fullScreenButton

                objectName: "fullScreenButton"
                //% "Full screen"
                text: qsTrId("fullscreen")
                onClicked: page.fullScreenToggleRequested()
            }
        }
    }

    DiagnosticsPanel {
        objectName: "diagnosticsPanel"
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.margins: Theme.space6
        visible: page.diagnosticsVisible
        diagnostics: pageModel.diagnostics
        platform: pageModel.platform
    }

    // ---------------------------------------------------------------- can't be played (US-010)
    Rectangle {
        id: errorView

        objectName: "errorView"
        anchors.fill: parent
        color: Theme.colorBgPlayer
        visible: pageModel.failed

        onVisibleChanged: {
            if (visible)
            backButton.forceActiveFocus();
        }

        Column {
            anchors.centerIn: parent
            width: Math.min(parent.width - 2 * Theme.space8, Theme.dialogWidthLg)
            spacing: Theme.space3

            Text {
                objectName: "errorTitle"
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                //% "This file can’t be played"
                text: qsTrId("err_unplayable")
                color: Theme.colorTextPrimary
                font.family: Theme.fontFamilyUi
                font.pixelSize: Theme.typeH2Size
                font.weight: Theme.fontWeightBold
                wrapMode: Text.Wrap
            }

            Text {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                //% "The file may be damaged or its format isn’t supported."
                text: qsTrId("err_unplayable_text")
                color: Theme.colorTextSecondary
                font.family: Theme.fontFamilyUi
                font.pixelSize: Theme.typeBodySize
                wrapMode: Text.Wrap
            }

            Text {
                objectName: "errorPath"
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                text: page.filePath
                color: Theme.colorTextTertiary
                font.family: Theme.fontFamilyMono
                font.pixelSize: Theme.typeCaptionSize
                wrapMode: Text.WrapAnywhere
            }

            Item {
                width: parent.width
                height: Theme.space3
            }

            PlayerButton {
                id: backButton

                objectName: "backButton"
                anchors.horizontalCenter: parent.horizontalCenter
                //% "Back"
                text: qsTrId("back")
                onClicked: page.backRequested()
            }
        }
    }

    // ---------------------------------------------------------------- keyboard (T-023 adds the full table)
    Shortcut {
        sequence: "Space"
        enabled: !pageModel.failed
        onActivated: pageModel.togglePause()
    }

    Shortcut {
        sequence: "F"
        onActivated: page.fullScreenToggleRequested()
    }

    Shortcut {
        sequence: "Esc"
        enabled: page.fullScreen
        onActivated: page.exitFullScreenRequested()
    }

    Shortcut {
        sequence: "Ctrl+Shift+D"
        onActivated: page.diagnosticsVisible = !page.diagnosticsVisible
    }
}
