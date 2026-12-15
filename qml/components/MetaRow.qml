// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import Makara

// Facts of a movie / show in one line (proto.css .meta): caption texts separated by dots, the rating last with a star.
// Wraps to a second line when it does not fit. Empty parts are left out by the caller.
Flow {
    id: meta

    property list<string> parts
    // Formatted rating ("7.4"); "" = none.
    property string rating: ""

    spacing: Theme.metaGap

    Repeater {
        model: meta.parts

        MetaPart {
            required property int index
            required property string modelData

            first: index === 0
            text: modelData
        }
    }

    MetaPart {
        objectName: "metaRating"
        visible: meta.rating !== ""
        first: meta.parts.length === 0
        text: meta.rating
        star: true
    }

    component MetaPart: Row {
        id: part

        property bool first: false
        property bool star: false
        property alias text: partText.text

        spacing: Theme.metaGap

        Rectangle {
            anchors.verticalCenter: parent.verticalCenter
            visible: !part.first
            width: Theme.metaDotSize
            height: Theme.metaDotSize
            radius: width / 2
            color: Theme.colorTextTertiary
        }

        AppIcon {
            anchors.verticalCenter: parent.verticalCenter
            visible: part.star
            name: "star"
            size: Theme.iconSizeSm
        }

        AppText {
            id: partText

            objectName: "metaText"
            width: Math.min(partText.implicitWidth, meta.width - 2 * Theme.metaGap)
            color: part.star ? Theme.colorTextPrimary : Theme.colorTextSecondary
            font.pixelSize: Theme.typeCaptionSize
            font.weight: part.star ? Theme.fontWeightSemibold : Theme.fontWeightRegular
            lineHeight: Theme.typeCaptionLine
            lineHeightMode: Text.FixedHeight
        }
    }
}
