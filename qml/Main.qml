// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Dialogs

Window {
    id: root

    // The file being played; empty = the "Open file" screen. Starts with the command-line file (T-005 spike).
    property string currentFile: Launch.initialFile
    readonly property bool fullScreen: root.visibility === Window.FullScreen

    function setFullScreen(on: bool) {
        root.visibility = on ? Window.FullScreen : Window.Windowed;
    }

    //% "Makara"
    title: qsTrId("app_name")
    color: Theme.colorBgBase
    minimumWidth: Theme.windowMinWidth
    minimumHeight: Theme.windowMinHeight
    width: Theme.windowMinWidth
    height: Theme.windowMinHeight
    visible: true

    Loader {
        id: pageLoader

        anchors.fill: parent
        focus: true
        sourceComponent: root.currentFile !== "" ? playerComponent : openComponent
    }

    Component {
        id: openComponent

        FocusScope {
            focus: true

            PlayerButton {
                objectName: "openFileButton"
                anchors.centerIn: parent
                focus: true
                //% "Open file"
                text: qsTrId("open_file")
                onClicked: fileDialog.open()
            }
        }
    }

    Component {
        id: playerComponent

        PlayerPage {
            filePath: root.currentFile
            fullScreen: root.fullScreen
            onBackRequested: {
                root.setFullScreen(false);
                root.currentFile = "";
            }
            onFullScreenToggleRequested: root.setFullScreen(!root.fullScreen)
            onExitFullScreenRequested: root.setFullScreen(false)
        }
    }

    // System file chooser (native dialog through the platform theme / xdg-desktop-portal).
    FileDialog {
        id: fileDialog

        //% "Choose a video file"
        title: qsTrId("open_file_title")
        //% "Video files (*.mkv *.mp4 *.avi *.mov *.m4v *.webm *.ts *.wmv)"
        nameFilters: [qsTrId("video_files_filter"), allFilesFilter]
        //% "All files (*)"
        readonly property string allFilesFilter: qsTrId("all_files_filter")
        onAccepted: root.currentFile = Launch.localFile(fileDialog.selectedFile)
    }
}
