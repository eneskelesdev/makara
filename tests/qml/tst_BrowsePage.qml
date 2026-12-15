// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import Makara
import MakaraTest

// T-019 (US-006, US-017, US-021): the Movies / TV Shows grids in the real shell on the fake service graph
// (TestAppContext). Skeleton while the first fill runs, counts ("N movies" / "N shows", one poster per series), the
// sort select by mouse and keyboard (applied at once, remembered per page for the session), columns and the 2:3 ratio
// at 1024 and 1920, watched / partly watched / offline / pending posters, the empty states with "Manage folders",
// keyboard navigation (arrows, Home / End, Enter opens the detail page, Esc goes back), Back keeps the scroll position
// and the current poster, a tab change opens the grid at the top, and no cut-off text in Turkish and English.
Item {
    id: root

    width: 1024
    height: 640

    AppShell {
        id: shell

        anchors.fill: parent
        focus: true
    }

    TestCase {
        id: testCase

        function current() {
            tryCompare(shell.stack, "busy", false);
            return shell.stack.currentItem;
        }

        function openGrid(mode) {
            verify(Router.openBrowse(mode));
            const page = current();
            compare(page.objectName, "browsePage");
            tryVerify(() => !page.loading, 5000, mode + " grid not filled");
            tryCompare(page.grid, "count", page.gridModel.count);
            wait(20);
            return page;
        }

        function cellAt(page, index) {
            page.grid.positionViewAtIndex(index, GridView.Contain);
            const item = page.grid.itemAtIndex(index);
            verify(item !== null, "no grid cell " + index);
            return item;
        }

        function posterAt(page, index) {
            return findChild(cellAt(page, index), "gridPoster");
        }

        function titles(page) {
            const out = [];
            for (let i = 0; i < page.grid.count; ++i)
                out.push(posterAt(page, i).title);
            page.grid.positionViewAtBeginning();
            return out;
        }

        function folder() {
            const id = TestEnv.addLibraryFolder("lib/Arsiv");
            verify(id > 0);
            return id;
        }

        function rectIn(item, target) {
            const p = item.mapToItem(target, 0, 0);
            return {
                left: p.x,
                right: p.x + item.width,
                top: p.y,
                bottom: p.y + item.height
            };
        }

        name: "BrowsePage"
        when: windowShown

        function init() {
            LanguageManager.setLanguage("en");
            root.width = 1024;
            root.height = 640;
            TestEnv.clearLibrary();
            TestEnv.clearVolumes();
            TestEnv.refreshLibrary();
            for (const model of [Browse.movies, Browse.series]) {
                if (model)
                    model.sort = GridModel.ByTitle;
            }
            Router.start("");
            current();
            shell.forceActiveFocus();
        }

        function cleanupTestCase() {
            TestEnv.clearLibrary();
            TestEnv.refreshLibrary();
            LanguageManager.setLanguage("en");
            Router.start("");
        }

        // Runs first (alphabetical order): the very first fill of the session shows the skeleton grid.
        function test_a_skeletonWhileTheFirstFillRuns() {
            compare(Browse.movies, null, "the movie grid was filled before this test");
            const id = testCase.folder();
            verify(TestEnv.addShelfItem(id, "movie", "Alpha", 2001, 10) > 0);
            verify(Router.openBrowse("movies"));
            const page = shell.stack.currentItem;
            verify(page.loading);
            compare(page.count, 0);
            page.grid.forceLayout();
            const skeleton = findChild(page, "skeletonGrid");
            verify(skeleton !== null, "no skeleton grid");
            verify(skeleton.visible);
            compare(skeleton.columns, page.columns);
            verify(skeleton.height > page.posterHeight);
            verify(findChild(page, "emptyTitle") === null || !findChild(page, "emptyTitle").visible,
                   "empty state while loading");
            verify(!page.sortMenu.visible);

            tryVerify(() => !page.loading);
            compare(page.count, 1);
            tryCompare(skeleton, "visible", false);
            // Back on the page later: no skeleton any more (the grid stays filled for the session).
            Router.goHome();
            verify(Router.openBrowse("movies"));
            verify(!shell.stack.currentItem.loading);
        }

        function test_countsAndOnePosterPerSeries() {
            const id = testCase.folder();
            verify(TestEnv.addShelfItem(id, "movie", "Alpha", 2001, 10) > 0);
            verify(TestEnv.addShelfItem(id, "movie", "Beta", 2002, 20) > 0);
            verify(TestEnv.addShelfItem(id, "pendingMovie", "Gamma", 2003, 30) > 0);
            verify(TestEnv.addShelfItem(id, "unmatched", "Nope", 0, 40) > 0);
            verify(TestEnv.addShelfItem(id, "series", "Show One", 2010, 50) > 0);
            verify(TestEnv.addShelfItem(id, "series", "Show Two", 2011, 60) > 0);
            verify(TestEnv.addShelfItem(id, "pendingSeries", "Show Two", 0, 70) > 0); // joins "Show Two"
            TestEnv.refreshLibrary();

            let page = testCase.openGrid("movies");
            compare(page.count, 3);
            compare(testCase.titles(page), ["Alpha", "Beta", "Gamma"]);
            const count = findChild(page, "countText");
            verify(count.visible);
            compare(count.text, qsTrId("movie_count", 3));
            compare(count.text, "3 movies");
            compare(findChild(page, "pageTitle").text, qsTrId("nav_movies"));

            page = testCase.openGrid("series");
            compare(page.count, 2);
            compare(testCase.titles(page), ["Show One", "Show Two"]);
            compare(findChild(page, "countText").text, qsTrId("series_count", 2));
            compare(findChild(page, "pageTitle").text, qsTrId("nav_series"));

            LanguageManager.setLanguage("tr");
            compare(findChild(page, "countText").text, "2 dizi");
            page = testCase.openGrid("movies");
            compare(findChild(page, "countText").text, "3 film");
        }

        function test_columnsAndRatio_data() {
            return [
                        {
                            tag: "1024",
                            width: 1024,
                            height: 640,
                            columns: 5,
                            minWidth: Theme.posterWidthSm,
                            gutter: Theme.pageGutterSm
                        },
                        {
                            tag: "1920",
                            width: 1920,
                            height: 1080,
                            columns: 9,
                            minWidth: Theme.posterWidthLg,
                            gutter: Theme.pageGutterLg
                        }
                    ];
        }

        function test_columnsAndRatio(data) {
            verify(TestEnv.buildLibrary(testCase.folder(), 24, 0));
            TestEnv.refreshLibrary();
            root.width = data.width;
            root.height = data.height;
            const page = testCase.openGrid("movies");
            compare(page.count, 24);
            compare(page.columns, data.columns);
            compare(page.gutter, data.gutter);
            verify(page.posterWidth >= data.minWidth);
            compare(page.cellWidth, page.posterWidth + Theme.posterGap);
            // One row holds `columns` posters, the next poster starts the second row.
            const first = testCase.cellAt(page, 0);
            const last = testCase.cellAt(page, data.columns - 1);
            const next = testCase.cellAt(page, data.columns);
            compare(last.y, first.y);
            verify(next.y > first.y);
            compare(next.x, first.x);
            for (const index of [0, data.columns - 1, data.columns]) {
                const poster = testCase.posterAt(page, index);
                verify(Math.abs(poster.height / poster.width - 1.5) < 0.01, data.tag + ": poster " + index + " is "
                       + poster.width + " x " + poster.height);
                const r = testCase.rectIn(poster, root);
                verify(r.left >= data.gutter - 0.5, data.tag + ": poster leaves the left gutter");
                verify(r.right <= data.width - data.gutter + 0.5, data.tag + ": poster " + index
                       + " leaves the right gutter (" + r.right + ")");
            }
            // The title row lines up with the grid.
            const title = findChild(page, "pageTitle");
            compare(testCase.rectIn(title, root).left, data.gutter);
            const sort = page.sortMenu;
            verify(Math.abs(testCase.rectIn(sort, root).right - (data.width - data.gutter)) <= 1);
        }

        // The sort select: mouse and keyboard, applied at once, remembered per page when the page is opened again.
        function test_sortMenu() {
            const id = testCase.folder();
            verify(TestEnv.addShelfItem(id, "movie", "Alpha", 2005, 30) > 0);
            verify(TestEnv.addShelfItem(id, "movie", "Beta", 1999, 10) > 0);
            verify(TestEnv.addShelfItem(id, "movie", "Gamma", 2010, 20) > 0);
            verify(TestEnv.addShelfItem(id, "series", "Show B", 2001, 40) > 0);
            verify(TestEnv.addShelfItem(id, "series", "Show A", 2002, 50) > 0);
            TestEnv.refreshLibrary();

            let page = testCase.openGrid("movies");
            compare(testCase.titles(page), ["Alpha", "Beta", "Gamma"]);
            const select = page.sortMenu;
            verify(select.visible);
            compare(findChild(select, "sortLabel").text, qsTrId("sort"));
            compare(findChild(select, "sortValue").text, qsTrId("sort_title"));
            compare(select.Accessible.name, qsTrId("sort") + " " + qsTrId("sort_title"));

            mouseClick(select);
            const menu = select.menu;
            tryCompare(menu, "opened", true);
            compare(menu.count, 3);
            const labels = [qsTrId("sort_title"), qsTrId("sort_added"), qsTrId("sort_year")];
            for (let i = 0; i < 3; ++i) {
                compare(menu.itemAt(i).text, labels[i]);
                compare(findChild(menu.itemAt(i), "sortCheck").visible, i === 0);
                compare(menu.itemAt(i).Accessible.checked, i === 0);
            }
            mouseClick(menu.itemAt(1));
            tryCompare(menu, "visible", false);
            compare(page.gridModel.sort, GridModel.ByRecent);
            compare(findChild(select, "sortValue").text, qsTrId("sort_added"));
            compare(testCase.titles(page), ["Alpha", "Gamma", "Beta"]);

            // Keyboard: Space opens the menu on the current choice, Down + Return chooses "Year"; the focus returns.
            select.forceActiveFocus(Qt.TabFocusReason);
            verify(findChild(select, "focusRing").visible);
            keyClick(Qt.Key_Space);
            tryCompare(menu, "opened", true);
            compare(menu.currentIndex, 1);
            keyClick(Qt.Key_Down);
            keyClick(Qt.Key_Return);
            tryCompare(menu, "visible", false);
            compare(page.gridModel.sort, GridModel.ByYear);
            compare(testCase.titles(page), ["Gamma", "Alpha", "Beta"]);
            tryVerify(() => select.activeFocus, 2000, "focus not back on the select");
            // Esc closes the menu without navigating back.
            keyClick(Qt.Key_Space);
            tryCompare(menu, "opened", true);
            keyClick(Qt.Key_Escape);
            tryCompare(menu, "visible", false);
            compare(current(), page);

            // The series page keeps its own choice (title); the movie page remembers "Year" when opened again.
            page = testCase.openGrid("series");
            compare(page.gridModel.sort, GridModel.ByTitle);
            compare(testCase.titles(page), ["Show A", "Show B"]);
            Router.goHome();
            page = testCase.openGrid("movies");
            compare(page.gridModel.sort, GridModel.ByYear);
            compare(findChild(page.sortMenu, "sortValue").text, qsTrId("sort_year"));
            compare(testCase.titles(page), ["Gamma", "Alpha", "Beta"]);
        }

        // Watched check, progress line, offline veil + badge (and dimmed text), pending placeholder (US-017, US-021).
        function test_posterStates() {
            const id = testCase.folder();
            const watched = TestEnv.addShelfItem(id, "movie", "A Watched", 2001, 10);
            const partly = TestEnv.addShelfItem(id, "movie", "B Partly", 2002, 20);
            verify(TestEnv.addShelfItem(id, "pendingMovie", "C Pending", 2003, 30) > 0);
            verify(TestEnv.setMoviePlayback(watched, 6000, 6000, true));
            verify(TestEnv.setMoviePlayback(partly, 1500, 6000, false));
            TestEnv.mount("1111-AAAA", TestEnv.path("disk"), "DISK");
            const diskFolder = TestEnv.addVolumeFolder("disk/Filmler");
            verify(diskFolder > 0);
            verify(TestEnv.addShelfItem(diskFolder, "movie", "D Offline", 2004, 40) > 0);
            TestEnv.refreshLibrary();

            const page = testCase.openGrid("movies");
            compare(testCase.titles(page), ["A Watched", "B Partly", "C Pending", "D Offline"]);
            const w = testCase.posterAt(page, 0);
            verify(w.watched);
            verify(findChild(w, "watchedDot").visible);
            verify(!findChild(w, "posterProgress").visible);
            const p = testCase.posterAt(page, 1);
            verify(!findChild(p, "watchedDot").visible);
            verify(findChild(p, "posterProgress").visible);
            verify(Math.abs(p.progress - 0.25) < 0.001);
            const pending = testCase.posterAt(page, 2);
            verify(pending.matchPending);
            verify(findChild(pending, "awaitingBadge").visible);
            // Grid posters show no caption over the image: the title is under it.
            const cell = testCase.cellAt(page, 3);
            const offline = findChild(cell, "gridPoster");
            verify(offline.available);
            verify(!findChild(offline, "offlineVeil").visible);
            compare(findChild(cell, "gridUnder").opacity, 1);
            compare(findChild(cell, "gridTitle").text, "D Offline");
            compare(findChild(cell, "gridYear").text, "2004");

            // The disk goes away: veil + badge on its poster only, the text dimmed (no grayscale).
            verify(TestEnv.unmount(TestEnv.path("disk")));
            tryVerify(() => !offline.available);
            verify(findChild(offline, "offlineVeil").visible);
            compare(findChild(cell, "gridUnder").opacity, Theme.gridOfflineTextOpacity);
            verify(offline.Accessible.name.indexOf(qsTrId("not_connected")) >= 0);
            verify(testCase.posterAt(page, 0).available);

            // Hover: the poster grows, no caption over the image.
            const first = testCase.posterAt(page, 0);
            mouseMove(first, first.width / 2, first.height / 2);
            tryVerify(() => first.raised);
            compare(findChild(first, "posterCaption").opacity, 0);
            mouseMove(root, 1, root.height - 1);

            // A pending poster opens nothing.
            mouseClick(pending);
            compare(current(), page);
            compare(Router.currentPage, Router.Browse);
        }

        function test_emptyStates_data() {
            return [
                        {
                            tag: "movies",
                            mode: "movies",
                            title: "no_movies",
                            icon: "film"
                        },
                        {
                            tag: "series",
                            mode: "series",
                            title: "no_series",
                            icon: "tv"
                        }
                    ];
        }

        function test_emptyStates(data) {
            // Something of the other kind only: this grid stays empty.
            const id = testCase.folder();
            verify(TestEnv.addShelfItem(id, data.mode === "movies" ? "series" : "movie", "Other", 2001, 10) > 0);
            TestEnv.refreshLibrary();
            const page = testCase.openGrid(data.mode);
            compare(page.count, 0);
            verify(page.empty);
            compare(findChild(page, "emptyTitle").text, qsTrId(data.title));
            verify(findChild(page, "emptyTitle").visible);
            compare(findChild(page, "emptyText").text, qsTrId("no_items_hint"));
            const action = findChild(page, "emptyAction");
            verify(action.visible);
            compare(action.text, qsTrId("manage_folders"));
            compare(action.Accessible.name, qsTrId("manage_folders"));
            verify(!page.sortMenu.visible);
            verify(!findChild(page, "countText").visible);
            verify(!page.grid.activeFocusOnTab);
            const r = testCase.rectIn(findChild(page, "emptyTitle"), root);
            verify(r.left >= 0 && r.right <= root.width);
            verify(r.bottom <= root.height, "empty state below the window");

            // Keyboard: Tab reaches "Manage folders", Return opens Settings > Library.
            action.forceActiveFocus(Qt.TabFocusReason);
            verify(findChild(action, "focusRing").visible);
            keyClick(Qt.Key_Return);
            const settings = current();
            compare(settings.objectName, "settingsPage");
            compare(settings.section, "library");
        }

        // Arrows, Home / End and Page Down move the current poster, which stays in view; Enter opens its detail page;
        // Esc comes back to the same page with its scroll position, current poster and keyboard focus.
        function test_keyboardNavigationAndBack() {
            verify(TestEnv.buildLibrary(testCase.folder(), 40, 0));
            TestEnv.refreshLibrary();
            const page = testCase.openGrid("movies");
            const grid = page.grid;
            const columns = page.columns;
            compare(columns, 5);

            // Tab order: top bar -> sort select -> grid.
            findChild(shell.topBar, "navSettings").forceActiveFocus(Qt.TabFocusReason);
            keyClick(Qt.Key_Tab);
            verify(page.sortMenu.activeFocus, "Tab did not reach the sort select");
            keyClick(Qt.Key_Tab);
            verify(grid.activeFocus, "Tab did not reach the grid");
            compare(grid.currentIndex, 0);
            const first = testCase.posterAt(page, 0);
            verify(first.showFocus);
            verify(findChild(first, "focusRing").visible);
            compare(grid.Accessible.name, page.title);

            keyClick(Qt.Key_Right);
            compare(grid.currentIndex, 1);
            verify(!first.showFocus);
            keyClick(Qt.Key_Down);
            compare(grid.currentIndex, 1 + columns);
            keyClick(Qt.Key_Left);
            compare(grid.currentIndex, columns);
            keyClick(Qt.Key_Up);
            compare(grid.currentIndex, 0);
            keyClick(Qt.Key_Left);
            compare(grid.currentIndex, 0);
            keyClick(Qt.Key_Up);
            compare(grid.currentIndex, 0);
            keyClick(Qt.Key_End);
            compare(grid.currentIndex, 39);
            keyClick(Qt.Key_Down);
            compare(grid.currentIndex, 39);
            keyClick(Qt.Key_Home);
            compare(grid.currentIndex, 0);
            keyClick(Qt.Key_PageDown);
            verify(grid.currentIndex >= columns, "Page Down did not move by a screen");
            keyClick(Qt.Key_Home);

            // Down a few rows: the grid scrolls, the current poster stays fully visible below the top bar.
            for (let i = 0; i < 4; ++i)
                keyClick(Qt.Key_Down);
            compare(grid.currentIndex, 4 * columns);
            tryVerify(() => grid.contentY > page.minContentY + 1, 2000, "the grid did not scroll");
            wait(Theme.motionBase + 50);
            const item = grid.currentItem;
            const r = testCase.rectIn(findChild(item, "gridPoster"), root);
            verify(r.top >= Theme.topbarHeight && r.bottom <= root.height, "current poster out of view: " + r.top
                   + " - " + r.bottom);
            const scrolled = grid.contentY;
            const itemId = item.model.itemId;
            verify(itemId > 0);

            keyClick(Qt.Key_Return);
            const detail = current();
            compare(detail.objectName, "moviePage");
            compare(detail.itemId, itemId);
            compare(Router.activeTab, "movies");

            keyClick(Qt.Key_Escape);
            compare(current(), page);
            compare(grid.contentY, scrolled);
            compare(grid.currentIndex, 4 * columns);
            tryVerify(() => grid.activeFocus, 2000, "focus not back on the grid");
            verify(testCase.posterAt(page, 4 * columns).showFocus);

            // Space opens too; the mouse opens the clicked poster.
            keyClick(Qt.Key_Space);
            compare(current().objectName, "moviePage");
            keyClick(Qt.Key_Escape);
            compare(current(), page);
            const clicked = testCase.posterAt(page, 2);
            mouseClick(clicked);
            compare(current().objectName, "moviePage");
            compare(current().itemId, testCase.cellAt(page, 2).model.itemId);
        }

        // Focus by Tab after scrolling with the mouse lands on a poster in view, not on the old current one.
        function test_focusComesToAPosterInView() {
            verify(TestEnv.buildLibrary(testCase.folder(), 60, 0));
            TestEnv.refreshLibrary();
            const page = testCase.openGrid("movies");
            const grid = page.grid;
            grid.contentY = page.minContentY + 6 * page.cellHeight;
            page.sortMenu.forceActiveFocus(Qt.TabFocusReason);
            keyClick(Qt.Key_Tab);
            verify(grid.activeFocus);
            verify(grid.currentIndex >= 5 * page.columns, "current poster " + grid.currentIndex + " is not in view");
            wait(Theme.motionBase + 50);
            const r = testCase.rectIn(findChild(grid.currentItem, "gridPoster"), root);
            verify(r.top >= Theme.topbarHeight && r.bottom <= root.height);
        }

        // A tab change opens a new page at the top; the mouse wheel scrolls the grid.
        function test_tabChangeStartsAtTheTop() {
            verify(TestEnv.buildLibrary(testCase.folder(), 60, 10));
            TestEnv.refreshLibrary();
            let page = testCase.openGrid("movies");
            const old = page;
            // The wheel over the page head scrolls the grid too.
            const title = findChild(page, "pageTitle");
            mouseWheel(title, title.width / 2, title.height / 2, 0, -360);
            tryVerify(() => page.grid.contentY > page.minContentY + 10, 2000, "the wheel did not scroll");
            verify(page.scrolled);
            mouseClick(findChild(shell.topBar, "navSeries"));
            page = current();
            compare(page.mode, "series");
            compare(page.grid.contentY, page.minContentY);
            mouseClick(findChild(shell.topBar, "navMovies"));
            page = current();
            verify(page !== old, "the movie page was reused");
            tryVerify(() => page.count === 60);
            compare(page.grid.contentY, page.minContentY);
            compare(page.grid.currentIndex, 0);
            verify(!page.scrolled);
        }

        function test_textsFit_data() {
            return [
                        {
                            tag: "en",
                            language: "en"
                        },
                        {
                            tag: "tr",
                            language: "tr"
                        }
                    ];
        }

        // At the minimum window size the head row's parts fit side by side; only long poster titles elide (with a
        // tool tip, AppText), years and counts never do.
        function test_textsFit(data) {
            LanguageManager.setLanguage(data.language);
            const id = testCase.folder();
            verify(TestEnv.addShelfItem(id, "movie", "A very long movie title that does not fit under the poster", 2001,
                                        10) > 0);
            verify(TestEnv.addShelfItem(id, "movie", "Short", 2002, 20) > 0);
            verify(TestEnv.addShelfItem(id, "series", "Show", 2003, 30) > 0);
            TestEnv.refreshLibrary();
            for (const mode of ["movies", "series"]) {
                const page = testCase.openGrid(mode);
                const title = findChild(page, "pageTitle");
                const count = findChild(page, "countText");
                const sort = page.sortMenu;
                verify(!title.truncated, data.tag + " " + mode + ": title truncated");
                verify(!count.truncated);
                const t = testCase.rectIn(title, root);
                const c = testCase.rectIn(count, root);
                const s = testCase.rectIn(sort, root);
                verify(t.right <= c.left, data.tag + " " + mode + ": title overlaps the count");
                verify(c.right <= s.left, data.tag + " " + mode + ": count overlaps the sort select");
                verify(s.right <= root.width - page.gutter + 1);
                for (const name of ["sortLabel", "sortValue"])
                    verify(!findChild(sort, name).truncated, data.tag + ": " + name + " truncated");
                for (let i = 0; i < page.count; ++i) {
                    const cell = testCase.cellAt(page, i);
                    verify(!findChild(cell, "gridYear").truncated);
                    const under = findChild(cell, "gridTitle");
                    verify(under.width <= findChild(cell, "gridPoster").width);
                    if (under.text.length > 40)
                        verify(under.truncated, "long title not elided");
                }
            }
        }
    }
}
