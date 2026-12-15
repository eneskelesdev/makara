// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts
import Makara

// Why the profile cannot be opened: reason and affected path (monospace, selectable, wrapped). Content of the start-up
// error window's dialog (T-047) and of the player-only window's "Details" (T-052).
ColumnLayout {
    id: details

    required property string message
    required property string pathLabel
    required property string path

    Layout.fillWidth: true
    spacing: Theme.space3

    AppText {
        objectName: "startupErrorMessage"
        Layout.fillWidth: true
        text: details.message
        color: Theme.colorTextSecondary
        wrapMode: Text.Wrap
    }

    Rectangle {
        Layout.fillWidth: true
        implicitHeight: pathColumn.implicitHeight + 2 * Theme.space2
        radius: Theme.radiusSm
        color: Theme.colorBgSurface

        ColumnLayout {
            id: pathColumn

            anchors.fill: parent
            anchors.leftMargin: Theme.space3
            anchors.rightMargin: Theme.space3
            anchors.topMargin: Theme.space2
            anchors.bottomMargin: Theme.space2
            spacing: Theme.space1

            AppText {
                objectName: "startupErrorPathLabel"
                Layout.fillWidth: true
                text: details.pathLabel
                color: Theme.colorTextSecondary
                font.pixelSize: Theme.typeCaptionSize
            }

            // Selectable with the mouse (copy the path); not in the Tab chain, so the focus stays on "Close".
            TextEdit {
                objectName: "startupErrorPath"
                Layout.fillWidth: true
                text: details.path
                readOnly: true
                selectByMouse: true
                activeFocusOnTab: false
                wrapMode: TextEdit.WrapAnywhere
                color: Theme.colorTextPrimary
                selectionColor: Theme.colorAccent
                selectedTextColor: Theme.colorTextOnAccent
                font.family: Theme.fontFamilyMono
                font.pixelSize: Theme.typeCaptionSize
                Accessible.role: Accessible.StaticText
                Accessible.name: details.pathLabel
                Accessible.description: details.path
            }
        }
    }
}
