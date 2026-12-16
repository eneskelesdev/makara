// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Dialogs
import QtQuick.Layouts
import Makara

// First start / empty library (S-01, s01-setup; US-001, US-002, US-005): poster fan, "Your library is empty" and two
// steps: the TMDB key (done once there is one, otherwise "Enter key" -> Settings > TMDB) and "Add library folder"
// (system folder chooser -> Folders; done once there is a folder, otherwise nothing of it could go on a shelf: then
// "Manage folders" and a link to the unmatched files). An add error is reported through `addFailed` (Home shows it as a toast). Below
// them "Open file" plays a single file (T-005 entry, until Ctrl+O of T-044).
Column {
    id: setup

    readonly property bool keyDone: !!TmdbSettings && TmdbSettings.hasKey
    // There are library folders, but nothing in them belongs on a shelf (the folder is not asked for again).
    readonly property bool foldersDone: !!Library && Library.hasFolders
    readonly property int unmatchedCount: Library ? Library.unmatchedCount : 0
    readonly property alias folderDialog: folderDialog
    readonly property alias unmatchedLink: unmatchedLink
    readonly property alias addButton: addButton
    readonly property alias keyButton: keyButton
    readonly property alias openFileButton: openFileButton

    // The folder could not be added: translation ID of the reason (err_folder_dup, err_folder_read, ...) and its path.
    signal addFailed(string messageId, string path)

    readonly property alias temporaryDialog: temporaryDialog

    // FolderDialog result (file:// URL) -> Folders, after a question if the location does not last.
    function addFolderUrl(url: url) {
        if (Folders.isTemporaryUrl(url))
            temporaryDialog.ask(url);
        else
            setup.addNow(url);
    }

    function addNow(url: url) {
        const error = Folders.addFromUrlId(url);
        if (error !== "")
            setup.addFailed(error, Launch.localFile(url));
    }

    component StepNumber: Rectangle {
        id: number

        property int step: 1
        property bool done: false

        implicitWidth: Theme.setupStepNumberSize
        implicitHeight: Theme.setupStepNumberSize
        radius: number.width / 2
        color: number.done ? Theme.colorSuccess : "transparent"
        border.width: Theme.setupStepNumberBorder
        border.color: number.done ? Theme.colorSuccess : Theme.colorBorderStrong
        Accessible.ignored: true

        AppIcon {
            anchors.centerIn: parent
            visible: number.done
            name: "check"
            size: Theme.iconSizeSm
            color: Theme.colorTextOnSuccess
        }

        Text {
            anchors.centerIn: parent
            visible: !number.done
            text: String(number.step)
            color: Theme.colorTextSecondary
            font.family: Theme.fontFamilyUi
            font.pixelSize: Theme.typeBodySize
            font.weight: Theme.fontWeightBold
        }
    }

    component Step: Rectangle {
        id: step

        property int number: 1
        property bool done: false
        property string title: ""
        property string text: ""
        default property alias actions: actionSlot.data

        implicitHeight: stepRow.implicitHeight + 2 * Theme.space5
        radius: Theme.radiusMd
        color: Theme.colorBgSurface
        border.width: Theme.borderWidth
        border.color: Theme.colorBorder
        Accessible.role: Accessible.Grouping
        Accessible.name: step.title
        Accessible.description: step.text

        RowLayout {
            id: stepRow

            anchors.fill: parent
            anchors.margins: Theme.space5
            spacing: Theme.space4

            StepNumber {
                step: step.number
                done: step.done
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0

                AppText {
                    objectName: "stepTitle"
                    Layout.fillWidth: true
                    text: step.title
                    font.pixelSize: Theme.typeH3Size
                    font.weight: Theme.fontWeightBold
                    lineHeight: Theme.typeH3Line
                    lineHeightMode: Text.FixedHeight
                }

                AppText {
                    objectName: "stepText"
                    Layout.fillWidth: true
                    text: step.text
                    color: Theme.colorTextSecondary
                    font.pixelSize: Theme.typeCaptionSize
                    lineHeight: Theme.typeCaptionLine
                    lineHeightMode: Text.FixedHeight
                    wrapMode: Text.Wrap
                }
            }

            Item {
                id: actionSlot

                Layout.preferredWidth: childrenRect.width
                Layout.preferredHeight: childrenRect.height
            }
        }
    }

    objectName: "setupView"
    spacing: 0
    Accessible.role: Accessible.Grouping
    //% "Your library is empty"
    Accessible.name: qsTrId("empty_lib_title")

    // Poster fan (decorative; s01-setup .fan).
    Item {
        anchors.horizontalCenter: parent.horizontalCenter
        width: Theme.setupFanWidth
        height: Theme.setupFanHeight
        Accessible.ignored: true

        Repeater {
            model: 3

            Rectangle {
                required property int index

                x: Theme.setupFanFirstX + index * Theme.setupFanStep
                y: parent.height - height
                z: index === 1 ? 2 : 1
                width: Theme.setupFanCardWidth
                height: Theme.setupFanCardHeight
                rotation: (index - 1) * Theme.setupFanAngle
                radius: Theme.radiusSm
                color: index === 1 ? Theme.colorBgSurface2 : Theme.colorBgSurface
                border.width: Theme.setupFanCardBorder
                border.color: index === 1 ? Theme.colorAccent : Theme.colorBorderStrong
                antialiasing: true
            }
        }
    }

    Item {
        width: 1
        height: Theme.space5
    }

    AppText {
        objectName: "setupTitle"
        width: setup.width
        horizontalAlignment: Text.AlignHCenter
        //% "Your library is empty"
        text: qsTrId("empty_lib_title")
        font.pixelSize: Theme.typeH1Size
        font.weight: Theme.fontWeightBold
        font.letterSpacing: Theme.letterSpacingTight
        lineHeight: Theme.typeH1Line
        lineHeightMode: Text.FixedHeight
        wrapMode: Text.Wrap
    }

    Item {
        width: 1
        height: Theme.space2
    }

    AppText {
        objectName: "setupLead"
        anchors.horizontalCenter: parent.horizontalCenter
        width: Math.min(setup.width, Theme.setupLeadMaxWidth)
        horizontalAlignment: Text.AlignHCenter
        text: setup.foldersDone ?
                  //% "No movies or shows for your shelves were found in your folders. You can match the unmatched files or check your folders."
                  qsTrId("setup_folders_no_items") :
                  //% "Add the folder that holds your movies and shows. We recognise films and episodes from file names and fetch posters and details. Folders on external disks work too: your library stays visible even when the disk is unplugged."
                  qsTrId("empty_lib_text")
        color: Theme.colorTextSecondary
        lineHeight: Theme.typeBodyLine
        lineHeightMode: Text.FixedHeight
        wrapMode: Text.Wrap
    }

    Item {
        width: 1
        height: Theme.space8
    }

    Step {
        objectName: "tmdbStep"
        width: setup.width
        number: 1
        done: setup.keyDone
        //% "TMDB API key"
        title: qsTrId("step_tmdb")
        //% "Verified"
        text: setup.keyDone ? qsTrId("tmdb_verified") :
                              //% "Needed for posters, overviews and genres. You use your own free key."
                              qsTrId("step_tmdb_text")

        AppButton {
            id: keyButton

            objectName: "tmdbStepButton"
            variant: setup.keyDone ? "ghost" : "secondary"
            size: setup.keyDone ? "sm" : "md"
            iconName: setup.keyDone ? "" : "key"
            //% "Change"
            text: setup.keyDone ? qsTrId("change") :
                                  //% "Enter key"
                                  qsTrId("enter_key")
            onClicked: Router.openSettings("tmdb")
        }
    }

    Item {
        width: 1
        height: Theme.space3
    }

    Step {
        objectName: "folderStep"
        width: setup.width
        number: 2
        done: setup.foldersDone
        title: setup.foldersDone ?
                   //% "Folders added"
                   qsTrId("step_folder_done") :
                   //% "Library folder"
                   qsTrId("step_folder")
        text: setup.foldersDone ?
                  //% "No movies or shows for your shelves were found in your folders. You can match the unmatched files or check your folders."
                  qsTrId("setup_folders_no_items") :
                  //% "For example, the Movies and TV folders on your external disk."
                  qsTrId("step_folder_text")

        AppButton {
            id: addButton

            objectName: "addFolderButton"
            variant: setup.foldersDone ? "secondary" : "primary"
            iconName: setup.foldersDone ? "folder" : "folder-plus"
            text: setup.foldersDone ?
                      //% "Manage folders"
                      qsTrId("manage_folders") :
                      //% "Add library folder"
                      qsTrId("add_folder")
            onClicked: {
                if (setup.foldersDone)
                Router.openSettings("library");
                else
                folderDialog.open();
            }
        }
    }

    Item {
        width: 1
        height: Theme.space3
        visible: unmatchedLink.visible
    }

    AppButton {
        id: unmatchedLink

        objectName: "unmatchedLink"
        anchors.horizontalCenter: parent.horizontalCenter
        visible: setup.foldersDone && setup.unmatchedCount > 0
        variant: "outline"
        size: "sm"
        iconName: "file-question-mark"
        //% "%Ln unmatched files"
        text: qsTrId("unmatched_count", setup.unmatchedCount)
        onClicked: Router.openUnmatched()
    }

    Item {
        width: 1
        height: Theme.space5
    }

    AppText {
        objectName: "setupHint"
        width: setup.width
        horizontalAlignment: Text.AlignHCenter
        //% "You can change both later in Settings."
        text: qsTrId("setup_later_hint")
        color: Theme.colorTextTertiary
        font.pixelSize: Theme.typeCaptionSize
        wrapMode: Text.Wrap
    }

    Item {
        width: 1
        height: Theme.space3
    }

    AppButton {
        id: openFileButton

        objectName: "openFileButton"
        anchors.horizontalCenter: parent.horizontalCenter
        variant: "ghost"
        size: "sm"
        iconName: "folder-open"
        //% "Open file"
        text: qsTrId("open_file")
        onClicked: fileDialog.open()
    }

    // System folder chooser (xdg-desktop-portal through the platform theme).
    FolderDialog {
        id: folderDialog

        //% "Add library folder"
        title: qsTrId("add_folder")
        onAccepted: setup.addFolderUrl(folderDialog.selectedFolder)
    }

    TemporaryLocationDialog {
        id: temporaryDialog

        onAccepted: setup.addNow(temporaryDialog.folderUrl)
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
        onAccepted: Router.playFile(Launch.localFile(fileDialog.selectedFile))
    }
}
