// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Effects
import Makara

// Lucide line icon (assets/icons, qrc:/icons/<name>.svg). The SVG is rendered at the icon's size (sourceSize, sharp on
// HiDPI) and tinted with `color` (the files are drawn in white; MultiEffect colorization).
Item {
    id: icon

    // Lucide name, e.g. "search", "x", "triangle-alert".
    property string name: ""
    property int size: Theme.iconSizeMd
    property color color: Theme.colorTextPrimary

    implicitWidth: icon.size
    implicitHeight: icon.size
    Accessible.ignored: true

    Image {
        id: image

        anchors.fill: parent
        source: icon.name !== "" ? "qrc:/icons/" + icon.name + ".svg" : ""
        sourceSize.width: icon.size
        sourceSize.height: icon.size
        fillMode: Image.PreserveAspectFit
        visible: false
    }

    MultiEffect {
        anchors.fill: image
        source: image
        colorization: 1.0
        colorizationColor: icon.color
    }
}
