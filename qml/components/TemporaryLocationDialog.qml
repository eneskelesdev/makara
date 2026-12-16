// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts
import Makara

// Asks before a library folder is added from a location that does not last (memory file system such as /tmp, network
// share opened in the file manager; T-050). The owner adds `folderUrl` on `accepted`. The focus starts on Cancel.
AppDialog {
    id: dialog

    property url folderUrl

    function ask(url: url) {
        dialog.folderUrl = url;
        dialog.open();
    }

    objectName: "temporaryLocationDialog"
    iconName: "triangle-alert"
    tone: "warning"
    //% "This location isn’t permanent"
    title: qsTrId("dlg_temp_title")
    //% "Add anyway"
    acceptText: qsTrId("dlg_temp_add")

    AppText {
        objectName: "temporaryLocationText"
        Layout.fillWidth: true
        //% "This folder may not be found in the library after a restart or when the connection is lost. Add it anyway?"
        text: qsTrId("dlg_temp_text")
        color: Theme.colorTextSecondary
        wrapMode: Text.Wrap
    }
}
