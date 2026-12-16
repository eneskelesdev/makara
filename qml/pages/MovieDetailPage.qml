// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import Makara

// Movie details (S-04, US-007): header with backdrop, poster, facts and overview, "Play" or "Resume (01:12:40)" +
// "Start over" (a saved position of an unwatched movie), the "…" menu, and the file's facts below. Data, playback
// and the watched mark come from `Details` (DetailsViewModel). "Fix match" only tells that it was chosen (T-030).
// Router.openMovie(id) sets itemId.
AppPage {
    id: page

    // Library id of the movie (Router.openMovie).
    property real itemId: 0
    // There is no Details without an AppContext (tools, QML loaded on its own).
    readonly property MovieDetailModel movie: Details ? Details.movie : null
    readonly property bool valid: !!page.movie && page.movie.valid
    readonly property bool resumable: page.valid && !page.movie.watched && page.movie.savedPosition > 0
    readonly property bool offline: page.valid && page.movie.fileId > 0 && !page.movie.available
    readonly property alias detailHeader: header
    readonly property alias moreMenu: moreMenu

    signal fixMatchRequested(real movieId)

    function load() {
        if (page.movie)
            page.movie.load(page.itemId);
    }

    objectName: "moviePage"
    title: {
        if (page.valid)
        return page.movie.title;
        //% "Movie"
        return qsTrId("movie");
    }
    titleVisible: !page.valid
    transparentTopBar: page.valid
    Component.onCompleted: page.load()
    // Back from the player: the saved position may have changed.
    T.StackView.onActivating: page.load()

    header: DetailHeader {
        id: header

        objectName: "detailHeader"
        width: page.width
        height: header.implicitHeight
        visible: page.valid
        pageHeight: page.height
        compact: page.compact
        gutter: page.gutter
        title: page.valid ? page.movie.title : ""
        kind: "movie"
        posterUrl: page.valid ? page.movie.posterUrl : ""
        backdropUrl: page.valid ? page.movie.backdropUrl : ""
        available: !page.offline
        watched: page.valid && page.movie.watched
        overview: page.valid ? page.movie.overview : ""
        meta: {
            Fmt.revision;
            const parts = [];
            if (!page.valid)
            return parts;
            // A year is not a quantity: no digit grouping.
            if (page.movie.year > 0)
            parts.push(String(page.movie.year));
            if (page.movie.runtimeMin > 0)
            parts.push(Fmt.durationMinutes(page.movie.runtimeMin));
            if (page.movie.genres.length > 0)
            parts.push(page.movie.genres.join(", ")); // i18n-allow: list separator, the same in TR and EN
            return parts;
        }
        rating: {
            Fmt.revision;
            return page.valid && page.movie.rating > 0 ? Fmt.decimal(page.movie.rating, 1) : "";
        }
        badges: [
            Badge {
                objectName: "detailOfflineBadge"
                visible: page.offline
                variant: "offline"
                iconName: "unplug"
                text: {
                    if (page.valid && page.movie.folderStatus === "missingOnDisk")
                        //% "Folder not found on disk"
                        return qsTrId("st_missing");
                    //% "%1 not connected"
                    return qsTrId("not_connected_on").arg(page.valid ? page.movie.diskName : "");
                }
            },
            Badge {
                objectName: "detailWatchedBadge"
                visible: page.valid && page.movie.watched
                variant: "watched"
                iconName: "check"
                //% "Watched"
                text: qsTrId("watched")
            }
        ]
        onBackClicked: Router.back()

        Flow {
            width: header.infoWidth
            spacing: Theme.space3

            AppButton {
                id: playButton

                objectName: "detailPlay"
                focus: true
                variant: "primary"
                size: "lg"
                iconName: "play"
                enabled: page.valid && page.movie.fileId > 0
                text: {
                    if (!page.resumable) {
                        //% "Play"
                        return qsTrId("play");
                    }
                    //% "Resume (%1)"
                    return qsTrId("resume_at").arg(Fmt.clock(page.movie.savedPosition));
                }
                onClicked: Details.playMovie(page.resumable)
            }

            AppButton {
                objectName: "detailStartOver"
                visible: page.resumable
                variant: "secondary"
                size: "lg"
                iconName: "rotate-ccw"
                //% "Start over"
                text: qsTrId("start_over")
                onClicked: Details.playMovie(false)
            }

            IconButton {
                id: moreButton

                objectName: "detailMore"
                size: Theme.controlHeightLg
                iconName: "ellipsis"
                highlighted: moreMenu.visible
                //% "More"
                text: qsTrId("more")
                onClicked: moreMenu.popup(moreButton, 0, moreButton.height + Theme.space2)
            }
        }

        WatchProgress {
            position: page.resumable ? page.movie.savedPosition : 0
            duration: page.valid ? page.movie.duration : 0
        }
    }

    ContextMenu {
        id: moreMenu

        actions: [
            {
                id: "watched",
                iconName: page.valid && page.movie.watched ? "eye-off" : "check",
                //% "Mark as unwatched"
                text: page.valid && page.movie.watched ? qsTrId("mark_unwatched") :
                                                         //% "Mark as watched"
                                                         qsTrId("mark_watched")
            },
            {
                id: "fixMatch",
                iconName: "link",
                //% "Fix match"
                text: qsTrId("fix_match")
            }
        ]
        onTriggered: actionId => {
            if (actionId === "watched")
            Details.markMovieWatched(!page.movie.watched);
            else
            page.fixMatchRequested(page.itemId);
        }
    }

    EmptyState {
        width: page.contentColumn.width
        visible: !page.valid
        iconName: "film"
        //% "This item is no longer in the library"
        title: qsTrId("item_gone")
    }

    GridLayout {
        id: facts

        objectName: "detailFacts"
        width: Math.min(Theme.factsMaxWidth, page.contentColumn.width)
        visible: page.valid && page.movie.fileId > 0
        columns: 2
        columnSpacing: Theme.factsColumnGap
        rowSpacing: Theme.factsRowGap

        FactName {
            //% "File"
            text: qsTrId("file")
        }

        FactValue {
            objectName: "factFile"
            mono: true
            text: page.valid ? page.movie.fileName : ""
        }

        FactName {
            visible: factResolution.visible
            //% "Resolution"
            text: qsTrId("resolution")
        }

        FactValue {
            id: factResolution

            objectName: "factResolution"
            visible: text !== ""
            text: page.valid ? page.movie.resolution : ""
        }

        FactName {
            //% "Folder"
            text: qsTrId("folder")
        }

        FactValue {
            objectName: "factFolder"
            mono: true
            text: page.valid ? page.movie.folderPath : ""
        }

        FactName {
            //% "Disk"
            text: qsTrId("disk")
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.space2

            AppText {
                objectName: "factDisk"
                Layout.maximumWidth: facts.width / 2
                text: page.valid ? page.movie.diskName : ""
                color: Theme.colorTextSecondary
                font.pixelSize: Theme.typeCaptionSize
            }

            Rectangle {
                Layout.preferredWidth: Theme.statusDotSize
                Layout.preferredHeight: Theme.statusDotSize
                radius: width / 2
                color: factStatus.color
            }

            AppText {
                id: factStatus

                objectName: "factStatus"
                Layout.fillWidth: true
                color: page.offline ? Theme.colorOffline : Theme.colorSuccess
                font.pixelSize: Theme.typeCaptionSize
                text: {
                    switch (page.valid ? page.movie.folderStatus : "") {
                        case "online":
                        //% "Connected"
                        return qsTrId("st_online");
                        case "missingOnDisk":
                        //% "Folder not found on disk"
                        return qsTrId("st_missing");
                        case "duplicateUuid":
                        //% "Disk ID conflict"
                        return qsTrId("st_dup");
                        default:
                        //% "Not connected"
                        return qsTrId("st_offline");
                    }
                }
            }
        }
    }

    component FactName: AppText {
        Layout.alignment: Qt.AlignTop
        color: Theme.colorTextTertiary
        font.pixelSize: Theme.typeCaptionSize
    }

    component FactValue: AppText {
        property bool mono: false

        Layout.fillWidth: true
        color: Theme.colorTextSecondary
        font.family: mono ? Theme.fontFamilyMono : Theme.fontFamilyUi
        font.pixelSize: Theme.typeCaptionSize
        wrapMode: Text.WrapAnywhere
    }
}
