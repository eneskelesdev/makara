// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Dialogs
import QtQuick.Layouts
import Makara

// Settings > Library (S-08 "Kütüphane"; US-002, US-021, US-033): library folders with disk name, current path, state,
// "identified by path" badge, "mounted at a new path" note, details (disk label, UUID, path on disk, mount point, last
// scan; the UUID is shown only there), add (system folder chooser) and remove (destructive confirmation, focus starts
// on Cancel). All state comes from the `Folders` singleton (FolderService); this file only shows it.
Column {
    id: section

    // Last add / remove error (err_folder_read, err_folder_dup, err_library_db); "" = none.
    property string errorText: ""
    // Folder whose details are open (-1: none).
    property int expandedFolderId: -1
    readonly property alias folderDialog: folderDialog
    readonly property alias removeDialog: removeDialog
    readonly property alias addButton: addButton

    readonly property alias temporaryDialog: temporaryDialog
    readonly property alias cleanDialog: cleanDialog

    // FolderDialog result (file:// URL) -> Folders, after a question if the location does not last; errors are shown
    // under the add button.
    function addFolderUrl(url: url) {
        section.errorText = "";
        if (Folders.isTemporaryUrl(url))
            temporaryDialog.ask(url);
        else
            section.addNow(url);
    }

    function addNow(url: url) {
        section.errorText = Folders.addFromUrl(url);
    }

    function confirmRemove(folderId: int, name: string, itemCount: int) {
        removeDialog.folderId = folderId;
        removeDialog.folderName = name;
        removeDialog.itemCount = itemCount;
        removeDialog.open();
    }

    function statusText(status: string): string {
        switch (status) {
        case "online":
            //% "Connected"
            return qsTrId("st_online");
        case "missing":
            //% "Folder not found on disk"
            return qsTrId("st_missing");
        case "duplicate":
            //% "Disk ID conflict"
            return qsTrId("st_dup");
        default:
            //% "Not connected"
            return qsTrId("st_offline");
        }
    }

    function statusColor(status: string): color {
        switch (status) {
        case "online":
            return Theme.colorSuccess;
        case "missing":
            return Theme.colorAccent;
        case "duplicate":
            return Theme.colorDanger;
        default:
            return Theme.colorOffline;
        }
    }

    objectName: "librarySection"
    spacing: Theme.space4
    Accessible.role: Accessible.Grouping
    //% "Library"
    Accessible.name: qsTrId("set_library")

    AppText {
        objectName: "sectionTitle"
        width: section.width
        //% "Library"
        text: qsTrId("set_library")
        font.pixelSize: Theme.typeH1Size
        font.weight: Theme.fontWeightBold
        lineHeight: Theme.typeH1Line
        lineHeightMode: Text.FixedHeight
    }

    AppText {
        width: section.width
        //% "Folders included in your library. Disks are recognised by their ID, so your records are kept even if a disk is mounted at a different path."
        text: qsTrId("lib_lead")
        color: Theme.colorTextSecondary
        wrapMode: Text.Wrap
    }

    // Disk ID found on more than one connected disk (US-033): the folders stay offline, nothing is deleted.
    Rectangle {
        objectName: "duplicateNote"
        width: section.width
        height: duplicateRow.implicitHeight + 2 * Theme.space3
        radius: Theme.radiusSm
        color: Theme.colorDangerSubtle
        visible: Folders.duplicateDiskName !== ""
        Accessible.role: Accessible.AlertMessage
        Accessible.name: duplicateText.text

        RowLayout {
            id: duplicateRow

            anchors.fill: parent
            anchors.margins: Theme.space3
            spacing: Theme.space2

            AppIcon {
                Layout.alignment: Qt.AlignTop
                name: "triangle-alert"
                size: Theme.iconSizeSm
                color: Theme.colorDanger
            }

            AppText {
                id: duplicateText

                Layout.fillWidth: true
                //% "The ID of %1 was found on more than one connected disk (e.g. a cloned disk). Because the right one can’t be determined, affected folders are kept offline; no records were deleted. Disconnect one of the disks."
                text: qsTrId("uuid_dup_text").arg(Folders.duplicateDiskName)
                font.pixelSize: Theme.typeCaptionSize
                wrapMode: Text.Wrap
            }
        }
    }

    Row {
        spacing: Theme.space3

        AppButton {
            id: addButton

            objectName: "addFolderButton"
            variant: "primary"
            iconName: "folder-plus"
            //% "Add library folder"
            text: qsTrId("add_folder")
            onClicked: folderDialog.open()
        }

        AppButton {
            objectName: "rescanButton"
            variant: "secondary"
            iconName: "rotate-ccw"
            visible: folderRepeater.count > 0
            loading: Scanner.scanState.running
            text: {
                Fmt.revision;
                const scan = Scanner.scanState;
                if (scan.running && scan.total > 0)
                //% "%1 / %2 files"
                return qsTrId("scan_progress").arg(Fmt.count(scan.done)).arg(Fmt.count(scan.total));
                //% "Rescan"
                return qsTrId("rescan");
            }
            onClicked: Scanner.rescanAll()
        }
    }

    // Input error style (docs/03-design.md): icon + coral text, announced as an alert.
    Row {
        objectName: "addError"
        spacing: Theme.space2
        visible: section.errorText !== ""
        Accessible.role: Accessible.AlertMessage
        Accessible.name: section.errorText

        AppIcon {
            anchors.verticalCenter: parent.verticalCenter
            name: "circle-x"
            size: Theme.iconSizeSm
            color: Theme.colorDanger
        }

        AppText {
            objectName: "addErrorText"
            anchors.verticalCenter: parent.verticalCenter
            text: section.errorText
            color: Theme.colorDanger
            font.pixelSize: Theme.typeCaptionSize
        }
    }

    Rectangle {
        objectName: "folderList"
        width: section.width
        height: rows.implicitHeight
        radius: Theme.radiusMd
        color: Theme.colorBgSurface
        border.width: Theme.borderWidth
        border.color: Theme.colorBorder
        visible: folderRepeater.count > 0
        clip: true
        Accessible.role: Accessible.List
        //% "Library"
        Accessible.name: qsTrId("set_library")

        Column {
            id: rows

            width: parent.width

            Repeater {
                id: folderRepeater

                objectName: "folderRepeater"
                model: Folders.model

                delegate: FolderRow {
                    width: rows.width
                }
            }
        }
    }

    // Files that are gone from a connected disk (US-030); the records go only after a confirmation.
    Rectangle {
        objectName: "missingCard"
        width: section.width
        height: missingRow.implicitHeight + 2 * Theme.space4
        radius: Theme.radiusMd
        color: Theme.colorBgSurface
        border.width: Theme.borderWidth
        border.color: Theme.colorBorder
        visible: Folders.missingCount > 0

        RowLayout {
            id: missingRow

            anchors.fill: parent
            anchors.margins: Theme.space4
            spacing: Theme.space4

            ColumnLayout {
                Layout.fillWidth: true
                spacing: Theme.space1

                AppText {
                    Layout.fillWidth: true
                    //% "Missing files"
                    text: qsTrId("missing_items_title")
                    font.pixelSize: Theme.typeLabelSize
                    font.weight: Theme.fontWeightBold
                    Accessible.role: Accessible.Heading
                }

                AppText {
                    objectName: "missingText"
                    Layout.fillWidth: true
                    //% "%Ln items that weren’t found while the disk was connected are hidden from rows. Their watch history is kept."
                    text: qsTrId("missing_items_text", Folders.missingCount)
                    color: Theme.colorTextSecondary
                    font.pixelSize: Theme.typeCaptionSize
                    wrapMode: Text.Wrap
                }
            }

            AppButton {
                objectName: "cleanMissingButton"
                variant: "danger"
                iconName: "trash-2"
                enabled: !Scanner.scanState.running
                //% "Clear missing files"
                text: qsTrId("clean_missing")
                onClicked: {
                    cleanDialog.count = Folders.missingCount;
                    cleanDialog.open();
                }
            }
        }
    }

    component DetailRow: RowLayout {
        id: detailRow

        property string label: ""
        property string value: ""
        property bool mono: false

        width: parent ? parent.width : 0
        spacing: Theme.space4

        AppText {
            Layout.preferredWidth: Theme.settingsDetailLabelWidth
            text: detailRow.label
            color: Theme.colorTextTertiary
            font.pixelSize: Theme.typeCaptionSize
        }

        AppText {
            Layout.fillWidth: true
            text: detailRow.value
            font.family: detailRow.mono ? Theme.fontFamilyMono : Theme.fontFamilyUi
            font.pixelSize: Theme.typeCaptionSize
            wrapMode: Text.WrapAnywhere
        }
    }

    component FolderRow: Item {
        id: row

        required property int index
        required property int folderId
        required property string name
        required property string diskName
        required property string absPath
        required property string status
        required property string identityMode
        required property string uuid
        required property string relPath
        required property string mountPoint
        required property string label
        required property string previousPath
        required property var lastScanAt
        required property int itemCount
        readonly property bool expanded: section.expandedFolderId === row.folderId
        readonly property bool online: row.status === "online"

        objectName: "folderRow_" + row.folderId
        implicitHeight: layout.implicitHeight + 2 * Theme.space4
        Accessible.role: Accessible.ListItem
        Accessible.name: [row.name, row.diskName, section.statusText(row.status)].join(", ")

        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            height: Theme.borderWidth
            color: Theme.colorBorder
            visible: row.index > 0
        }

        RowLayout {
            id: layout

            anchors.fill: parent
            anchors.margins: Theme.space4
            spacing: Theme.space4

            Rectangle {
                Layout.alignment: Qt.AlignTop
                Layout.preferredWidth: Theme.listRowIconSize
                Layout.preferredHeight: Theme.listRowIconSize
                radius: Theme.radiusSm
                color: Theme.colorBgSurface3

                AppIcon {
                    anchors.centerIn: parent
                    name: row.identityMode === "path" ? "globe" : "hard-drive"
                    color: row.online ? Theme.colorTextSecondary : Theme.colorOffline
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignTop
                spacing: Theme.space1

                Flow {
                    Layout.fillWidth: true
                    spacing: Theme.space3

                    AppText {
                        objectName: "folderName"
                        width: Math.min(implicitWidth, parent.width)
                        height: Theme.badgeHeight
                        verticalAlignment: Text.AlignVCenter
                        text: row.name
                        font.pixelSize: Theme.typeLabelSize
                        font.weight: Theme.fontWeightBold
                    }

                    AppText {
                        objectName: "diskName"
                        width: Math.min(implicitWidth, parent.width)
                        height: Theme.badgeHeight
                        verticalAlignment: Text.AlignVCenter
                        text: row.diskName
                        color: Theme.colorTextTertiary
                        font.pixelSize: Theme.typeCaptionSize
                    }

                    Row {
                        height: Theme.badgeHeight
                        spacing: Theme.space2

                        Rectangle {
                            anchors.verticalCenter: parent.verticalCenter
                            width: Theme.statusDotSize
                            height: Theme.statusDotSize
                            radius: Theme.statusDotSize / 2
                            color: section.statusColor(row.status)
                        }

                        AppText {
                            objectName: "statusText"
                            anchors.verticalCenter: parent.verticalCenter
                            text: section.statusText(row.status)
                            color: section.statusColor(row.status)
                            font.pixelSize: Theme.typeCaptionSize
                            font.weight: Theme.fontWeightSemibold
                        }
                    }

                    Badge {
                        objectName: "byPathBadge"
                        //% "Identified by path"
                        text: qsTrId("by_path")
                        visible: row.identityMode === "path"
                    }
                }

                AppText {
                    objectName: "folderPath"
                    Layout.fillWidth: true
                    text: row.absPath
                    color: Theme.colorTextSecondary
                    font.family: Theme.fontFamilyMono
                    font.pixelSize: Theme.typeCaptionSize
                    wrapMode: Text.WrapAnywhere
                }

                Flow {
                    Layout.fillWidth: true
                    spacing: Theme.space2

                    AppText {
                        objectName: "itemCount"
                        //% "%Ln items"
                        text: qsTrId("item_count", row.itemCount)
                        color: Theme.colorTextTertiary
                        font.pixelSize: Theme.typeCaptionSize
                    }

                    AppText {
                        text: "·"
                        color: Theme.colorTextTertiary
                        font.pixelSize: Theme.typeCaptionSize
                        visible: movedNote.visible
                    }

                    AppText {
                        id: movedNote

                        objectName: "movedNote"
                        width: Math.min(implicitWidth, parent.width)
                        //% "Disk mounted at a new path (was: %1)"
                        text: qsTrId("path_updated").arg(row.previousPath)
                        color: Theme.colorInfo
                        font.pixelSize: Theme.typeCaptionSize
                        visible: row.previousPath !== ""
                    }
                }

                // Folder details (US-021): the only place the disk UUID is shown.
                Rectangle {
                    objectName: "folderDetails"
                    Layout.fillWidth: true
                    Layout.topMargin: Theme.space2
                    implicitHeight: details.implicitHeight + 2 * Theme.space3
                    radius: Theme.radiusSm
                    color: Theme.colorBgBase
                    visible: row.expanded

                    Column {
                        id: details

                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.margins: Theme.space3
                        spacing: Theme.space1

                        DetailRow {
                            objectName: "detailLabel"
                            //% "Disk label"
                            label: qsTrId("disk_label")
                            value: row.label
                            visible: row.label !== ""
                        }

                        DetailRow {
                            objectName: "detailUuid"
                            //% "Disk ID (UUID)"
                            label: qsTrId("disk_id")
                            value: row.uuid
                            mono: true
                            visible: row.uuid !== ""
                        }

                        DetailRow {
                            objectName: "detailRelPath"
                            //% "Path on disk"
                            label: qsTrId("rel_path")
                            value: row.relPath
                            mono: true
                        }

                        DetailRow {
                            objectName: "detailMountPoint"
                            //% "Mount point"
                            label: qsTrId("mount_point")
                            value: row.mountPoint
                            mono: true
                            visible: row.mountPoint !== ""
                        }

                        DetailRow {
                            objectName: "detailLastScan"
                            //% "Last scan"
                            label: qsTrId("last_scan")
                            value: {
                                Fmt.revision;
                                //% "Not scanned yet"
                                return row.lastScanAt >= 0 ? Fmt.dateTime(row.lastScanAt) : qsTrId("never_scanned");
                            }
                        }
                    }
                }
            }

            Row {
                Layout.alignment: Qt.AlignTop
                spacing: Theme.space1

                IconButton {
                    objectName: "detailsButton"
                    iconName: "info"
                    //% "Details"
                    text: qsTrId("details")
                    Accessible.name: [text, row.name].join(": ") // i18n-allow: separator
                    ghost: true
                    highlighted: row.expanded
                    onClicked: section.expandedFolderId = row.expanded ? -1 : row.folderId
                }

                IconButton {
                    objectName: "removeButton"
                    iconName: "trash-2"
                    //% "Remove"
                    text: qsTrId("remove")
                    Accessible.name: [text, row.name].join(": ") // i18n-allow: separator
                    ghost: true
                    onClicked: section.confirmRemove(row.folderId, row.name, row.itemCount)
                }
            }
        }
    }

    // System folder chooser (xdg-desktop-portal through the platform theme).
    FolderDialog {
        id: folderDialog

        //% "Add library folder"
        title: qsTrId("add_folder")
        onAccepted: section.addFolderUrl(folderDialog.selectedFolder)
    }

    TemporaryLocationDialog {
        id: temporaryDialog

        onAccepted: section.addNow(temporaryDialog.folderUrl)
    }

    // S-08 "lib-clean"; the focus starts on Cancel.
    AppDialog {
        id: cleanDialog

        property int count: 0

        objectName: "cleanMissingDialog"
        iconName: "trash-2"
        tone: "error"
        //% "Clear missing files"
        title: qsTrId("clean_missing")
        //% "Clear missing files"
        acceptText: qsTrId("clean_missing")
        acceptVariant: "danger"
        onAccepted: section.errorText = Folders.cleanMissing()

        AppText {
            objectName: "cleanMissingText"
            Layout.fillWidth: true
            //% "The records and watch history of %Ln items will be permanently deleted. Files on disk are not touched."
            text: qsTrId("dlg_clean_text", cleanDialog.count)
            color: Theme.colorTextSecondary
            wrapMode: Text.Wrap
        }
    }

    // Destructive confirmation (S-08 "lib-remove"); AppDialog puts the focus on Cancel first.
    AppDialog {
        id: removeDialog

        property int folderId: -1
        property string folderName: ""
        property int itemCount: 0

        objectName: "removeFolderDialog"
        iconName: "trash-2"
        tone: "error"
        //% "Remove the “%1” folder?"
        title: qsTrId("dlg_remove_title").arg(removeDialog.folderName)
        //% "Remove"
        acceptText: qsTrId("remove")
        acceptVariant: "danger"
        onAccepted: section.errorText = Folders.remove(removeDialog.folderId)

        AppText {
            Layout.fillWidth: true
            text: {
                Fmt.revision;
                //% "The %Ln items in this folder and their watch history will be removed from the library."
                return qsTrId("dlg_remove_text", removeDialog.itemCount);
            }
            color: Theme.colorTextSecondary
            wrapMode: Text.Wrap
        }

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: noteRow.implicitHeight + 2 * Theme.space2
            radius: Theme.radiusSm
            color: Theme.colorBgSurface

            RowLayout {
                id: noteRow

                anchors.fill: parent
                anchors.leftMargin: Theme.space3
                anchors.rightMargin: Theme.space3
                spacing: Theme.space2

                AppIcon {
                    name: "info"
                    size: Theme.iconSizeSm
                    color: Theme.colorTextSecondary
                }

                AppText {
                    Layout.fillWidth: true
                    //% "Files on disk are not deleted."
                    text: qsTrId("dlg_remove_note")
                    color: Theme.colorTextSecondary
                    font.pixelSize: Theme.typeCaptionSize
                    wrapMode: Text.Wrap
                }
            }
        }
    }
}
