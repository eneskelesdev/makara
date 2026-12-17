// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Makara

// Main window: the application shell (top bar + page stack, AppShell.qml). Size, position and maximized state are
// restored before the window is shown and saved when it closes (WindowGeometry, NFR-14). A video file given on the
// command line opens directly in the player (FileOpener).
Window {
    id: root

    //% "Makara"
    title: qsTrId("app_name")
    color: Theme.colorBgBase
    minimumWidth: Theme.windowMinWidth
    minimumHeight: Theme.windowMinHeight
    Component.onCompleted: {
        WindowGeometry.restore(root);
        root.visible = true;
        const direct = Launch.measuring || !FileOpener;
        Router.start(direct ? Launch.initialFile : "");
        if (!direct)
            FileOpener.openPath(Launch.initialFile);
    }

    AppShell {
        objectName: "shell"
        anchors.fill: parent
        focus: true
    }
}
