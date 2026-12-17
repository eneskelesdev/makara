// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick.Dialogs
import Makara

// "Open file": the system's file chooser (native dialog through the platform theme / xdg-desktop-portal); the chosen
// video opens in the player (FileOpener).
FileDialog {
    id: dialog

    //% "All files (*)"
    readonly property string allFilesFilter: qsTrId("all_files_filter")

    //% "Choose a video file"
    title: qsTrId("open_file_title")
    //% "Video files (*.mkv *.mp4 *.avi *.mov *.m4v *.webm *.ts *.wmv)"
    nameFilters: [qsTrId("video_files_filter"), dialog.allFilesFilter]
    onAccepted: FileOpener.open(dialog.selectedFile)
}
