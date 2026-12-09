// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Dialogs
import Makara

// Home (S-02) placeholder until T-016 (setup, rails, hero). Keeps the Batch 1 spike entry: "Open file" plays a
// local file in the player (T-005).
AppPage {
    id: page

    objectName: "homePage"
    //% "Home"
    title: qsTrId("nav_home")

    EmptyState {
        width: page.contentColumn.width
        iconName: "house"
        //% "Coming soon"
        title: qsTrId("placeholder_title")
        //% "This page is not ready yet; a later version of Makara fills it in."
        text: qsTrId("placeholder_text")
    }

    AppButton {
        objectName: "openFileButton"
        anchors.horizontalCenter: parent.horizontalCenter
        variant: "primary"
        iconName: "folder-open"
        //% "Open file"
        text: qsTrId("open_file")
        onClicked: fileDialog.open()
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
        onAccepted: Router.openPlayer(Launch.localFile(fileDialog.selectedFile))
    }
}
