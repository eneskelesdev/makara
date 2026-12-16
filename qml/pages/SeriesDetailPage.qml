// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import Makara

// TV show details (S-05, US-008): header ("Play · S1 E3" / "Resume · S1 E3" for the next episode), season selector and
// the shown season's episodes on disk. Data and playback come from `Details` (DetailsViewModel). Clicking an episode
// plays it; one with a saved position asks first (ResumeChoiceDialog). The menus set the
// watched marks; "Fix match" only tells that it was chosen (T-030). Router.openSeries(id) sets itemId.
//
// The episode ListView is the page's scroller (AppPage.flickable), so long seasons only have delegates for the rows in
// view; the head sits on the list's header space, outside the list (like BrowsePage), so the Tab order is top bar ->
// head -> list. Keyboard: the list is one Tab stop: Up / Down, Home / End, Page Up / Page Down move, Enter / Return /
// Space play, Menu opens the episode's menu, Esc goes back (shell).
AppPage {
    id: page

    // Library id of the show (Router.openSeries).
    property real itemId: 0
    // There is no Details without an AppContext (tools, QML loaded on its own).
    readonly property SeriesDetailModel series: Details ? Details.series : null
    readonly property bool valid: !!page.series && page.series.valid
    readonly property bool offline: page.valid && page.series.episodeCount > 0 && !page.series.available
    readonly property bool resumable: page.valid && page.series.hasNext && page.series.nextPosition > 0
    readonly property alias detailHeader: header
    readonly property alias list: list
    readonly property alias seasonSelector: seasonSelector
    readonly property alias episodeMenu: episodeMenu
    readonly property alias seasonMenu: seasonActionsMenu
    readonly property alias moreMenu: moreMenu
    readonly property alias choiceDialog: choiceDialog
    readonly property real minContentY: list.originY
    readonly property real maxContentY: Math.max(page.minContentY, list.originY + list.contentHeight
                                                 + list.bottomMargin - list.height)

    signal fixMatchRequested(real seriesId)

    function scrollTo(y: real) {
        list.contentY = Math.max(page.minContentY, Math.min(y, page.maxContentY));
    }

    // Scrolls [top, bottom] (list content coordinates) into view, below the top bar.
    function reveal(top: real, bottom: real) {
        if (top < list.contentY + Theme.topbarHeight + Theme.space4)
            page.scrollTo(top - Theme.topbarHeight - Theme.space4);
        else if (bottom > list.contentY + list.height - Theme.space4)
            page.scrollTo(bottom - list.height + Theme.space4);
    }

    // Keyboard focus in the head: back to the top of the page if the item is visible from there (later, once the list
    // has taken over the head's height).
    function revealHead() {
        const item = page.focusedItem;
        let ancestor = item;
        while (ancestor && ancestor !== head)
            ancestor = ancestor.parent;
        if (!page.visible || !ancestor || !list.headerItem)
            return;
        const top = item.mapToItem(head, 0, 0).y + list.headerItem.y;
        if (top + item.height + Theme.space4 <= page.minContentY + list.height)
            page.scrollTo(page.minContentY);
        else
            page.reveal(top, top + item.height);
    }

    function moveCurrent(index: int) {
        if (list.count === 0)
            return;
        list.currentIndex = Math.max(0, Math.min(index, list.count - 1));
        list.positionViewAtIndex(list.currentIndex, ListView.Contain);
        if (list.currentItem)
            page.reveal(list.currentItem.y, list.currentItem.y + list.currentItem.height);
    }

    function selectSeason(season: int) {
        const y = list.contentY;
        page.series.selectedSeason = season;
        list.currentIndex = -1;
        list.forceLayout();
        page.scrollTo(y); // the season bar stays where it was
    }

    function activate(row: var) {
        if (row.savedPosition > 0)
            choiceDialog.ask(row.fileId, row.season, row.episode, row.title, row.savedPosition);
        else
            Details.playEpisode(row.fileId, false);
    }

    objectName: "seriesPage"
    title: {
        if (page.valid)
        return page.series.title;
        //% "TV show"
        return qsTrId("series");
    }
    titleVisible: !page.valid
    transparentTopBar: page.valid
    flickable: list
    Component.onCompleted: {
        if (page.series)
        page.series.load(page.itemId);
    }
    // Back from the player: the watched marks may have changed; the shown season stays.
    T.StackView.onActivating: {
        if (page.series)
        page.series.reload();
    }
    onFocusedItemChanged: Qt.callLater(page.revealHead)

    body: [
        Column {
            id: head

            z: 1
            width: page.width
            y: (list.headerItem ? list.headerItem.y : 0) - list.contentY
            visible: page.valid

            DetailHeader {
                id: header

                objectName: "detailHeader"
                width: page.width
                height: header.implicitHeight
                pageHeight: page.height
                trim: Theme.detailSeriesTrim
                compact: page.compact
                gutter: page.gutter
                title: page.valid ? page.series.title : ""
                kind: "series"
                posterUrl: page.valid ? page.series.posterUrl : ""
                backdropUrl: page.valid ? page.series.backdropUrl : ""
                available: !page.offline
                watched: page.valid && page.series.episodeCount > 0 && page.series.watchedCount
                         === page.series.episodeCount
                overview: page.valid ? page.series.overview : ""
                overviewMaxLines: Theme.heroOverviewMaxLines
                meta: {
                    const parts = [];
                    if (!page.valid)
                        return parts;
                    const first = page.series.firstAirYear;
                    const last = page.series.lastAirYear;
                    // Years are not quantities: no digit grouping.
                    if (first > 0)
                        parts.push(last > first ? first + "–" + last : String(first)); // i18n-allow: year range
                    if (page.series.genres.length > 0)
                        parts.push(page.series.genres.join(", ")); // i18n-allow: list separator, the same in TR and EN
                    const seasons = page.series.seasons.filter(entry => !entry.specials).length;
                    if (seasons > 0) {
                        //% "%Ln seasons"
                        parts.push(qsTrId("season_count", seasons));
                    }
                    return parts;
                }
                badges: [
                    Badge {
                        objectName: "detailOfflineBadge"
                        visible: page.offline
                        variant: "offline"
                        iconName: "unplug"
                        text: {
                            if (page.valid && page.series.folderStatus === "missingOnDisk")
                                //% "Folder not found on disk"
                                return qsTrId("st_missing");
                            //% "%1 not connected"
                            return qsTrId("not_connected_on").arg(page.valid ? page.series.diskName : "");
                        }
                    },
                    Badge {
                        objectName: "detailWatchedCount"
                        visible: page.valid && page.series.episodeCount > 0
                        text: {
                            Fmt.revision;
                            //% "%1/%2 episodes watched"
                            return qsTrId("eps_watched").arg(Fmt.count(page.valid ? page.series.watchedCount : 0)).arg(
                                        Fmt.count(page.valid ? page.series.episodeCount : 0));
                        }
                    }
                ]
                onBackClicked: Router.back()

                Flow {
                    width: header.infoWidth
                    spacing: Theme.space3

                    AppButton {
                        objectName: "detailPlay"
                        focus: true
                        variant: "primary"
                        size: "lg"
                        iconName: "play"
                        visible: page.valid && page.series.hasNext
                        text: {
                            Fmt.revision;
                            if (!page.valid)
                                return "";
                            const label = page.resumable ?
                                      //% "Resume · S%1 E%2"
                                      qsTrId("resume_ep") :
                                      //% "Play · S%1 E%2"
                                      qsTrId("play_ep");
                            return label.arg(Fmt.count(page.series.nextSeason)).arg(Fmt.count(page.series.nextEpisode));
                        }
                        onClicked: Details.playNextEpisode()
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
                    position: page.resumable ? page.series.nextPosition : 0
                    duration: page.valid ? page.series.nextDuration : 0
                    barWidth: Theme.detailSeriesProgressWidth
                    label: {
                        Fmt.revision;
                        //% "S%1 E%2"
                        return page.valid ? qsTrId("cw_ep").arg(Fmt.count(page.series.nextSeason)).arg(Fmt.count(
                                                                                                           page.series.nextEpisode)) :
                                            "";
                    }
                }
            }

            Item {
                objectName: "seasonBar"
                x: page.gutter
                width: page.width - 2 * page.gutter
                height: Theme.space6 + seasonSelector.height + Theme.space4
                visible: list.count > 0

                SeasonSelector {
                    id: seasonSelector

                    objectName: "seasonSelector"
                    y: Theme.space6
                    seasons: page.valid ? page.series.seasons : []
                    currentSeason: page.valid ? page.series.selectedSeason : -1
                    onSeasonSelected: season => page.selectSeason(season)
                }

                AppText {
                    objectName: "seasonEpisodeCount"
                    anchors.left: seasonSelector.right
                    anchors.leftMargin: Theme.space4
                    anchors.verticalCenter: seasonSelector.verticalCenter
                    //% "%Ln episodes"
                    text: qsTrId("ep_count", list.count)
                    color: Theme.colorTextTertiary
                    font.pixelSize: Theme.typeCaptionSize
                }

                IconButton {
                    id: seasonActions

                    objectName: "seasonActions"
                    anchors.right: parent.right
                    anchors.verticalCenter: seasonSelector.verticalCenter
                    iconName: "ellipsis"
                    highlighted: seasonActionsMenu.visible
                    //% "Season options"
                    text: qsTrId("season_actions")
                    onClicked: seasonActionsMenu.popup(seasonActions, seasonActions.width - seasonActionsMenu.width,
                                                       seasonActions.height + Theme.space2)
                }
            }
        },
        ListView {
            id: list

            // At the start of the scroll range (kept when the head's height changes).
            property bool atStart: true

            function returnToStart() {
                if (list.atStart)
                    list.contentY = page.minContentY;
            }

            objectName: "episodeList"
            x: page.gutter
            width: page.width - 2 * page.gutter
            height: parent ? parent.height : 0
            model: page.valid ? page.series.episodes : null
            spacing: Theme.episodeRowGap
            bottomMargin: Theme.space12
            boundsBehavior: Flickable.StopAtBounds
            activeFocusOnTab: list.count > 0
            keyNavigationEnabled: false
            currentIndex: -1
            highlightFollowsCurrentItem: false
            highlightRangeMode: ListView.NoHighlightRange
            Accessible.role: Accessible.List
            Accessible.name: seasonSelector.currentText
            onContentYChanged: list.atStart = list.contentY <= page.minContentY + 0.5
            onOriginYChanged: Qt.callLater(list.returnToStart)
            onActiveFocusChanged: {
                if (!list.activeFocus || list.count === 0)
                    return;
                // The first time on the next episode, if this season has it.
                let index = list.currentIndex;
                for (let i = 0; index < 0 && i < list.count; ++i) {
                    if (page.series.episodes.data(page.series.episodes.index(i, 0), EpisodeListModel.IsNextRole))
                        index = i;
                }
                page.moveCurrent(Math.max(0, index));
            }
            Keys.onPressed: event => {
                                const screen = Math.max(1, Math.floor((list.height - Theme.topbarHeight) / (
                                                                          list.currentItem ? list.currentItem.height :
                                                                                             list.height)));
                                switch (event.key) {
                                    case Qt.Key_Down:
                                    page.moveCurrent(list.currentIndex + 1);
                                    break;
                                    case Qt.Key_Up:
                                    page.moveCurrent(list.currentIndex - 1);
                                    break;
                                    case Qt.Key_PageDown:
                                    page.moveCurrent(list.currentIndex + screen);
                                    break;
                                    case Qt.Key_PageUp:
                                    page.moveCurrent(list.currentIndex - screen);
                                    break;
                                    case Qt.Key_Home:
                                    page.moveCurrent(0);
                                    break;
                                    case Qt.Key_End:
                                    page.moveCurrent(list.count - 1);
                                    break;
                                    case Qt.Key_Return:
                                    case Qt.Key_Enter:
                                    case Qt.Key_Space:
                                    if (list.currentItem && !event.isAutoRepeat)
                                    page.activate((list.currentItem as EpisodeDelegate).model);
                                    break;
                                    case Qt.Key_Menu:
                                    if (list.currentItem)
                                    (list.currentItem as EpisodeDelegate).requestMenu();
                                    break;
                                    default:
                                    return;
                                }
                                event.accepted = true;
                            }

            T.ScrollBar.vertical: AppScrollBar {
                parent: list.parent
                x: list.parent ? list.parent.width - width : 0
                y: Theme.topbarHeight
                height: list.height - Theme.topbarHeight
            }

            header: Item {
                width: list.width
                height: page.valid ? head.height : Theme.topbarHeight + Theme.space8 + gone.height

                EmptyState {
                    id: gone

                    y: Theme.topbarHeight + Theme.space8
                    width: list.width
                    visible: !page.valid
                    iconName: "tv"
                    //% "This item is no longer in the library"
                    title: qsTrId("item_gone")
                }
            }

            delegate: EpisodeDelegate {}
        }
    ]

    ContextMenu {
        id: moreMenu

        actions: [
            {
                id: "fixMatch",
                iconName: "link",
                //% "Fix match"
                text: qsTrId("fix_match")
            }
        ]
        onTriggered: page.fixMatchRequested(page.itemId)
    }

    ContextMenu {
        id: seasonActionsMenu

        actions: [
            {
                id: "seasonWatched",
                iconName: "check",
                //% "Mark season as watched"
                text: qsTrId("mark_season_watched")
            }
        ]
        onTriggered: Details.markSeasonWatched(page.series.selectedSeason)
    }

    // One menu for all rows, opened for `row`.
    ContextMenu {
        id: episodeMenu

        property real fileId: 0
        property bool watched: false
        // The row's data when the menu opened ("Play").
        property var row: null

        function openFor(item: EpisodeDelegate, x: real, y: real) {
            episodeMenu.row = {
                "fileId": item.model.fileId,
                "season": item.model.season,
                "episode": item.model.episode,
                "title": item.model.title,
                "savedPosition": item.model.savedPosition
            };
            episodeMenu.fileId = item.model.fileId;
            episodeMenu.watched = item.model.watched;
            episodeMenu.popup(item, x, y);
        }

        actions: [
            {
                id: "play",
                iconName: "play",
                //% "Play"
                text: qsTrId("play")
            },
            {
                id: "watched",
                iconName: episodeMenu.watched ? "eye-off" : "check",
                //% "Mark as unwatched"
                text: episodeMenu.watched ? qsTrId("mark_unwatched") :
                                            //% "Mark as watched"
                                            qsTrId("mark_watched")
            }
        ]
        onTriggered: actionId => {
            if (actionId === "play") {
                // Later: after the menu gave the focus back.
                Qt.callLater(page.activate, episodeMenu.row);
                return;
            }
            Details.markEpisodeWatched(episodeMenu.fileId, !episodeMenu.watched);
        }
    }

    ResumeChoiceDialog {
        id: choiceDialog

        objectName: "resumeChoice"
        onChosen: (fileId, resume) => Details.playEpisode(fileId, resume)
    }

    component EpisodeDelegate: EpisodeRow {
        id: delegate

        required property int index
        required property var model

        objectName: "episodeRow"
        width: ListView.view ? ListView.view.width : 0
        compact: page.compact
        season: delegate.model.season ?? 0
        episode: delegate.model.episode ?? 0
        title: delegate.model.title ?? ""
        overview: delegate.model.overview ?? ""
        stillUrl: delegate.model.stillUrl ?? ""
        runtimeMin: delegate.model.runtimeMin ?? 0
        watched: delegate.model.watched ?? false
        progress: delegate.model.progress ?? 0
        available: delegate.model.available ?? true
        isNext: delegate.model.isNext ?? false
        showFocus: ListView.isCurrentItem && list.activeFocus
        menuOpen: episodeMenu.visible && episodeMenu.fileId === delegate.model.fileId
        onActivated: {
            list.currentIndex = delegate.index;
            page.activate(delegate.model);
        }
        onContextMenuRequested: (x, y) => episodeMenu.openFor(delegate, x, y)
    }
}
