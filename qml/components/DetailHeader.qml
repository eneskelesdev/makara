// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Makara

// Header of the detail pages (S-04, S-05; proto.css .detail-hero): backdrop image (without one the surface-2 ->
// bg-base gradient) under the two scrims, the Back button, the poster and on its right the badges, title, facts,
// overview and the page's own content (buttons, progress). 68 % of the page height, or more when the text needs it.
// An offline item has the flat veil over the backdrop and the poster (US-021).
Item {
    id: header

    property real pageHeight: 0
    property bool compact: true
    property int gutter: Theme.pageGutterSm
    property string title: ""
    // "movie" | "series"
    property string kind: "movie"
    property string posterUrl: ""
    property string backdropUrl: ""
    property bool available: true
    property bool watched: false
    property string overview: ""
    // 0 = the whole overview.
    property int overviewMaxLines: 0
    property int trim: 0
    property alias meta: metaRow.parts
    property alias rating: metaRow.rating
    property alias badges: badgeRow.data
    default property alias content: extra.data
    readonly property alias infoWidth: info.width
    readonly property bool backdropShown: header.backdropUrl !== "" && backdrop.status !== Image.Error

    signal backClicked

    implicitHeight: Math.max(Math.round(header.pageHeight * Theme.detailHeightRatio) - header.trim, Math.max(poster.height,
                                                                                                             info.height)
                             + Theme.topbarHeight + Theme.space12 + Theme.space8)
    Accessible.role: Accessible.Grouping
    Accessible.name: header.title

    Rectangle {
        objectName: "detailFallback"
        anchors.fill: parent
        visible: !header.backdropShown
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

        objectName: "detailBackdrop"
        anchors.fill: parent
        source: header.backdropUrl
        visible: header.backdropShown
        asynchronous: true
        cache: true
        fillMode: Image.PreserveAspectCrop
    }

    Rectangle {
        objectName: "detailVeil"
        anchors.fill: parent
        visible: !header.available
        color: Theme.colorOfflineVeil
    }

    Rectangle {
        anchors.fill: parent
        gradient: Theme.scrimLeft
    }

    Rectangle {
        anchors.fill: parent
        gradient: Theme.scrimBottom
    }

    IconButton {
        objectName: "detailBack"
        x: header.gutter - Theme.space2
        y: Theme.topbarHeight + Theme.space3
        z: 1
        iconName: "arrow-left"
        //% "Back"
        text: [qsTrId("back"), "(Esc)"].join(" ") // i18n-allow: name of the key
        onClicked: header.backClicked()
    }

    Poster {
        id: poster

        objectName: "detailPoster"
        x: header.gutter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Theme.space8
        width: header.compact ? Theme.detailPosterWidthSm : Theme.detailPosterWidth
        height: Math.round(poster.width * Theme.posterRatio)
        // A picture here, not a button.
        enabled: false
        captionEnabled: false
        title: header.title
        kind: header.kind
        posterUrl: header.posterUrl
        available: header.available
        watched: header.watched
    }

    Column {
        id: info

        anchors.left: poster.right
        anchors.leftMargin: Theme.space8
        anchors.bottom: poster.bottom
        width: Math.min(Theme.detailInfoMaxWidth, header.width - info.x - header.gutter)
        spacing: Theme.space3

        Row {
            id: badgeRow

            // Without a visible badge it is 0 px wide and the column leaves it out.
            spacing: Theme.metaRowGap
        }

        AppText {
            objectName: "detailTitle"
            width: info.width
            text: header.title
            font.pixelSize: header.compact ? Theme.typeHeroSizeSm : Theme.typeHeroSize
            font.weight: Theme.fontWeightBlack
            font.letterSpacing: Theme.letterSpacingTight
            lineHeight: header.compact ? Theme.typeHeroLineSm : Theme.typeHeroLine
            lineHeightMode: Text.FixedHeight
            wrapMode: Text.Wrap
            maximumLineCount: Theme.heroTitleMaxLines
            Accessible.role: Accessible.Heading
        }

        MetaRow {
            id: metaRow

            objectName: "detailMeta"
            width: info.width
        }

        AppText {
            objectName: "detailOverview"
            width: Math.min(info.width, Theme.heroOverviewMaxWidth)
            visible: header.overview !== ""
            text: header.overview
            color: Theme.colorTextSecondary
            lineHeight: Theme.typeBodyLine
            lineHeightMode: Text.FixedHeight
            wrapMode: Text.Wrap
            maximumLineCount: header.overviewMaxLines > 0 ? header.overviewMaxLines : undefined
        }

        // The buttons stand 20 px below the overview.
        Column {
            id: extra

            width: info.width
            topPadding: Theme.space5 - info.spacing
            spacing: Theme.space4
        }
    }
}
