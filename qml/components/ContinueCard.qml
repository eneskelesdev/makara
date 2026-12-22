// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Effects
import Makara

// 16:9 "Continue watching" card (proto.css .land-item; s10-components, s02-home): still / backdrop image (without one
// the surface-2 -> base gradient, docs/03-design.md QML rule 8), title and a second line over a bottom shade,
// full-width progress line, play hint on hover / focus, "…" button top right (opens the
// context menu; there is no right click), offline veil + "Not connected" badge left of that button (US-021).
// Size from the shelf: 264 x 149 compact, 300 x 169 wide (Theme.landscapeCardWidth*, Theme.landscapeRatio).
// Second line: "S2 E5 · 18 min left" (episode), "Up next: S3 E1" (next episode), "52 min left" (movie).
// Keyboard: like Poster, the shelf moves `showFocus` and handles Enter and the Menu key.
Item {
    id: card

    property string title: ""
    // file:// URL of the still / backdrop; "" = gradient.
    property string imageUrl: ""
    // Episode numbers; season 0 = a movie.
    property int season: 0
    property int episode: 0
    // The next episode (not started): "Up next: S3 E1".
    property bool upNext: false
    property int minutesLeft: 0
    // 0-1
    property real progress: 0
    property bool available: true
    property bool showFocus: false
    readonly property bool hovered: mouseArea.containsMouse || moreButton.hovered
    readonly property bool raised: card.hovered || card.showFocus
    readonly property bool imageShown: card.imageUrl !== "" && image.status === Image.Ready
    readonly property alias image: image
    readonly property alias moreButton: moreButton
    readonly property string subtitle: {
        Fmt.revision;
        if (card.upNext) {
            //% "Up next: S%1 E%2"
            return qsTrId("cw_next").arg(Fmt.count(card.season)).arg(Fmt.count(card.episode));
        }
        //% "%1 min left"
        const left = qsTrId("min_left").arg(Fmt.count(card.minutesLeft));
        if (card.season <= 0)
        return left;
        const separator = " · "; // i18n-allow: separator of the two parts (s02-home), the same in TR and EN
        //% "S%1 E%2"
        return qsTrId("cw_ep").arg(Fmt.count(card.season)).arg(Fmt.count(card.episode)) + separator + left;
    }

    signal activated
    // At (x, y) in the card's coordinates.
    signal contextMenuRequested(real x, real y)

    // The menu below the "…" button.
    function requestMenu() {
        const at = moreButton.mapToItem(card, 0, moreButton.height);
        card.contextMenuRequested(at.x, at.y);
    }

    implicitWidth: Theme.landscapeCardWidth
    implicitHeight: Math.round(card.width * Theme.landscapeRatio)
    z: card.raised ? 1 : 0
    Accessible.role: Accessible.Button
    Accessible.name: {
        const parts = [card.title, card.subtitle];
        if (!card.available) {
            //% "Not connected"
            parts.push(qsTrId("not_connected"));
        }
        return parts.join(", "); // i18n-allow: list separator, the same in TR and EN
    }
    Accessible.focused: card.showFocus
    Accessible.onPressAction: card.activated()

    // Below the frame, so that the "…" button on it gets its own clicks.
    MouseArea {
        id: mouseArea

        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: card.activated()
    }

    Item {
        id: frame

        objectName: "cardFrame"
        anchors.fill: parent
        scale: card.hovered && !Motion.reduced ? Theme.posterHoverScale : 1

        Behavior on scale {
            NumberAnimation {
                duration: Theme.motionBase
                easing.type: Theme.easeOut
            }
        }

        Loader {
            objectName: "cardShadow"
            anchors.fill: face
            active: card.hovered
            sourceComponent: HoverShadow {
                radius: Theme.radiusSm
            }
        }

        Item {
            id: face

            anchors.fill: parent
            layer.enabled: true
            layer.smooth: true
            layer.effect: MultiEffect {
                maskEnabled: true
                maskSource: faceMask
                maskThresholdMin: 0.5
                maskSpreadAtMin: 1.0
            }

            Rectangle {
                objectName: "cardFallback"
                anchors.fill: parent
                visible: !card.imageShown
                gradient: Gradient {
                    GradientStop {
                        position: 0.0
                        color: Theme.colorBgSurface2
                    }
                    GradientStop {
                        position: 1.0
                        color: Theme.colorBgBase
                    }
                }
            }

            Image {
                id: image

                objectName: "cardImage"
                anchors.fill: parent
                source: card.imageUrl
                visible: card.imageShown
                asynchronous: true
                cache: true
                fillMode: Image.PreserveAspectCrop
                sourceSize.width: card.width
                sourceSize.height: card.height
            }

            Skeleton {
                objectName: "cardSkeleton"
                anchors.fill: parent
                radius: 0
                visible: card.imageUrl !== "" && image.status === Image.Loading
            }

            Rectangle {
                anchors.fill: parent
                gradient: Theme.cardShade
            }

            Rectangle {
                objectName: "offlineVeil"
                anchors.fill: parent
                visible: !card.available
                color: Theme.colorOfflineVeil
            }

            Rectangle {
                objectName: "playHint"
                anchors.centerIn: parent
                width: Theme.playHintSize
                height: Theme.playHintSize
                radius: width / 2
                color: Theme.colorPlayHintBg
                border.width: Theme.playHintBorder
                border.color: Theme.colorPlayHintRing
                opacity: card.raised ? 1 : 0
                visible: opacity > 0

                Behavior on opacity {
                    NumberAnimation {
                        duration: Theme.motionBase
                        easing.type: Theme.easeOut
                    }
                }

                AppIcon {
                    anchors.centerIn: parent
                    name: "play"
                    size: Theme.iconSizeLg
                }
            }

            Column {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.leftMargin: Theme.cardTextInset
                anchors.rightMargin: Theme.cardTextInset
                anchors.bottomMargin: Theme.cardTextBottom

                AppText {
                    objectName: "cardTitle"
                    width: parent.width
                    text: card.title
                    font.pixelSize: Theme.typeLabelSize
                    font.weight: Theme.fontWeightSemibold
                    lineHeight: Theme.typeLabelLine
                    lineHeightMode: Text.FixedHeight
                }

                AppText {
                    objectName: "cardSubtitle"
                    width: parent.width
                    text: card.subtitle
                    color: Theme.colorTextSecondary
                    font.pixelSize: Theme.typeCaptionSize
                    lineHeight: Theme.typeCaptionLine
                    lineHeightMode: Text.FixedHeight
                }
            }

            OfflineBadge {
                anchors.top: parent.top
                anchors.right: parent.right
                anchors.topMargin: Theme.posterBadgeInset + (Theme.iconButtonSizeSm - height) / 2
                anchors.rightMargin: Theme.posterBadgeInset + Theme.iconButtonSizeSm + Theme.space2
                visible: !card.available
            }

            ProgressLine {
                objectName: "cardProgress"
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                visible: card.progress > 0
                value: card.progress
                rounded: false
                trackColor: Theme.colorCardProgressTrack
            }
        }

        Rectangle {
            id: faceMask

            anchors.fill: face
            radius: Theme.radiusSm
            antialiasing: true
            visible: false
            layer.enabled: true
        }

        FocusRing {
            radius: Theme.radiusSm
            shown: card.showFocus
        }

        IconButton {
            id: moreButton

            objectName: "cardMore"
            anchors.top: parent.top
            anchors.right: parent.right
            anchors.margins: Theme.posterBadgeInset
            size: Theme.iconButtonSizeSm
            iconSize: Theme.iconSizeSm
            iconName: "ellipsis"
            // The shelf is the Tab stop; its Menu key opens the same menu.
            focusPolicy: Qt.NoFocus
            Accessible.focusable: false
            //% "More"
            text: qsTrId("more")
            onClicked: card.requestMenu()
        }
    }
}
