// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Makara

// Centered empty state: large icon, title, explanation (docs/03-design.md "Boş / yükleniyor / hata durumları").
Column {
    id: empty

    property string iconName: ""
    property string title: ""
    property string text: ""

    spacing: Theme.space3

    AppIcon {
        anchors.horizontalCenter: parent.horizontalCenter
        name: empty.iconName
        size: Theme.iconSizeXl
        color: Theme.colorTextTertiary
        visible: empty.iconName !== ""
    }

    AppText {
        objectName: "emptyTitle"
        width: empty.width
        horizontalAlignment: Text.AlignHCenter
        text: empty.title
        font.pixelSize: Theme.typeH3Size
        font.weight: Theme.fontWeightSemibold
        lineHeight: Theme.typeH3Line
        lineHeightMode: Text.FixedHeight
        wrapMode: Text.Wrap
    }

    AppText {
        width: empty.width
        horizontalAlignment: Text.AlignHCenter
        text: empty.text
        color: Theme.colorTextSecondary
        lineHeight: Theme.typeBodyLine
        lineHeightMode: Text.FixedHeight
        wrapMode: Text.Wrap
        visible: empty.text !== ""
    }
}
