// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Makara

// 2:3 poster (proto.css .poster-item; docs/03-design.md rule 7), v1: the TMDB image, or the placeholder poster when
// there is none or it cannot be loaded (surface-2 ground, film / TV icon, title). Width from the user, height follows
// (Theme.posterRatio). Hover scale, badges, offline veil and the loading skeleton come with T-018.
// Keyboard: not a Tab stop of its own; the shelf (one Tab stop) moves its current item, sets `showFocus` (also told
// to assistive technology as Accessible.focused) and handles Enter.
Item {
    id: poster

    property string title: ""
    // "movie" | "series"
    property string kind: "movie"
    // file:// URL of the image; "" = placeholder.
    property string posterUrl: ""
    // Keyboard focus ring (the current poster of a focused shelf).
    property bool showFocus: false
    readonly property bool placeholderShown: poster.posterUrl === "" || image.status === Image.Error
    readonly property alias image: image

    signal activated

    implicitWidth: Theme.posterWidthLg
    implicitHeight: Math.round(poster.width * Theme.posterRatio)
    Accessible.role: Accessible.Button
    Accessible.name: poster.title
    Accessible.focused: poster.showFocus
    Accessible.onPressAction: poster.activated()

    Rectangle {
        anchors.fill: parent
        radius: Theme.radiusSm
        color: Theme.colorBgSurface2
    }

    Image {
        id: image

        objectName: "posterImage"
        anchors.fill: parent
        source: poster.posterUrl
        visible: !poster.placeholderShown
        asynchronous: true
        cache: true
        fillMode: Image.PreserveAspectCrop
        sourceSize.width: poster.width
        sourceSize.height: poster.height
    }

    Rectangle {
        objectName: "posterPlaceholder"
        anchors.fill: parent
        visible: poster.placeholderShown
        radius: Theme.radiusSm
        color: Theme.colorBgSurface2
        border.width: Theme.borderWidth
        border.color: Theme.colorBorder

        Column {
            anchors.centerIn: parent
            width: parent.width - 2 * Theme.placeholderPadding
            spacing: Theme.placeholderGap

            AppIcon {
                anchors.horizontalCenter: parent.horizontalCenter
                name: poster.kind === "series" ? "tv" : "film"
                size: Theme.placeholderIconSize
                color: Theme.colorTextTertiary
            }

            AppText {
                objectName: "placeholderTitle"
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                text: poster.title
                font.pixelSize: Theme.typeLabelSize
                font.weight: Theme.fontWeightSemibold
                lineHeight: Theme.placeholderTitleLine
                lineHeightMode: Text.FixedHeight
                wrapMode: Text.Wrap
                maximumLineCount: Theme.placeholderTitleMaxLines
            }
        }
    }

    FocusRing {
        radius: Theme.radiusSm
        shown: poster.showFocus
    }

    MouseArea {
        anchors.fill: parent
        cursorShape: Qt.PointingHandCursor
        onClicked: poster.activated()
    }
}
