// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Shapes
import Makara

// Accepts one kind of file dragged onto the window (s06-player "drop"): while one is over it a dashed amber frame says
// what happens. Other files are refused, so an area below can take them.
DropArea {
    id: area

    property string text: ""
    property string hint: ""

    signal fileDropped(url file)

    // The kind; every area has its own.
    function accepts(file: url): bool {
        return false;
    }

    function fileOf(urls: list<url>): url {
        for (const url of urls) {
            if (area.accepts(url))
                return url;
        }
        return "";
    }

    onEntered: drag => drag.accepted = area.fileOf(drag.urls).toString() !== ""
    onDropped: drop => {
                   const file = area.fileOf(drop.urls);
                   if (file.toString() === "")
                   return;
                   drop.accept(Qt.CopyAction);
                   area.fileDropped(file);
               }

    Rectangle {
        objectName: "dropOverlay"
        anchors.fill: parent
        visible: area.containsDrag
        color: Theme.colorDropScrim

        Rectangle {
            anchors.centerIn: parent
            width: Math.min(parent.width - 2 * Theme.space6, content.implicitWidth + 2 * Theme.emptyPadding)
            height: content.implicitHeight + 2 * Theme.space12
            radius: Theme.radiusLg
            color: Theme.colorPlayerPanel

            Shape {
                anchors.fill: parent

                ShapePath {
                    strokeColor: Theme.colorAccent
                    strokeWidth: Theme.focusRingWidth
                    strokeStyle: ShapePath.DashLine
                    dashPattern: [4, 3]
                    fillColor: "transparent"

                    PathRectangle {
                        x: Theme.focusRingWidth / 2
                        y: Theme.focusRingWidth / 2
                        width: content.parent.width - Theme.focusRingWidth
                        height: content.parent.height - Theme.focusRingWidth
                        radius: Theme.radiusLg
                    }
                }
            }

            Column {
                id: content

                anchors.centerIn: parent
                spacing: Theme.space2

                AppIcon {
                    anchors.horizontalCenter: parent.horizontalCenter
                    name: "file-up"
                    size: Theme.iconSizeLg
                    color: Theme.colorAccent
                }

                AppText {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: area.text
                    font.pixelSize: Theme.typeH2Size
                    font.weight: Theme.fontWeightBold
                }

                AppText {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: area.hint
                    color: Theme.colorTextSecondary
                }
            }
        }
    }
}
