// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Effects
import Makara

// 2:3 poster (proto.css .poster-item; s10-components "Poster durumları"; docs/03-design.md QML rules 3-5, 7). Width
// from the user, height follows (Theme.posterRatio); corners rounded by Theme.radiusSm (the whole face is clipped).
//   image        the TMDB image; while it loads a pulsing skeleton; none or unreadable -> placeholder poster
//                (surface-2, film / TV icon, title) with "Awaiting match" while `matchPending`
//   hover/focus  scale 1.05 (Theme.motionBase, OutCubic; off when Motion.reduced: only the caption fades), shadow-1
//                while hovered, caption (title + year) over a dark fade; keyboard focus adds the 2 px accent ring
//   watched      green check dot top right; partly watched (`progress` > 0, not watched): progress line at the bottom
//   available    false: flat offline veil + "Not connected" badge bottom left (US-021; no grayscale)
// Accessible.name = title + states ("Orbit 7, Not connected").
// Keyboard: not a Tab stop of its own; the shelf / grid (one Tab stop) moves its current item, sets `showFocus` (also
// told to assistive technology as Accessible.focused) and handles Enter and the Menu key.
Item {
    id: poster

    property string title: ""
    // "movie" | "series"
    property string kind: "movie"
    // file:// URL of the image; "" = placeholder.
    property string posterUrl: ""
    // 0 = unknown (no year in the caption).
    property int year: 0
    property bool watched: false
    // 0-1; shown while not watched.
    property real progress: 0
    // One of the item's folders is online (US-021).
    property bool available: true
    // Not matched yet: placeholder with "Awaiting match"; a click does nothing (no detail page), so no hand cursor.
    property bool matchPending: false
    // Keyboard focus ring (the current poster of a focused shelf).
    property bool showFocus: false
    // false: no caption over the image on hover / focus (the grid shows title and year under the poster).
    property bool captionEnabled: true
    // Rounded-corner mask shared by many posters of the same size (a grid: one mask texture instead of one per
    // poster); an Item with layer.enabled the size of the poster. null: the poster's own mask.
    property Item sharedMask: null
    readonly property bool hovered: mouseArea.containsMouse
    // Hovered or keyboard-focused: scale and caption.
    readonly property bool raised: poster.hovered || poster.showFocus
    readonly property bool placeholderShown: poster.posterUrl === "" || image.status === Image.Error
    readonly property bool loading: !poster.placeholderShown && image.status !== Image.Ready
    readonly property bool progressShown: !poster.watched && poster.progress > 0
    readonly property int progressPercent: Math.round(Math.max(0, Math.min(1, poster.progress)) * 100)
    readonly property alias image: image
    // States in words for Accessible.name (after the title).
    readonly property string statusText: {
        Fmt.revision;
        const parts = [];
        if (!poster.available) {
            //% "Not connected"
            parts.push(qsTrId("not_connected"));
        }
        if (poster.matchPending) {
            //% "Awaiting match"
            parts.push(qsTrId("awaiting_match"));
        }
        if (poster.watched) {
            //% "Watched"
            parts.push(qsTrId("watched"));
        } else if (poster.progressShown) {
            //% "%1% watched"
            parts.push(qsTrId("pct_watched").arg(Fmt.count(poster.progressPercent)));
        }
        return parts.join(", "); // i18n-allow: list separator, the same in TR and EN
    }

    // Click, or Enter on the focused shelf.
    signal activated
    // Right click at (x, y) in the poster's coordinates (the shelf turns it into its own signal; T-027 / T-028 open
    // ContextMenu with the actions).
    signal contextMenuRequested(real x, real y)

    implicitWidth: Theme.posterWidthLg
    implicitHeight: Math.round(poster.width * Theme.posterRatio)
    z: poster.raised ? 1 : 0
    Accessible.role: Accessible.Button
    Accessible.name: {
        if (poster.statusText === "")
        return poster.title;
        return [poster.title, poster.statusText].join(", "); // i18n-allow: list separator, the same in TR and EN
    }
    Accessible.focused: poster.showFocus
    Accessible.onPressAction: poster.activated()

    Item {
        id: frame

        objectName: "posterFrame"
        anchors.fill: parent
        scale: poster.raised && !Motion.reduced ? Theme.posterHoverScale : 1

        Behavior on scale {
            NumberAnimation {
                duration: Theme.motionBase
                easing.type: Theme.easeOut
            }
        }

        Loader {
            objectName: "posterShadow"
            anchors.fill: face
            active: poster.hovered
            sourceComponent: ElevationShadow {
                level: 1
                source: face
            }
        }

        // Everything inside the rounded corners.
        Item {
            id: face

            anchors.fill: parent
            layer.enabled: true
            layer.smooth: true
            // Raised (scaled by Theme.posterHoverScale): the face is drawn at the scaled size, so the hover does not
            // blur it (T-018 review). Otherwise the default (item size x device pixel ratio).
            layer.textureSize: poster.raised && !Motion.reduced ? Qt.size(Math.ceil(face.width * Theme.posterHoverScale
                                                                                    * Screen.devicePixelRatio),
                                                                          Math.ceil(face.height
                                                                                    * Theme.posterHoverScale
                                                                                    * Screen.devicePixelRatio)) :
                                                                  Qt.size(0, 0)
            layer.effect: MultiEffect {
                maskEnabled: true
                maskSource: poster.sharedMask ?? (ownMask.item as Item)
                maskThresholdMin: 0.5
                maskSpreadAtMin: 1.0
            }

            Rectangle {
                anchors.fill: parent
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

            Skeleton {
                objectName: "posterSkeleton"
                anchors.fill: parent
                radius: 0
                visible: poster.loading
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

                    Badge {
                        objectName: "awaitingBadge"
                        anchors.horizontalCenter: parent.horizontalCenter
                        visible: poster.matchPending
                        variant: "neutral"
                        iconName: "clock"
                        //% "Awaiting match"
                        text: qsTrId("awaiting_match")
                    }
                }
            }

            // Offline (US-021, docs/03-design.md QML rule 3): a flat veil, no grayscale.
            Rectangle {
                objectName: "offlineVeil"
                anchors.fill: parent
                visible: !poster.available
                color: Theme.colorOfflineVeil
            }

            Item {
                objectName: "posterCaption"
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: captionText.height + Theme.posterCaptionFade + Theme.posterCaptionPadding
                opacity: poster.raised && poster.captionEnabled ? 1 : 0
                visible: opacity > 0

                Behavior on opacity {
                    NumberAnimation {
                        duration: Theme.motionBase
                        easing.type: Theme.easeOut
                    }
                }

                Rectangle {
                    anchors.fill: parent
                    gradient: Theme.posterCaptionScrim
                }

                Column {
                    id: captionText

                    x: Theme.posterCaptionPadding
                    y: Theme.posterCaptionFade
                    width: parent.width - 2 * Theme.posterCaptionPadding

                    AppText {
                        objectName: "captionTitle"
                        width: parent.width
                        text: poster.title
                        font.pixelSize: Theme.typeLabelSize
                        font.weight: Theme.fontWeightSemibold
                        lineHeight: Theme.posterCaptionTitleLine
                        lineHeightMode: Text.FixedHeight
                    }

                    AppText {
                        objectName: "captionYear"
                        width: parent.width
                        visible: poster.year > 0
                        // A year is not a quantity: no digit grouping.
                        text: String(poster.year)
                        color: Theme.colorTextSecondary
                        font.pixelSize: Theme.typeCaptionSize
                        lineHeight: Theme.typeCaptionLine
                        lineHeightMode: Text.FixedHeight
                    }
                }
            }

            Rectangle {
                objectName: "watchedDot"
                anchors.top: parent.top
                anchors.right: parent.right
                anchors.margins: Theme.posterBadgeInset
                width: Theme.watchedDotSize
                height: Theme.watchedDotSize
                radius: width / 2
                visible: poster.watched
                color: Theme.colorSuccess

                AppIcon {
                    anchors.centerIn: parent
                    name: "check"
                    size: Theme.watchedDotIconSize
                    color: Theme.colorTextOnSuccess
                }
            }

            OfflineBadge {
                anchors.left: parent.left
                anchors.bottom: parent.bottom
                anchors.leftMargin: Theme.posterBadgeInset
                anchors.bottomMargin: poster.progressShown ? Theme.posterOfflineBadgeRaised : Theme.posterBadgeInset
                visible: !poster.available
            }

            ProgressLine {
                objectName: "posterProgress"
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.margins: Theme.posterBadgeInset
                visible: poster.progressShown
                value: poster.progress
                trackColor: Theme.colorPosterProgressTrack
            }
        }

        Loader {
            id: ownMask

            anchors.fill: face
            active: !poster.sharedMask
            sourceComponent: PosterMask {}
        }

        FocusRing {
            radius: Theme.radiusSm
            shown: poster.showFocus
        }
    }

    MouseArea {
        id: mouseArea

        objectName: "posterMouseArea"
        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        cursorShape: poster.matchPending ? Qt.ArrowCursor : Qt.PointingHandCursor
        onClicked: mouse => {
            if (mouse.button === Qt.RightButton)
            poster.contextMenuRequested(mouse.x, mouse.y);
            else
            poster.activated();
        }
    }
}
