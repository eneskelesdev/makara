// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Makara

// The player alone (T-052): a video was given on the command line, but the profile cannot be opened. It uses no
// AppContext singleton (there is none): StandalonePlayer.cpp passes the file and the translated reason as initial
// properties. Leaving the player (Back, Esc, end of the file) closes the window; the application then exits with code 1.
Window {
    id: root

    required property string filePath
    required property string message
    required property string pathLabel
    required property string path
    // QML tests: a FakePlayerEngine instead of the VideoSurface.
    property PlayerEngine testEngine: null
    readonly property alias page: page
    readonly property alias dialog: dialog

    //% "Makara"
    title: qsTrId("app_name")
    color: Theme.colorBgPlayer
    width: Theme.playerWindowWidth
    height: Theme.playerWindowHeight
    minimumWidth: Theme.windowMinWidth
    minimumHeight: Theme.windowMinHeight
    visible: true
    onClosing: page.release()

    QtObject {
        id: d

        property int visibilityBefore: Window.Windowed

        function setFullScreen(on: bool) {
            if (on === page.fullScreen)
                return;
            if (on)
                d.visibilityBefore = root.visibility;
            root.visibility = on ? Window.FullScreen : d.visibilityBefore === Window.Maximized ? Window.Maximized :
                                                                                                 Window.Windowed;
        }
    }

    PlayerPage {
        id: page

        anchors.fill: parent
        focus: true
        useVideoSurface: root.testEngine === null
        Binding on engine {
            when: root.testEngine !== null
            value: root.testEngine
        }
        filePath: root.filePath
        fullScreen: root.visibility === Window.FullScreen
        //% "Couldn’t open your profile. Your position won’t be saved for this playback."
        notice: qsTrId("standalone_no_profile_notice")
        //% "Details"
        noticeAction: qsTrId("details")
        controlsPinned: dialog.visible
        onNoticeActionTriggered: dialog.open()
        onCloseRequested: root.close()
        onFullScreenToggleRequested: d.setFullScreen(!page.fullScreen)
        onExitFullScreenRequested: d.setFullScreen(false)
    }

    AppDialog {
        id: dialog

        //% "Couldn’t open your profile"
        title: qsTrId("profile_error_title")
        iconName: "circle-x"
        tone: "error"
        alert: true
        rejectVisible: false
        //% "Close"
        acceptText: qsTrId("close")

        ProfileErrorDetails {
            message: root.message
            pathLabel: root.pathLabel
            path: root.path
        }
    }
}
