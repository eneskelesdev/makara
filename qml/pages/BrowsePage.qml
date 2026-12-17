// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import Makara

// Movies / TV Shows grid (S-03, US-006; s03-browse): every movie or every series as a 2:3 poster with its title and
// year underneath, the count next to the title ("12 movies") and the sort select ("Title (A–Z)" by default, "Recently
// added", "Year"; remembered for the session by the page's GridModel in `Browse`). Watched / partly watched / offline
// / pending states come from Poster (US-017, US-021). While the grid's first fill runs a skeleton grid shows; an empty
// library shows "No movies yet" / "No TV shows yet" with "Manage folders" (Settings > Library).
//
// Columns follow the width: as many as fit at the poster width (148 compact / 184 wide) plus the 16 px gap, the
// posters widen to fill the row and keep 2:3. The GridView is the page's scroller (AppPage.flickable), so only the
// rows in view have delegates (2,000 items; delegates are reused, the rounded-corner mask is one per grid). The page
// head scrolls with the grid (its header).
//
// Keyboard (NFR-11): the grid is one Tab stop; arrows move the current poster (Up / Down by a row), Home / End,
// Page Up / Page Down by a screen; Enter / Return / Space open the detail page; Esc goes back (shell). A new tab
// opens the grid at the top; detail -> Back returns to this page instance with its scroll position and current poster.
// Genre mode (US-028): the movies and series of one TMDB genre, with a Back button before the title ("12 titles").
// Search mode (US-029): the titles that contain `Browse.searchQuery`, sorted by title (no sort select); without any
// "No results for ..." with a hint.
AppPage {
    id: page

    // movies | series | genre | search (Router.openBrowse)
    property string mode: "movies"
    // TMDB genre id or search query.
    property string argument: ""
    // The page's grid (nullptr until its first fill and without an AppContext).
    readonly property GridModel gridModel: {
        if (!Browse)
        return null;
        if (page.mode === "movies")
        return Browse.movies;
        if (page.mode === "series")
        return Browse.series;
        if (page.mode === "genre")
        return Browse.genre;
        if (page.mode === "search")
        return Browse.results;
        return null;
    }
    readonly property bool loading: !!Browse && !page.gridModel
    readonly property int count: page.gridModel ? page.gridModel.count : 0
    readonly property bool empty: !page.loading && page.count === 0
    readonly property alias grid: grid
    readonly property alias sortMenu: head.sortMenu
    // Grid geometry: columns of at least the poster width plus the gap; the posters fill the row.
    readonly property int minPosterWidth: page.compact ? Theme.posterWidthSm : Theme.posterWidthLg
    readonly property int availableWidth: Math.max(0, page.width - 2 * page.gutter)
    readonly property int columns: Math.max(1, Math.floor((page.availableWidth + Theme.posterGap) / (
                                                              page.minPosterWidth + Theme.posterGap)))
    readonly property int cellWidth: Math.floor((page.availableWidth + Theme.posterGap) / page.columns)
    readonly property int posterWidth: page.cellWidth - Theme.posterGap
    readonly property int posterHeight: Math.round(page.posterWidth * Theme.posterRatio)
    readonly property int cellHeight: page.posterHeight + Theme.gridUnderGap + Theme.gridUnderTitleLine
                                      + Theme.gridUnderSubLine + Theme.gridRowGap

    // Opens the detail page of the poster at `row` (nothing for a pending item).
    function activate(row: int) {
        if (row < 0 || row >= grid.count)
            return;
        grid.currentIndex = row;
        Browse.open(page.mode, row);
    }

    function applySort(sort: int) {
        if (!page.gridModel || page.gridModel.sort === sort)
            return;
        page.gridModel.sort = sort;
        grid.currentIndex = grid.count > 0 ? 0 : -1;
        page.scrollTo(page.minContentY);
    }

    readonly property real minContentY: grid.originY - grid.topMargin
    readonly property real maxContentY: Math.max(page.minContentY, grid.originY + grid.contentHeight
                                                 + grid.bottomMargin - grid.height)

    // Scrolls the grid to `y` (contentY, clamped), smoothly unless Motion.reduced.
    function scrollTo(y: real) {
        const target = Math.max(page.minContentY, Math.min(y, page.maxContentY));
        scrollAnimation.stop();
        if (Motion.reduced || target === grid.contentY) {
            grid.contentY = target;
            return;
        }
        scrollAnimation.to = target;
        scrollAnimation.start();
    }

    function scrollTarget(): real {
        return scrollAnimation.running ? scrollAnimation.to : grid.contentY;
    }

    // Top of the grid area not covered by the top bar, in content coordinates.
    function viewTop(contentY: real): real {
        return contentY + Theme.topbarHeight + Theme.space4;
    }

    // Scrolls the current poster fully into view (below the top bar, with room for its focus ring).
    function ensureCurrentVisible() {
        const item = grid.currentItem;
        if (!item)
            return;
        const from = page.scrollTarget();
        const top = item.y - Theme.focusRingOffset - Theme.focusRingWidth;
        const bottom = item.y + page.posterHeight + Theme.focusRingOffset + Theme.focusRingWidth + Theme.space4;
        if (top < page.viewTop(from))
            page.scrollTo(top - Theme.topbarHeight - Theme.space4);
        else if (bottom > from + grid.height)
            page.scrollTo(bottom - grid.height);
    }

    function moveCurrent(index: int) {
        if (grid.count === 0)
            return;
        grid.currentIndex = Math.max(0, Math.min(index, grid.count - 1));
        page.ensureCurrentVisible();
    }

    // Rows per screen (Page Up / Page Down).
    function pageRows(): int {
        return Math.max(1, Math.floor((grid.height - Theme.topbarHeight) / page.cellHeight));
    }

    objectName: "browsePage"
    title: {
        switch (page.mode) {
            case "series":
            //% "TV Shows"
            return qsTrId("nav_series");
            case "search":
            //% "Results for “%1”"
            return qsTrId("search_results_for").arg(Browse ? Browse.searchQuery : "");
            case "genre":
            return Browse ? Browse.genreName : "";
            default:
            //% "Movies"
            return qsTrId("nav_movies");
        }
    }
    titleVisible: false
    flickable: grid
    Connections {
        function onSearchQueryChanged() {
            if (page.mode !== "search")
                return;
            grid.currentIndex = grid.count > 0 ? 0 : -1;
            scrollAnimation.stop();
            grid.contentY = page.minContentY;
        }

        target: Browse
    }
    Component.onCompleted: {
        if (Browse)
        Browse.load(page.mode, page.argument);
    }

    body: [
        // One rounded-corner mask for every poster of the grid (Poster.sharedMask).
        PosterMask {
            id: gridMask

            width: page.posterWidth
            height: page.posterHeight
        },
        // The head scrolls with the grid (it sits on the grid's header space). Outside the grid and before it, so
        // the Tab order is top bar -> sort select -> grid; drawn above it (z) so the select gets its clicks, while the
        // wheel and drags on the rest of the head fall through to the grid.
        BrowseHead {
            id: head

            z: 1
            x: page.gutter
            y: (grid.headerItem ? grid.headerItem.y : 0) - grid.contentY
        },
        GridView {
            id: grid

            // At the start of the scroll range (kept when the head's height changes).
            property bool atStart: true

            function returnToStart() {
                if (grid.atStart)
                    grid.contentY = page.minContentY;
            }

            objectName: "browseGrid"
            x: page.gutter
            width: page.availableWidth + Theme.posterGap
            height: parent ? parent.height : 0
            cellWidth: page.cellWidth
            cellHeight: page.cellHeight
            model: page.gridModel
            bottomMargin: Theme.space12
            boundsBehavior: Flickable.StopAtBounds
            // Delegates leave the grid's x range only by the hover scale; above and below lies the window edge.
            clip: false
            reuseItems: true
            activeFocusOnTab: grid.count > 0 || grid.activeFocus
            keyNavigationEnabled: false
            highlightFollowsCurrentItem: false
            highlightRangeMode: GridView.NoHighlightRange
            Accessible.role: Accessible.List
            Accessible.name: page.title
            onContentYChanged: grid.atStart = grid.contentY <= page.minContentY + 0.5
            onOriginYChanged: Qt.callLater(grid.returnToStart)
            onActiveFocusChanged: {
                if (!grid.activeFocus || grid.count === 0)
                    return;
                // The focus comes to a poster in view: the current one, or the first visible one after mouse
                // scrolling.
                const current = grid.currentItem;
                const view = page.scrollTarget();
                if (!current || current.y + page.posterHeight <= page.viewTop(view) || current.y >= view
                        + grid.height) {
                    const first = grid.indexAt(page.cellWidth / 2, page.viewTop(view) + 1);
                    grid.currentIndex = first >= 0 ? first : 0;
                }
                page.ensureCurrentVisible();
            }
            Keys.onPressed: event => {
                                if (event.key === Qt.Key_Right) {
                                    page.moveCurrent(grid.currentIndex + 1);
                                } else if (event.key === Qt.Key_Left) {
                                    page.moveCurrent(grid.currentIndex - 1);
                                } else if (event.key === Qt.Key_Down) {
                                    if (grid.currentIndex + page.columns < grid.count)
                                    page.moveCurrent(grid.currentIndex + page.columns);
                                    else if (Math.floor(grid.currentIndex / page.columns) < Math.floor((grid.count - 1)
                                                                                                       / page.columns))
                                    page.moveCurrent(grid.count - 1); // the last row is shorter
                                } else if (event.key === Qt.Key_Up) {
                                    if (grid.currentIndex - page.columns >= 0)
                                    page.moveCurrent(grid.currentIndex - page.columns);
                                } else if (event.key === Qt.Key_PageDown) {
                                    page.moveCurrent(grid.currentIndex + page.pageRows() * page.columns);
                                } else if (event.key === Qt.Key_PageUp) {
                                    page.moveCurrent(grid.currentIndex - page.pageRows() * page.columns);
                                } else if (event.key === Qt.Key_Home) {
                                    page.moveCurrent(0);
                                } else if (event.key === Qt.Key_End) {
                                    page.moveCurrent(grid.count - 1);
                                } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter || event.key
                                           === Qt.Key_Space) {
                                    page.activate(grid.currentIndex);
                                } else {
                                    return;
                                }
                                event.accepted = true;
                            }

            T.ScrollBar.vertical: AppScrollBar {
                parent: grid.parent
                x: grid.parent ? grid.parent.width - width : 0
                y: Theme.topbarHeight
                height: grid.height - Theme.topbarHeight
            }

            NumberAnimation {
                id: scrollAnimation

                target: grid
                property: "contentY"
                duration: Theme.motionBase
                easing.type: Theme.easeOut
            }

            header: Item {
                width: grid.width
                height: head.height
            }

            footer: Item {
                width: grid.width
                height: page.loading ? skeletonGrid.height + Theme.space12 : page.empty ? emptyState.height
                                                                                          + Theme.emptyPadding : 0

                SkeletonGrid {
                    id: skeletonGrid

                    visible: page.loading
                }

                EmptyState {
                    id: emptyState

                    y: Theme.emptyPadding - Theme.pageHeadBottom
                    width: page.availableWidth
                    visible: page.empty
                    iconName: page.mode === "search" ? "search" : page.mode === "series" ? "tv" : "film"
                    title: {
                        if (page.mode === "search") {
                            //% "No results for “%1”"
                            return qsTrId("no_results_for").arg(Browse ? Browse.searchQuery : "");
                        }
                        if (page.mode === "series") {
                            //% "No TV shows yet"
                            return qsTrId("no_series");
                        }
                        if (page.mode === "genre")
                            return page.title;
                        //% "No movies yet"
                        return qsTrId("no_movies");
                    }
                    text: {
                        if (page.mode === "search") {
                            //% "Try spelling the title differently. Search ignores accents."
                            return qsTrId("no_results_hint");
                        }
                        //% "They will appear here as your library folders are scanned."
                        return qsTrId("no_items_hint");
                    }
                    //% "Manage folders"
                    actionText: page.mode !== "search" ? qsTrId("manage_folders") : ""
                    actionIconName: "folder"
                    onActionTriggered: Router.openSettings("library")
                }
            }

            delegate: Item {
                id: cell

                required property int index
                required property var model

                objectName: "gridCell"
                width: page.cellWidth
                height: page.cellHeight
                z: poster.raised ? 1 : 0

                Poster {
                    id: poster

                    objectName: "gridPoster"
                    width: page.posterWidth
                    height: page.posterHeight
                    title: cell.model.title ?? ""
                    kind: cell.model.kind ?? "movie"
                    posterUrl: cell.model.posterUrl ?? ""
                    year: cell.model.year ?? 0
                    watched: cell.model.watched ?? false
                    progress: cell.model.progress ?? 0
                    available: cell.model.available ?? true
                    matchPending: cell.model.matchPending ?? false
                    captionEnabled: false
                    sharedMask: gridMask
                    showFocus: grid.activeFocus && cell.GridView.isCurrentItem
                    onActivated: page.activate(cell.index)
                }

                Column {
                    objectName: "gridUnder"
                    y: poster.height + Theme.gridUnderGap
                    width: poster.width
                    opacity: poster.available ? 1 : Theme.gridOfflineTextOpacity

                    AppText {
                        objectName: "gridTitle"
                        width: parent.width
                        text: poster.title
                        font.pixelSize: Theme.typeLabelSize
                        font.weight: Theme.fontWeightSemibold
                        lineHeight: Theme.gridUnderTitleLine
                        lineHeightMode: Text.FixedHeight
                    }

                    AppText {
                        objectName: "gridYear"
                        width: parent.width
                        // A year is not a quantity: no digit grouping. Unknown: an empty line keeps the rows even.
                        text: poster.year > 0 ? String(poster.year) : ""
                        color: Theme.colorTextTertiary
                        font.pixelSize: Theme.typeCaptionSize
                        lineHeight: Theme.gridUnderSubLine
                        lineHeightMode: Text.FixedHeight
                    }
                }
            }
        }
    ]

    // Page head (proto.css .page-head): h1 title, count, and the sort select on the right; below the top bar.
    component BrowseHead: Item {
        id: headItem

        readonly property alias sortMenu: sortSelect

        width: page.availableWidth
        height: Theme.topbarHeight + Theme.space8 + headRow.height + Theme.pageHeadBottom

        Item {
            id: headRow

            y: Theme.topbarHeight + Theme.space8
            width: parent.width
            height: Math.max(titleText.height, sortSelect.visible ? sortSelect.height : 0, backButton.visible
                             ? backButton.height : 0)

            IconButton {
                id: backButton

                objectName: "browseBack"
                anchors.verticalCenter: parent.verticalCenter
                visible: page.mode === "genre"
                iconName: "arrow-left"
                //% "Back"
                text: qsTrId("back")
                onClicked: Router.back()
            }

            AppText {
                id: titleText

                readonly property real start: backButton.visible ? backButton.width + Theme.pageHeadGap : 0
                readonly property real room: headRow.width - titleText.start - (countText.visible
                                                                                ? countText.implicitWidth
                                                                                  + Theme.pageHeadGap : 0) - (
                                                 sortSelect.visible ? sortSelect.width + Theme.pageHeadGap : 0)

                objectName: "pageTitle"
                x: titleText.start
                anchors.verticalCenter: parent.verticalCenter
                width: Math.max(0, Math.min(titleText.implicitWidth, titleText.room))
                text: page.title
                font.pixelSize: Theme.typeH1Size
                font.weight: Theme.fontWeightBold
                font.letterSpacing: Theme.letterSpacingTight
                lineHeight: Theme.typeH1Line
                lineHeightMode: Text.FixedHeight
                Accessible.role: Accessible.Heading
            }

            AppText {
                id: countText

                objectName: "countText"
                x: titleText.x + titleText.width + Theme.pageHeadGap
                anchors.baseline: titleText.baseline
                visible: page.count > 0
                text: {
                    if (page.mode === "series") {
                        //% "%Ln shows"
                        return qsTrId("series_count", page.count);
                    }
                    if (page.mode === "genre" || page.mode === "search") {
                        //% "%Ln titles"
                        return qsTrId("title_count", page.count);
                    }
                    //% "%Ln movies"
                    return qsTrId("movie_count", page.count);
                }
                color: Theme.colorTextTertiary
                font.pixelSize: Theme.typeLabelSize
            }

            SortMenu {
                id: sortSelect

                objectName: "sortSelect"
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                visible: page.count > 0 && page.mode !== "search"
                currentSort: page.gridModel ? page.gridModel.sort : GridModel.ByTitle
                onSortSelected: sort => page.applySort(sort)
            }
        }
    }

    // Loading placeholder (proto.css: skeleton cells of the grid): poster, title and year bars.
    component SkeletonGrid: Grid {
        objectName: "skeletonGrid"
        columns: page.columns
        columnSpacing: Theme.posterGap
        rowSpacing: Theme.gridRowGap
        Accessible.ignored: true

        Repeater {
            model: Theme.gridSkeletonCount

            Column {
                width: page.posterWidth

                Skeleton {
                    width: page.posterWidth
                    height: page.posterHeight
                }

                Item {
                    width: 1
                    height: Theme.gridSkeletonTitleTop
                }

                Skeleton {
                    width: Math.round(page.posterWidth * Theme.gridSkeletonTitleFraction)
                    height: Theme.gridSkeletonTitleHeight
                }

                Item {
                    width: 1
                    height: Theme.gridSkeletonGap
                }

                Skeleton {
                    width: Math.round(page.posterWidth * Theme.gridSkeletonSubFraction)
                    height: Theme.gridSkeletonSubHeight
                }
            }
        }
    }
}
