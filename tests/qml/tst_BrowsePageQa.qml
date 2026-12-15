// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import Makara
import MakaraTest

// T-019 QA (US-006, US-017, US-021): acceptance criteria of the Movies / TV Shows grids checked independently of the
// developer's tst_BrowsePage. Columns and 2:3 at 1024 / 1280 / 1439 / 1440 / 1920 / 2560 against the prototype's CSS
// grid (repeat(auto-fill, minmax(poster-w, 1fr)), 16 px gap), live re-layout on resize, in-place reload on library
// changes (scroll position, current poster and focus kept), empty <-> filled transitions, sort resets to the top and
// survives detail -> Back, sort menu keyboard details (focus ring back on the select), Esc on the grid goes back, Shift+Tab order, accessible names,
// delegate reuse without stale data, offline series, empty state and sort menu fit in TR / EN at 1024 x 640.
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

        function folder() {
            const id = TestEnv.addLibraryFolder("lib/QaArsiv");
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

        name: "BrowsePageQa"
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
            root.width = 1024;
            root.height = 640;
            Router.start("");
        }

        // CSS grid: n = floor((avail + gap) / (min + gap)), track = (avail - (n - 1) gap) / n.
        function test_columnsMatchThePrototype_data() {
            return [
                        {
                            tag: "1024",
                            width: 1024,
                            height: 640
                        },
                        {
                            tag: "1280",
                            width: 1280,
                            height: 800
                        },
                        {
                            tag: "1439",
                            width: 1439,
                            height: 900
                        },
                        {
                            tag: "1440",
                            width: 1440,
                            height: 900
                        },
                        {
                            tag: "1920",
                            width: 1920,
                            height: 1080
                        },
                        {
                            tag: "2560",
                            width: 2560,
                            height: 1440
                        }
                    ];
        }

        function test_columnsMatchThePrototype(data) {
            verify(TestEnv.buildLibrary(testCase.folder(), 40, 0));
            TestEnv.refreshLibrary();
            root.width = data.width;
            root.height = data.height;
            const page = testCase.openGrid("movies");
            const compact = data.width < Theme.compactBreakpoint;
            const gutter = compact ? Theme.pageGutterSm : Theme.pageGutterLg;
            const minWidth = compact ? Theme.posterWidthSm : Theme.posterWidthLg;
            const avail = data.width - 2 * gutter;
            const cssColumns = Math.floor((avail + Theme.posterGap) / (minWidth + Theme.posterGap));
            const cssTrack = (avail - (cssColumns - 1) * Theme.posterGap) / cssColumns;
            compare(page.columns, cssColumns, data.tag + ": columns");
            verify(Math.abs(page.posterWidth - cssTrack) < 1, data.tag + ": poster " + page.posterWidth + " vs CSS "
                   + cssTrack);
            verify(page.posterWidth >= minWidth);
            // Every poster of the first row: 2:3, inside the gutters, 16 px apart, all on one row.
            let previousRight = -1;
            for (let i = 0; i < cssColumns; ++i) {
                const poster = testCase.posterAt(page, i);
                compare(poster.height, Math.round(poster.width * Theme.posterRatio));
                verify(Math.abs(poster.height / poster.width - 1.5) < 0.01);
                const r = testCase.rectIn(poster, root);
                verify(r.left >= gutter - 0.5 && r.right <= data.width - gutter + 0.5, data.tag + ": poster " + i
                       + " outside the gutters: " + r.left + " - " + r.right);
                if (previousRight >= 0)
                    verify(Math.abs(r.left - previousRight - Theme.posterGap) < 0.5, data.tag + ": gap " + (r.left
                                                                                                            - previousRight));
                previousRight = r.right;
            }
            // Free space at the right edge is less than one column (no missing column).
            verify(data.width - gutter - previousRight < cssColumns, data.tag + ": right edge " + (data.width - gutter
                                                                                                   - previousRight)
                   + " px short");
            const next = testCase.cellAt(page, cssColumns);
            verify(next.y > testCase.cellAt(page, 0).y, data.tag + ": poster " + cssColumns + " not on row 2");
            // Rows: 24 px between the year line and the next poster (proto .grid row gap).
            compare(page.cellHeight - page.posterHeight - Theme.gridUnderGap - Theme.gridUnderTitleLine
                    - Theme.gridUnderSubLine, Theme.gridRowGap);
        }

        // The window is resized while the grid is open: the columns follow at once, 2:3 is kept.
        function test_resizeRelayouts() {
            verify(TestEnv.buildLibrary(testCase.folder(), 30, 0));
            TestEnv.refreshLibrary();
            root.width = 1920;
            root.height = 1080;
            const page = testCase.openGrid("movies");
            compare(page.columns, 9);
            root.width = 1024;
            root.height = 640;
            tryCompare(page, "columns", 5);
            wait(20);
            const p = testCase.posterAt(page, 4);
            compare(p.height, Math.round(p.width * Theme.posterRatio));
            const r = testCase.rectIn(p, root);
            verify(r.right <= root.width - Theme.pageGutterSm + 0.5, "poster 4 leaves the window: " + r.right);
            verify(testCase.cellAt(page, 5).y > testCase.cellAt(page, 0).y);
        }

        // US-006 + task: the grid follows library changes in place: the scroll position, the current poster and the
        // keyboard focus are kept (no reset to the top).
        function test_inPlaceReloadKeepsPositionAndFocus() {
            const id = testCase.folder();
            verify(TestEnv.buildLibrary(id, 80, 0));
            TestEnv.refreshLibrary();
            const page = testCase.openGrid("movies");
            const grid = page.grid;
            page.sortMenu.forceActiveFocus(Qt.TabFocusReason);
            keyClick(Qt.Key_Tab);
            verify(grid.activeFocus);
            for (let i = 0; i < 6; ++i)
                keyClick(Qt.Key_Down);
            wait(Theme.motionBase + 50);
            const index = grid.currentIndex;
            compare(index, 6 * page.columns);
            const itemId = grid.currentItem.model.itemId;
            const y = grid.contentY;
            verify(y > page.minContentY + 100);

            // A movie sorted after everything: nothing moves.
            verify(TestEnv.addShelfItem(id, "movie", "￮ last", 2020, 9000) > 0);
            TestEnv.refreshLibrary();
            tryCompare(page, "count", 81);
            compare(grid.contentY, y, "scroll position lost on an in-place reload");
            compare(grid.currentIndex, index);
            verify(grid.activeFocus, "focus lost on an in-place reload");
            compare(findChild(shell.topBar, "navMovies") !== null, true);

            // A movie sorted first: the current poster stays the same item.
            verify(TestEnv.addShelfItem(id, "movie", "!!! first", 2020, 9001) > 0);
            TestEnv.refreshLibrary();
            tryCompare(page, "count", 82);
            compare(grid.currentItem.model.itemId, itemId, "current poster changed item on an insert above");
            verify(grid.activeFocus);
            verify(Math.abs(grid.contentY - y) <= page.cellHeight, "scroll jumped: " + y + " -> " + grid.contentY);
            verify(findChild(grid.currentItem, "gridPoster").showFocus);
            compare(findChild(page, "countText").text, qsTrId("movie_count", 82));

            // Through the real signal path (FolderService.foldersChanged, coalesced): a second folder.
            const other = TestEnv.addLibraryFolder("lib/QaIkinci");
            verify(other > 0);
            verify(TestEnv.addShelfItem(other, "movie", "￯ later", 2021, 9002) > 0);
            TestEnv.addLibraryFolder("lib/QaUcuncu");
            tryCompare(page, "count", 83, 2000, "the grid did not follow the folder signal");
            compare(grid.currentItem.model.itemId, itemId);
        }

        // Empty -> filled -> empty on the open page (scan results arrive while the grid is shown).
        function test_emptyAndFilledTransitions() {
            let page = testCase.openGrid("movies");
            verify(page.empty);
            verify(findChild(page, "emptyAction").visible);
            const id = testCase.folder();
            verify(TestEnv.addShelfItem(id, "movie", "Alpha", 2001, 10) > 0);
            TestEnv.refreshLibrary();
            tryCompare(page, "count", 1);
            verify(!page.empty);
            verify(!findChild(page, "emptyTitle").visible);
            verify(page.sortMenu.visible);
            verify(findChild(page, "countText").visible);
            compare(findChild(page, "countText").text, qsTrId("movie_count", 1));
            verify(page.grid.activeFocusOnTab);
            TestEnv.clearLibrary();
            TestEnv.refreshLibrary();
            tryCompare(page, "count", 0);
            verify(page.empty);
            verify(findChild(page, "emptyTitle").visible);
            verify(!page.sortMenu.visible);
        }

        // A new sort starts at the top with the first poster current; it survives detail -> Back and a tab trip.
        function test_sortResetsToTopAndSurvivesBack() {
            verify(TestEnv.buildLibrary(testCase.folder(), 60, 0));
            TestEnv.refreshLibrary();
            const page = testCase.openGrid("movies");
            const grid = page.grid;
            grid.contentY = page.minContentY + 5 * page.cellHeight;
            page.applySort(GridModel.ByYear);
            tryCompare(grid, "contentY", page.minContentY);
            compare(grid.currentIndex, 0);
            compare(page.gridModel.sort, GridModel.ByYear);

            mouseClick(testCase.posterAt(page, 3));
            compare(current().objectName, "moviePage");
            keyClick(Qt.Key_Escape);
            compare(current(), page);
            compare(page.gridModel.sort, GridModel.ByYear);
            compare(findChild(page.sortMenu, "sortValue").text, qsTrId("sort_year"));
            Router.goHome();
            const again = testCase.openGrid("movies");
            compare(findChild(again.sortMenu, "sortValue").text, qsTrId("sort_year"));
        }

        // Sort menu keyboard details: Return opens, Up from the first option and Down from the last stay inside,
        // Esc returns the focus to the select; a click outside closes without choosing.
        function test_sortMenuKeyboardDetails() {
            const id = testCase.folder();
            verify(TestEnv.addShelfItem(id, "movie", "Alpha", 2001, 10) > 0);
            verify(TestEnv.addShelfItem(id, "movie", "Beta", 2002, 20) > 0);
            TestEnv.refreshLibrary();
            const page = testCase.openGrid("movies");
            const select = page.sortMenu;
            const menu = select.menu;
            select.forceActiveFocus(Qt.TabFocusReason);
            keyClick(Qt.Key_Return);
            tryCompare(menu, "opened", true);
            compare(menu.currentIndex, 0);
            keyClick(Qt.Key_Up);
            verify(menu.currentIndex >= 0 && menu.currentIndex < 3);
            keyClick(Qt.Key_Escape);
            tryCompare(menu, "visible", false);
            compare(page.gridModel.sort, GridModel.ByTitle);
            tryVerify(() => select.activeFocus, 2000, "Esc: focus not back on the select");
            // NFR-11: a keyboard user who closed the menu with Esc still sees where the focus is.
            tryVerify(() => findChild(select, "focusRing").visible, 1000, "no focus ring on the select after Esc");
            compare(current(), page);

            // Enter (keypad) opens too; Down twice + Enter picks "Year".
            keyClick(Qt.Key_Enter);
            tryCompare(menu, "opened", true);
            keyClick(Qt.Key_Down);
            keyClick(Qt.Key_Down);
            keyClick(Qt.Key_Enter);
            tryCompare(menu, "visible", false);
            compare(page.gridModel.sort, GridModel.ByYear);
            tryVerify(() => select.activeFocus);
            tryVerify(() => findChild(select, "focusRing").visible, 1000,
                      "no focus ring on the select after choosing by keyboard");

            // A click outside closes the menu, the choice stays.
            mouseClick(select);
            tryCompare(menu, "opened", true);
            mouseClick(root, root.width / 2, root.height - 10);
            tryCompare(menu, "visible", false);
            compare(page.gridModel.sort, GridModel.ByYear);
            compare(current(), page);

            // Every option is a radio item with a name; the menu stays in the window.
            mouseClick(select);
            tryCompare(menu, "opened", true);
            for (let i = 0; i < menu.count; ++i) {
                const option = menu.itemAt(i);
                compare(option.Accessible.role, Accessible.RadioButton);
                verify(option.Accessible.name.length > 0);
                const r = testCase.rectIn(option, root);
                verify(r.left >= 0 && r.right <= root.width && r.bottom <= root.height, "option " + i
                       + " outside the window");
            }
            keyClick(Qt.Key_Escape);
            tryCompare(menu, "visible", false);
        }

        // Esc on the grid itself goes back (the shell); Shift+Tab from the grid reaches the sort select.
        function test_escOnGridGoesBackAndShiftTab() {
            verify(TestEnv.buildLibrary(testCase.folder(), 12, 0));
            TestEnv.refreshLibrary();
            const page = testCase.openGrid("movies");
            page.sortMenu.forceActiveFocus(Qt.TabFocusReason);
            keyClick(Qt.Key_Tab);
            verify(page.grid.activeFocus);
            keyClick(Qt.Key_Tab, Qt.ShiftModifier);
            verify(page.sortMenu.activeFocus, "Shift+Tab from the grid did not reach the sort select");
            keyClick(Qt.Key_Tab);
            verify(page.grid.activeFocus);
            keyClick(Qt.Key_Escape);
            const back = current();
            compare(back.objectName, "homePage");
        }

        // Accessible names: grid poster (title, states), grid (page title), select (label + choice), empty action.
        function test_accessibleNames() {
            const id = testCase.folder();
            verify(TestEnv.addShelfItem(id, "movie", "Alpha", 2001, 10) > 0);
            verify(TestEnv.addShelfItem(id, "pendingMovie", "Beta", 2002, 20) > 0);
            TestEnv.refreshLibrary();
            const page = testCase.openGrid("movies");
            const a = testCase.posterAt(page, 0);
            verify(a.Accessible.name.indexOf("Alpha") === 0, a.Accessible.name);
            compare(a.Accessible.role, Accessible.Button);
            const b = testCase.posterAt(page, 1);
            verify(b.Accessible.name.indexOf("Beta") === 0);
            verify(b.Accessible.name.length > "Beta".length, "pending state not in the name: " + b.Accessible.name);
            compare(page.grid.Accessible.name, qsTrId("nav_movies"));
            verify(page.sortMenu.Accessible.name.indexOf(qsTrId("sort_title")) >= 0);
            LanguageManager.setLanguage("tr");
            compare(page.grid.Accessible.name, "Filmler");
            verify(page.sortMenu.Accessible.name.indexOf(qsTrId("sort_title")) >= 0);
        }

        // Delegates are reused (reuseItems): after scrolling through the grid every visible cell shows its own row.
        function test_reusedDelegatesShowTheirRow() {
            const id = testCase.folder();
            verify(TestEnv.buildLibrary(id, 150, 0));
            TestEnv.refreshLibrary();
            const page = testCase.openGrid("movies");
            const grid = page.grid;
            for (let y = page.minContentY; y < page.maxContentY; y += grid.height * 0.7) {
                grid.contentY = y;
                wait(5);
            }
            grid.contentY = page.maxContentY;
            wait(20);
            grid.contentY = page.minContentY + 3 * page.cellHeight;
            wait(20);
            let checked = 0;
            for (let i = 0; i < grid.count; ++i) {
                const cell = grid.itemAtIndex(i);
                if (!cell || !cell.visible)
                    continue;
                const poster = findChild(cell, "gridPoster");
                compare(poster.title, cell.model.title, "cell " + i);
                compare(findChild(cell, "gridTitle").text, cell.model.title);
                compare(cell.index, i);
                ++checked;
            }
            verify(checked >= page.columns, "only " + checked + " cells checked");
        }

        // US-021: a series on a disk that goes away stays in the grid with the veil and the badge.
        function test_offlineSeries() {
            TestEnv.mount("2222-BBBB", TestEnv.path("disk2"), "DISK2");
            const disk = TestEnv.addVolumeFolder("disk2/Diziler");
            verify(disk > 0);
            verify(TestEnv.addShelfItem(disk, "series", "Offline Show", 2015, 10) > 0);
            verify(TestEnv.addShelfItem(testCase.folder(), "series", "Local Show", 2016, 20) > 0);
            TestEnv.refreshLibrary();
            const page = testCase.openGrid("series");
            compare(page.count, 2);
            const local = testCase.posterAt(page, 0);
            const offline = testCase.posterAt(page, 1);
            compare(offline.title, "Offline Show");
            verify(offline.available);
            verify(TestEnv.unmount(TestEnv.path("disk2")));
            tryVerify(() => !offline.available);
            compare(page.count, 2, "offline series removed from the grid");
            verify(findChild(offline, "offlineVeil").visible);
            verify(local.available);
            // Mounted again: the veil goes.
            TestEnv.mount("2222-BBBB", TestEnv.path("disk2"), "DISK2");
            tryVerify(() => offline.available, 3000, "veil stays after the disk is back");
            verify(!findChild(offline, "offlineVeil").visible);
        }

        function test_emptyAndSortFitAtMinimumSize_data() {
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

        // 1024 x 640: the whole empty state (with "Manage folders") is in the window; the sort menu's options are not
        // truncated.
        function test_emptyAndSortFitAtMinimumSize(data) {
            LanguageManager.setLanguage(data.language);
            for (const mode of ["movies", "series"]) {
                const page = testCase.openGrid(mode);
                verify(page.empty);
                const action = findChild(page, "emptyAction");
                const r = testCase.rectIn(action, root);
                verify(r.bottom <= root.height, data.tag + " " + mode + ": Manage folders below the window ("
                       + r.bottom + ")");
                verify(r.top >= Theme.topbarHeight);
                const text = findChild(page, "emptyText");
                verify(text.width <= Theme.emptyTextMaxWidth);
                verify(!text.truncated);
                verify(!findChild(page, "emptyTitle").truncated);
            }
            verify(TestEnv.addShelfItem(testCase.folder(), "movie", "Alpha", 2001, 10) > 0);
            TestEnv.refreshLibrary();
            const page = testCase.openGrid("movies");
            const select = page.sortMenu;
            mouseClick(select);
            tryCompare(select.menu, "opened", true);
            for (let i = 0; i < select.menu.count; ++i) {
                const option = select.menu.itemAt(i);
                verify(option.implicitWidth <= option.width + 0.5, data.tag + ": option " + i + " truncated");
            }
            keyClick(Qt.Key_Escape);
            tryCompare(select.menu, "visible", false);
            // The select shows the longest choice without truncation either.
            page.applySort(GridModel.ByRecent);
            for (const name of ["sortLabel", "sortValue"])
                verify(!findChild(select, name).truncated);
        }
    }
}
