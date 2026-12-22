// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import Makara

// Horizontal shelf (proto.css .rail; s10-components, s02-home): h2 title with an optional "See all" link, and a
// horizontal list of 2:3 posters (`variant: "poster"`, 148 compact / 184 wide) or 16:9 "Continue watching" cards
// (`variant: "landscape"`, 264 / 300). Spans the full width it is given; the items start at `gutter`.
//
// Model roles (missing ones take the default): poster - title, kind, posterUrl, year, watched, progress, available,
// matchPending; card - title, imageUrl, season, episode, upNext, minutesLeft, progress, available.
//
// Scrolling (G3): Shift + wheel and horizontal wheel / touchpad scroll the shelf; a plain vertical wheel goes on to
// the page. Edge arrows show while the shelf is hovered or focused, only towards a side it can scroll to (hidden on
// the left at the start, on the right at the end); a click scrolls by 80 % of the width.
// Keyboard (US-005, NFR-11): the list is one Tab stop; Left / Right (Home / End) move the current item, which is
// scrolled into view with the gutter as margin; Enter / Return / Space activate it; the Menu key or Shift+F10 asks for
// its context menu. Without Motion.reduced the shelf scrolls smoothly.
Column {
    id: shelf

    property string title: ""
    property alias model: list.model
    property int gutter: Theme.pageGutterSm
    property bool compact: true
    // "poster" | "landscape"
    property string variant: "poster"
    // Shows the "See all" link after the title; the title is clickable then too (seeAllClicked).
    property bool seeAllVisible: false
    readonly property bool landscape: shelf.variant === "landscape"
    readonly property int itemWidth: {
        if (shelf.landscape)
        return shelf.compact ? Theme.landscapeCardWidthSm : Theme.landscapeCardWidth;
        return shelf.compact ? Theme.posterWidthSm : Theme.posterWidthLg;
    }
    readonly property int itemHeight: Math.round(shelf.itemWidth * (shelf.landscape ? Theme.landscapeRatio :
                                                                                      Theme.posterRatio))
    readonly property alias list: list
    readonly property alias count: list.count
    readonly property alias leftArrow: leftArrow
    readonly property alias rightArrow: rightArrow
    readonly property alias seeAllLink: seeAllLink
    // Scroll range of the list (contentX), the gutters included.
    readonly property real minContentX: list.originX - list.leftMargin
    readonly property real maxContentX: Math.max(shelf.minContentX, list.originX + list.contentWidth + list.rightMargin
                                                 - list.width)
    readonly property bool canScrollLeft: list.contentX > shelf.minContentX + 0.5
    readonly property bool canScrollRight: list.contentX < shelf.maxContentX - 0.5
    readonly property bool arrowsActive: trackHover.hovered || list.activeFocus

    // An item was clicked or activated by keyboard.
    signal activated(int index)
    // Right click on a poster, the "…" button of a card, or the Menu key / Shift+F10 on the current one; (x, y) in `item`'s coordinates.
    signal contextMenuRequested(int index, Item item, real x, real y)
    signal seeAllClicked

    // Scrolls the list to `x` (contentX, clamped), smoothly unless Motion.reduced.
    function scrollTo(x: real) {
        const target = Math.max(shelf.minContentX, Math.min(x, shelf.maxContentX));
        scrollAnimation.stop();
        if (Motion.reduced || target === list.contentX) {
            list.contentX = target;
            return;
        }
        scrollAnimation.to = target;
        scrollAnimation.start();
    }

    // Where the list is going (the running animation's target) or is.
    function scrollTarget(): real {
        return scrollAnimation.running ? scrollAnimation.to : list.contentX;
    }

    function scrollBy(delta: real) {
        shelf.scrollTo(shelf.scrollTarget() + delta);
    }

    // Scrolls the current item fully into view, with the gutter as margin.
    function ensureCurrentVisible() {
        const item = list.currentItem;
        if (!item)
            return;
        const from = shelf.scrollTarget();
        if (item.x - shelf.gutter < from)
            shelf.scrollTo(item.x - shelf.gutter);
        else if (item.x + item.width + shelf.gutter > from + list.width)
            shelf.scrollTo(item.x + item.width + shelf.gutter - list.width);
    }

    // Fewer rows than the current index (refresh, clear + refill): back onto an existing row; none when empty.
    function clampCurrent() {
        if (list.count === 0)
            list.currentIndex = -1;
        else if (list.currentIndex >= list.count)
            shelf.moveCurrent(list.count - 1);
        else if (list.currentIndex < 0 && list.activeFocus)
            shelf.moveCurrent(0);
    }

    function moveCurrent(index: int) {
        if (list.count === 0)
            return;
        list.currentIndex = Math.max(0, Math.min(index, list.count - 1));
        shelf.ensureCurrentVisible();
    }

    spacing: Theme.space3 - Theme.shelfPaddingTop

    Item {
        objectName: "shelfHeader"
        width: shelf.width
        height: titleText.height

        AppText {
            id: titleText

            readonly property int room: shelf.width - 2 * shelf.gutter - (seeAllLink.visible ? seeAllLink.width
                                                                                               + Theme.space3 : 0)

            objectName: "shelfTitle"
            x: shelf.gutter
            width: Math.min(titleText.implicitWidth, titleText.room)
            text: shelf.title
            font.pixelSize: Theme.typeH2Size
            font.weight: Theme.fontWeightBold
            lineHeight: Theme.typeH2Line
            lineHeightMode: Text.FixedHeight
            Accessible.role: Accessible.Heading

            HoverHandler {
                enabled: shelf.seeAllVisible
                cursorShape: Qt.PointingHandCursor
            }

            TapHandler {
                objectName: "shelfTitleTap"
                enabled: shelf.seeAllVisible
                onTapped: shelf.seeAllClicked()
            }
        }

        ControlBase {
            id: seeAllLink

            objectName: "seeAllLink"
            x: titleText.x + titleText.width + Theme.space3
            y: titleText.y + titleText.baselineOffset - seeAllLink.topPadding - seeAllText.y - seeAllText.baselineOffset
            visible: shelf.seeAllVisible
            implicitWidth: seeAllLink.implicitContentWidth + seeAllLink.leftPadding + seeAllLink.rightPadding
            implicitHeight: seeAllLink.implicitContentHeight + seeAllLink.topPadding + seeAllLink.bottomPadding
            //% "See all"
            Accessible.name: qsTrId("see_all")
            Accessible.description: shelf.title
            onClicked: shelf.seeAllClicked()

            contentItem: Row {
                spacing: Theme.seeAllGap

                AppText {
                    id: seeAllText

                    anchors.verticalCenter: parent.verticalCenter
                    //% "See all"
                    text: qsTrId("see_all")
                    color: seeAllLink.hot ? Theme.colorAccent : Theme.colorTextSecondary
                    font.pixelSize: Theme.typeCaptionSize
                }

                AppIcon {
                    anchors.verticalCenter: parent.verticalCenter
                    name: "chevron-right"
                    size: Theme.iconSizeSm
                    color: seeAllText.color
                }
            }

            FocusRing {
                radius: Theme.radiusXs
                shown: seeAllLink.visualFocus
            }
        }
    }

    Item {
        id: track

        objectName: "shelfTrack"
        width: shelf.width
        height: list.height

        HoverHandler {
            id: trackHover
        }

        ListView {
            id: list

            // At the start of the scroll range (kept over gutter changes).
            property bool atStart: true

            function returnToStart() {
                scrollAnimation.stop();
                list.contentX = shelf.minContentX;
            }

            objectName: "shelfList"
            width: shelf.width
            height: shelf.itemHeight + Theme.shelfPaddingTop + Theme.shelfPaddingBottom
            orientation: ListView.Horizontal
            spacing: Theme.posterGap
            leftMargin: shelf.gutter
            rightMargin: shelf.gutter
            topMargin: Theme.shelfPaddingTop
            bottomMargin: Theme.shelfPaddingBottom
            // A horizontal ListView does not move its content by topMargin on its own: start the cross axis at
            // -topMargin so the items sit shelfPaddingTop below the clipped top (room for the scale and focus ring).
            contentY: -list.topMargin
            clip: true
            // Scrolled only by the wheel handler, the arrows and the keyboard (no mouse dragging; G3).
            interactive: false
            boundsBehavior: Flickable.StopAtBounds
            activeFocusOnTab: true
            keyNavigationEnabled: false
            highlightFollowsCurrentItem: false
            highlightRangeMode: ListView.NoHighlightRange
            delegate: shelf.landscape ? cardDelegate : posterDelegate
            Accessible.role: Accessible.List
            Accessible.name: shelf.title
            onCountChanged: shelf.clampCurrent()
            onContentXChanged: list.atStart = list.contentX <= shelf.minContentX + 0.5
            // Compact <-> wide: a shelf at its start stays there (the first item on the new gutter).
            onLeftMarginChanged: {
                if (list.atStart)
                Qt.callLater(list.returnToStart);
            }
            onActiveFocusChanged: {
                if (!list.activeFocus || list.count === 0)
                return;
                // The focus comes to the item in view: none yet, or the shelf was scrolled by mouse meanwhile.
                const current = list.currentItem;
                const view = shelf.scrollTarget();
                if (!current || current.x + current.width <= view || current.x >= view + list.width) {
                    const first = list.indexAt(view + shelf.gutter + 1, shelf.itemHeight / 2);
                    list.currentIndex = first >= 0 ? first : 0;
                }
                shelf.ensureCurrentVisible();
            }
            Keys.onPressed: event => {
                if (event.key === Qt.Key_Right) {
                    shelf.moveCurrent(list.currentIndex + 1);
                } else if (event.key === Qt.Key_Left) {
                    shelf.moveCurrent(list.currentIndex - 1);
                } else if (event.key === Qt.Key_Home) {
                    shelf.moveCurrent(0);
                } else if (event.key === Qt.Key_End) {
                    shelf.moveCurrent(list.count - 1);
                } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter || event.key === Qt.Key_Space) {
                    if (list.currentIndex >= 0 && list.currentIndex < list.count) {
                        shelf.activated(list.currentIndex);
                    }
                } else if (event.key === Qt.Key_Menu || (event.key === Qt.Key_F10 && (event.modifiers
                                                                                      & Qt.ShiftModifier))) {
                    const item = list.currentItem;
                    if (item && list.currentIndex >= 0 && list.currentIndex < list.count) {
                        shelf.contextMenuRequested(list.currentIndex, item, item.width / 2, item.height / 2);
                    }
                } else {
                    return;
                }
                event.accepted = true;
            }

            NumberAnimation {
                id: scrollAnimation

                target: list
                property: "contentX"
                duration: Theme.motionBase
                easing.type: Theme.easeOut
            }
        }

        // ListView emits countChanged only at its next layout: follow the model's own row signals too.
        Connections {
            function onRowsRemoved() {
                shelf.clampCurrent();
            }

            function onRowsInserted() {
                shelf.clampCurrent();
            }

            function onModelReset() {
                shelf.clampCurrent();
            }

            target: list.model
            ignoreUnknownSignals: true
        }

        // Wheel: Shift + wheel and horizontal deltas scroll the shelf; a plain vertical wheel is left to the page.
        MouseArea {
            objectName: "shelfWheelArea"
            anchors.fill: list
            acceptedButtons: Qt.NoButton
            onWheel: wheel => {
                // One wheel notch (QWheelEvent: 120 units) scrolls by one item; touchpads give pixels.
                const notch = (shelf.itemWidth + Theme.posterGap) / 120;
                const dx = wheel.pixelDelta.x !== 0 ? wheel.pixelDelta.x : wheel.angleDelta.x * notch;
                const dy = wheel.pixelDelta.y !== 0 ? wheel.pixelDelta.y : wheel.angleDelta.y * notch;
                let delta = 0;
                if (wheel.modifiers & Qt.ShiftModifier) {
                    delta = dy !== 0 ? dy : dx;
                } else if (Math.abs(wheel.angleDelta.x) > Math.abs(wheel.angleDelta.y)) {
                    delta = dx;
                } else {
                    wheel.accepted = false;
                    return;
                }
                scrollAnimation.stop();
                list.contentX = Math.max(shelf.minContentX, Math.min(list.contentX - delta, shelf.maxContentX));
            }
        }

        ShelfArrow {
            id: leftArrow

            objectName: "shelfArrowLeft"
            x: Theme.shelfArrowInset
            iconName: "chevron-left"
            shown: shelf.arrowsActive && shelf.canScrollLeft
            //% "Scroll left"
            Accessible.name: qsTrId("scroll_left")
            onClicked: shelf.scrollBy(-list.width * Theme.shelfPageFraction)
        }

        ShelfArrow {
            id: rightArrow

            objectName: "shelfArrowRight"
            x: track.width - rightArrow.width - Theme.shelfArrowInset
            iconName: "chevron-right"
            shown: shelf.arrowsActive && shelf.canScrollRight
            //% "Scroll right"
            Accessible.name: qsTrId("scroll_right")
            onClicked: shelf.scrollBy(list.width * Theme.shelfPageFraction)
        }
    }

    // Round edge arrow (proto.css .rail-arrow): mouse only, the keyboard has Left / Right.
    component ShelfArrow: ControlBase {
        id: arrow

        property string iconName: ""
        property bool shown: false

        y: list.y + Theme.shelfPaddingTop + (shelf.itemHeight - arrow.height) / 2
        z: 2
        implicitWidth: Theme.shelfArrowSize
        implicitHeight: Theme.shelfArrowSize
        focusPolicy: Qt.NoFocus
        Accessible.focusable: false
        opacity: arrow.shown ? 1 : 0
        visible: arrow.opacity > 0
        enabled: arrow.shown

        Behavior on opacity {
            NumberAnimation {
                duration: Theme.motionBase
            }
        }

        // shadow-1 under the round button (proto.css .rail-arrow).
        background: Item {
            ElevationShadow {
                anchors.fill: disc
                source: disc
                level: 1
            }

            Rectangle {
                id: disc

                anchors.fill: parent
                radius: width / 2
                color: arrow.hot ? Theme.colorBgSurface3 : Theme.colorShelfArrowBg
                border.width: Theme.borderWidth
                border.color: Theme.colorBorder
            }
        }

        contentItem: Item {
            AppIcon {
                anchors.centerIn: parent
                name: arrow.iconName
                size: Theme.iconSizeMd
            }
        }
    }

    Component {
        id: posterDelegate

        Poster {
            id: posterItem

            required property int index
            required property var model

            objectName: "shelfPoster"
            width: shelf.itemWidth
            height: shelf.itemHeight
            title: posterItem.model.title ?? ""
            kind: posterItem.model.kind ?? "movie"
            posterUrl: posterItem.model.posterUrl ?? ""
            year: posterItem.model.year ?? 0
            watched: posterItem.model.watched ?? false
            progress: posterItem.model.progress ?? 0
            available: posterItem.model.available ?? true
            matchPending: posterItem.model.matchPending ?? false
            showFocus: list.activeFocus && posterItem.ListView.isCurrentItem
            onActivated: {
                list.currentIndex = posterItem.index;
                shelf.activated(posterItem.index);
            }
            onContextMenuRequested: (x, y) => {
                list.currentIndex = posterItem.index;
                shelf.contextMenuRequested(posterItem.index, posterItem, x, y);
            }
        }
    }

    Component {
        id: cardDelegate

        ContinueCard {
            id: cardItem

            required property int index
            required property var model

            objectName: "shelfCard"
            width: shelf.itemWidth
            height: shelf.itemHeight
            title: cardItem.model.title ?? ""
            imageUrl: cardItem.model.imageUrl ?? ""
            season: cardItem.model.season ?? 0
            episode: cardItem.model.episode ?? 0
            upNext: cardItem.model.upNext ?? false
            minutesLeft: cardItem.model.minutesLeft ?? 0
            progress: cardItem.model.progress ?? 0
            available: cardItem.model.available ?? true
            showFocus: list.activeFocus && cardItem.ListView.isCurrentItem
            onActivated: {
                list.currentIndex = cardItem.index;
                shelf.activated(cardItem.index);
            }
            onContextMenuRequested: (x, y) => {
                list.currentIndex = cardItem.index;
                shelf.contextMenuRequested(cardItem.index, cardItem, x, y);
            }
        }
    }
}
