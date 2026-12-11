// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import Makara

// Horizontal poster shelf (proto.css .rail), v1: h2 title and a horizontal list of 2:3 posters (148 compact / 184
// wide) from a model with the roles itemId, kind, title, posterUrl. Spans the full width it is given; the posters
// start at `gutter`. Keyboard: one Tab stop; Left / Right move the current poster (focus ring), Enter / Return /
// Space activate it. Arrow buttons, Shift+wheel and the full keyboard behavior come with T-018.
Column {
    id: shelf

    property string title: ""
    property alias model: list.model
    property int gutter: Theme.pageGutterSm
    property bool compact: true
    readonly property int posterWidth: shelf.compact ? Theme.posterWidthSm : Theme.posterWidthLg
    readonly property alias list: list
    readonly property alias count: list.count

    // A poster was clicked or activated by keyboard.
    signal activated(int index)

    spacing: Theme.space3 - Theme.shelfPaddingTop

    AppText {
        objectName: "shelfTitle"
        x: shelf.gutter
        width: shelf.width - 2 * shelf.gutter
        text: shelf.title
        font.pixelSize: Theme.typeH2Size
        font.weight: Theme.fontWeightBold
        lineHeight: Theme.typeH2Line
        lineHeightMode: Text.FixedHeight
    }

    ListView {
        id: list

        objectName: "shelfList"
        width: shelf.width
        height: Math.round(shelf.posterWidth * Theme.posterRatio) + Theme.shelfPaddingTop + Theme.shelfPaddingBottom
        orientation: ListView.Horizontal
        spacing: Theme.posterGap
        leftMargin: shelf.gutter
        rightMargin: shelf.gutter
        topMargin: Theme.shelfPaddingTop
        bottomMargin: Theme.shelfPaddingBottom
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        activeFocusOnTab: true
        keyNavigationEnabled: true
        highlightFollowsCurrentItem: false
        highlightRangeMode: ListView.ApplyRange
        preferredHighlightBegin: shelf.gutter
        preferredHighlightEnd: list.width - shelf.gutter
        Accessible.role: Accessible.List
        Accessible.name: shelf.title
        Keys.onPressed: event => {
            if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter || event.key === Qt.Key_Space) {
                if (list.currentIndex >= 0)
                shelf.activated(list.currentIndex);
                event.accepted = true;
            }
        }

        delegate: Poster {
            required property int index
            required kind
            required title
            required posterUrl

            objectName: "shelfPoster"
            width: shelf.posterWidth
            height: Math.round(shelf.posterWidth * Theme.posterRatio)
            showFocus: list.activeFocus && list.currentIndex === index
            onActivated: {
                list.currentIndex = index;
                shelf.activated(index);
            }
        }
    }
}
