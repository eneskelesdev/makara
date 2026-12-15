// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import Makara

// Start-up error window (T-047): shown instead of the main window when the profile cannot be opened. It uses no
// AppContext singleton (there is none): main.cpp (StartupError.cpp) passes the translated texts as initial
// properties. The AppDialog look (S-10) in a window of its own: title, reason, affected path (monospace, selectable,
// wrapped) and "Close". The focus starts on "Close"; Esc, Enter and the window's close button close it too, and the
// application then exits with code 1.
Window {
    id: root

    required property string heading
    required property string message
    required property string pathLabel
    required property string path
    readonly property alias dialog: dialog

    //% "Makara"
    title: qsTrId("app_name")
    color: Theme.colorBgBase
    width: Theme.dialogWidth + 2 * Theme.space6
    height: dialog.implicitHeight + 2 * Theme.space6
    minimumWidth: root.width
    minimumHeight: root.height
    visible: true
    Component.onCompleted: dialog.open()

    AppDialog {
        id: dialog

        title: root.heading
        iconName: "circle-x"
        tone: "error"
        alert: true
        modal: false
        dim: false
        rejectVisible: false
        //% "Close"
        acceptText: qsTrId("close")
        onAccepted: root.close()
        onRejected: root.close()

        ProfileErrorDetails {
            message: root.message
            pathLabel: root.pathLabel
            path: root.path
        }
    }
}
