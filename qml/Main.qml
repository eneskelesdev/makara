// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

Window {
    id: root

    // Fixed title for now; T-003 moves it to qsTrId("app_name").
    title: "Makara"
    color: Theme.colorBgBase
    minimumWidth: Theme.windowMinWidth
    minimumHeight: Theme.windowMinHeight
    width: Theme.windowMinWidth
    height: Theme.windowMinHeight
    visible: true
}
