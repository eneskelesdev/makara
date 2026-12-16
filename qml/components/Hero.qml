// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Makara

// Featured item at the top of Home (S-02 "öne çıkan alan", proto.css .hero): backdrop image (or, without one, a
// surface-2 -> bg-base gradient; docs/03-design.md rule 8), the two scrim gradients, and bottom-left the title (hero
// type, smaller below 1440 px), year, a three-line overview and "Play" / "Details". The item watched last has a
// "Continue watching" line above the title, "Resume" instead of "Play" and its progress below. Shows
// `Library.homeHero`; what the buttons do is the page's business (playClicked / detailsClicked). No blur, no text on
// the image itself.
Item {
    id: hero

    // See HomeHero (HomeViewModel.h).
    property homeHero item
    property bool compact: true
    property int gutter: Theme.pageGutterSm
    readonly property bool backdropShown: hero.item.backdropUrl !== "" && backdrop.status !== Image.Error
    readonly property alias backdrop: backdrop
    readonly property alias titleText: titleText
    readonly property alias overviewText: overviewText
    readonly property alias playButton: playButton
    readonly property alias detailsButton: detailsButton

    signal playClicked
    signal detailsClicked

    Accessible.role: Accessible.Grouping
    Accessible.name: titleText.text

    Rectangle {
        objectName: "heroFallback"
        anchors.fill: parent
        visible: !hero.backdropShown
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
        id: backdrop

        objectName: "heroBackdrop"
        anchors.fill: parent
        source: hero.item.backdropUrl
        visible: hero.backdropShown
        asynchronous: true
        cache: true
        fillMode: Image.PreserveAspectCrop
    }

    Rectangle {
        objectName: "scrimLeft"
        anchors.fill: parent
        gradient: Theme.scrimLeft
    }

    Rectangle {
        objectName: "scrimBottom"
        anchors.fill: parent
        gradient: Theme.scrimBottom
    }

    Column {
        id: body

        objectName: "heroBody"
        x: hero.gutter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Theme.space10
        width: Math.min(Theme.heroBodyMaxWidth, hero.width * (hero.compact ? Theme.heroBodyWidthRatioSm :
                                                                             Theme.heroBodyWidthRatio))

        Row {
            objectName: "heroKicker"
            visible: hero.item.continuing
            spacing: Theme.space2
            bottomPadding: Theme.space2

            AppIcon {
                anchors.verticalCenter: kickerText.verticalCenter
                name: "clock"
                size: Theme.iconSizeSm
                color: Theme.colorAccent
            }

            AppText {
                id: kickerText

                //% "Continue watching"
                text: qsTrId("continue_watching")
                color: Theme.colorAccent
                font.pixelSize: Theme.typeCaptionSize
                font.weight: Theme.fontWeightSemibold
                lineHeight: Theme.typeCaptionLine
                lineHeightMode: Text.FixedHeight
            }
        }

        AppText {
            id: titleText

            objectName: "heroTitle"
            width: body.width
            text: hero.item.title
            font.pixelSize: hero.compact ? Theme.typeHeroSizeSm : Theme.typeHeroSize
            font.weight: Theme.fontWeightBlack
            font.letterSpacing: Theme.letterSpacingTight
            lineHeight: hero.compact ? Theme.typeHeroLineSm : Theme.typeHeroLine
            lineHeightMode: Text.FixedHeight
            wrapMode: Text.Wrap
            maximumLineCount: Theme.heroTitleMaxLines
        }

        Item {
            width: 1
            height: Theme.space3
        }

        Row {
            spacing: Theme.metaGap
            visible: hero.item.year > 0 || !hero.item.available

            OfflineBadge {
                visible: !hero.item.available
            }

            AppText {
                objectName: "heroYear"
                anchors.verticalCenter: parent.verticalCenter
                visible: hero.item.year > 0
                // A year is not a count: no group separator (Fmt.count would write "2.019").
                text: hero.item.year > 0 ? String(hero.item.year) : ""
                color: Theme.colorTextSecondary
                font.pixelSize: Theme.typeCaptionSize
                lineHeight: Theme.typeCaptionLine
                lineHeightMode: Text.FixedHeight
            }
        }

        Item {
            width: 1
            height: Theme.space3
            visible: overviewText.visible
        }

        AppText {
            id: overviewText

            objectName: "heroOverview"
            width: Math.min(body.width, Theme.heroOverviewMaxWidth)
            visible: overviewText.text !== ""
            text: hero.item.overview
            color: Theme.colorTextSecondary
            lineHeight: Theme.typeBodyLine
            lineHeightMode: Text.FixedHeight
            wrapMode: Text.Wrap
            // In a small window the two extra lines of a continued item take the room of one line, of two under a
            // title that wraps.
            maximumLineCount: Theme.heroOverviewMaxLines - (hero.compact && hero.item.continuing ? Math.min(titleText.lineCount,
                                                                                                            2) : 0)
        }

        Item {
            width: 1
            height: Theme.space5
        }

        Row {
            spacing: Theme.space3

            AppButton {
                id: playButton

                objectName: "heroPlay"
                variant: "primary"
                size: "lg"
                iconName: "play"
                text: {
                    Fmt.revision;
                    if (hero.item.episode > 0) {
                        const label = hero.item.position > 0 ?
                                  //% "Resume · S%1 E%2"
                                  qsTrId("resume_ep") :
                                  //% "Play · S%1 E%2"
                                  qsTrId("play_ep");
                        return label.arg(Fmt.count(hero.item.season)).arg(Fmt.count(hero.item.episode));
                    }
                    if (hero.item.position > 0) {
                        //% "Resume (%1)"
                        return qsTrId("resume_at").arg(Fmt.clock(hero.item.position));
                    }
                    //% "Play"
                    return qsTrId("play");
                }
                onClicked: hero.playClicked()
            }

            AppButton {
                id: detailsButton

                objectName: "heroDetails"
                variant: "secondary"
                size: "lg"
                iconName: "info"
                // A pending item has no detail page yet.
                visible: !hero.item.pending
                //% "Details"
                text: qsTrId("details")
                onClicked: hero.detailsClicked()
            }
        }

        Item {
            width: 1
            height: Theme.space4
            visible: heroProgress.visible
        }

        WatchProgress {
            id: heroProgress

            objectName: "heroProgress"
            position: hero.item.position
            duration: hero.item.duration
        }
    }
}
