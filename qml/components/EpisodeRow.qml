// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Effects
import Makara

// One episode of the series page (proto.css .ep; s05-series): number, 16:9 still (placeholder without one), title,
// "Up next" badge, runtime, two lines of overview, watched mark and the "…" button. The next episode has a surface
// background and an accent bar on the left; a partly watched one a progress line on its still; an offline one the veil.
// Keyboard: like Poster, the list moves `showFocus` and handles Enter and the Menu key.
Item {
    id: row

    property int season: 0
    property int episode: 0
    property string title: ""
    property string overview: ""
    property string stillUrl: ""
    // 0 = unknown.
    property int runtimeMin: 0
    property bool watched: false
    // 0-1
    property real progress: 0
    property bool available: true
    property bool isNext: false
    property bool showFocus: false
    property bool menuOpen: false
    property bool compact: true
    readonly property int thumbWidth: row.compact ? Theme.episodeThumbWidthSm : Theme.episodeThumbWidth
    readonly property bool hovered: mouseArea.containsMouse || moreButton.hovered
    readonly property string displayTitle: {
        Fmt.revision;
        if (row.title !== "")
        return row.title;
        //% "S%1 E%2"
        return qsTrId("cw_ep").arg(Fmt.count(row.season)).arg(Fmt.count(row.episode));
    }

    signal activated
    // At (x, y) in the row's coordinates.
    signal contextMenuRequested(real x, real y)

    // The menu below the "…" button (its click, the Menu key).
    function requestMenu() {
        const at = moreButton.mapToItem(row, 0, moreButton.height);
        row.contextMenuRequested(at.x, at.y);
    }

    implicitHeight: Math.round(row.thumbWidth * Theme.landscapeRatio) + 2 * Theme.episodeRowPadding
    Accessible.role: Accessible.ListItem
    Accessible.name: {
        Fmt.revision;
        const parts = [Fmt.count(row.episode), row.displayTitle];
        if (row.isNext)
        parts.push(nextBadge.text);
        if (row.watched) {
            //% "Watched"
            parts.push(qsTrId("watched"));
        } else if (row.progress > 0) {
            //% "%1% watched"
            parts.push(qsTrId("pct_watched").arg(Fmt.count(Math.round(row.progress * 100))));
        }
        if (!row.available) {
            //% "Not connected"
            parts.push(qsTrId("not_connected"));
        }
        return parts.join(", "); // i18n-allow: list separator, the same in TR and EN
    }
    Accessible.focused: row.showFocus
    Accessible.onPressAction: row.activated()

    Rectangle {
        objectName: "episodeBackground"
        anchors.fill: parent
        radius: Theme.radiusMd
        color: row.isNext || row.hovered || row.menuOpen ? Theme.colorBgSurface : "transparent"

        Rectangle {
            objectName: "nextBar"
            visible: row.isNext
            width: Theme.episodeNextBarWidth
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            anchors.topMargin: Theme.radiusMd
            anchors.bottomMargin: Theme.radiusMd
            color: Theme.colorAccent
        }

        FocusRing {
            radius: Theme.radiusMd
            shown: row.showFocus
        }
    }

    MouseArea {
        id: mouseArea

        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        cursorShape: Qt.PointingHandCursor
        onClicked: mouse => {
            if (mouse.button === Qt.RightButton)
            row.contextMenuRequested(mouse.x, mouse.y);
            else
            row.activated();
        }
    }

    AppText {
        id: number

        objectName: "episodeNumber"
        x: Theme.episodeRowPadding
        anchors.verticalCenter: parent.verticalCenter
        width: Theme.episodeNumberWidth
        horizontalAlignment: Text.AlignHCenter
        fontSizeMode: Text.HorizontalFit
        text: String(row.episode)
        color: Theme.colorTextTertiary
        font.pixelSize: Theme.typeH3Size
        font.weight: Theme.fontWeightSemibold
    }

    Item {
        id: thumb

        anchors.left: number.right
        anchors.leftMargin: Theme.space5
        anchors.verticalCenter: parent.verticalCenter
        width: row.thumbWidth
        height: Math.round(row.thumbWidth * Theme.landscapeRatio)
        layer.enabled: true
        layer.smooth: true
        layer.effect: MultiEffect {
            maskEnabled: true
            maskSource: thumbMask
            maskThresholdMin: 0.5
            maskSpreadAtMin: 1.0
        }

        Rectangle {
            objectName: "stillPlaceholder"
            anchors.fill: parent
            visible: still.status !== Image.Ready
            color: Theme.colorBgSurface2

            AppIcon {
                anchors.centerIn: parent
                name: "tv"
                size: Theme.placeholderIconSize
                color: Theme.colorTextTertiary
            }
        }

        Image {
            id: still

            objectName: "episodeStill"
            anchors.fill: parent
            source: row.stillUrl
            asynchronous: true
            cache: true
            fillMode: Image.PreserveAspectCrop
            sourceSize.width: thumb.width
            sourceSize.height: thumb.height
        }

        Rectangle {
            objectName: "offlineVeil"
            anchors.fill: parent
            visible: !row.available
            color: Theme.colorOfflineVeil
        }

        ProgressLine {
            objectName: "episodeProgress"
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            visible: !row.watched && row.progress > 0
            rounded: false
            value: row.progress
            trackColor: Theme.colorCardProgressTrack
        }
    }

    PosterMask {
        id: thumbMask

        anchors.fill: thumb
    }

    Column {
        anchors.left: thumb.right
        anchors.right: side.left
        anchors.leftMargin: Theme.space5
        anchors.rightMargin: Theme.space5
        anchors.verticalCenter: parent.verticalCenter
        spacing: Theme.space1

        Item {
            id: head

            width: parent.width
            height: Theme.typeH3Line

            AppText {
                id: titleText

                readonly property real room: head.width - (nextBadge.visible ? nextBadge.width + Theme.metaGap : 0) - (
                                                 runtimeText.visible ? runtimeText.width + Theme.metaGap : 0)

                objectName: "episodeTitle"
                width: Math.max(0, Math.min(titleText.implicitWidth, titleText.room))
                text: row.displayTitle
                font.pixelSize: Theme.typeH3Size
                font.weight: Theme.fontWeightSemibold
                lineHeight: Theme.typeH3Line
                lineHeightMode: Text.FixedHeight
            }

            Badge {
                id: nextBadge

                objectName: "nextBadge"
                anchors.left: titleText.right
                anchors.leftMargin: Theme.metaGap
                anchors.verticalCenter: parent.verticalCenter
                visible: row.isNext
                variant: "accent"
                //% "Up next"
                text: qsTrId("up_next")
            }

            AppText {
                id: runtimeText

                objectName: "episodeRuntime"
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                visible: row.runtimeMin > 0
                text: {
                    Fmt.revision;
                    return Fmt.durationMinutes(row.runtimeMin);
                }
                color: Theme.colorTextTertiary
                font.pixelSize: Theme.typeCaptionSize
            }
        }

        AppText {
            objectName: "episodeOverview"
            width: parent.width
            visible: row.overview !== ""
            text: row.overview
            color: Theme.colorTextSecondary
            font.pixelSize: Theme.typeCaptionSize
            lineHeight: Theme.episodeOverviewLine
            lineHeightMode: Text.FixedHeight
            wrapMode: Text.Wrap
            maximumLineCount: 2
        }
    }

    Row {
        id: side

        anchors.right: parent.right
        anchors.rightMargin: Theme.episodeRowPadding
        anchors.verticalCenter: parent.verticalCenter
        width: Theme.episodeSideWidth
        layoutDirection: Qt.RightToLeft
        spacing: Theme.space2

        IconButton {
            id: moreButton

            objectName: "episodeMore"
            ghost: true
            // The list is the Tab stop; its Menu key opens the same menu.
            focusPolicy: Qt.NoFocus
            iconName: "ellipsis"
            highlighted: row.menuOpen
            //% "More"
            text: qsTrId("more")
            onClicked: row.requestMenu()
        }

        Rectangle {
            objectName: "watchedDot"
            anchors.verticalCenter: parent.verticalCenter
            width: Theme.watchedDotSize
            height: Theme.watchedDotSize
            radius: width / 2
            visible: row.watched
            color: Theme.colorSuccess

            AppIcon {
                anchors.centerIn: parent
                name: "check"
                size: Theme.watchedDotIconSize
                color: Theme.colorTextOnSuccess
            }
        }
    }
}
