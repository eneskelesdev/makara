// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import Makara
import MakaraTest

// T-008: application shell: Router singleton mirrored in the StackView, top bar navigation (all tabs), Esc / Alt+Left
// back, scroll position kept on back (US-007), placeholder pages, unmatched count badge, Tab order.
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

        function settle() {
            tryCompare(shell.stack, "busy", false);
        }

        function current() {
            testCase.settle();
            return shell.stack.currentItem;
        }

        function bar(name) {
            const item = findChild(shell.topBar, name);
            verify(item !== null, "no top bar item " + name);
            return item;
        }

        name: "Router"
        when: windowShown

        function init() {
            Router.start("");
            shell.topBar.unmatchedCount = 0;
            testCase.settle();
            shell.forceActiveFocus();
        }

        function test_startShowsHome() {
            compare(shell.stack.depth, 1);
            compare(current().objectName, "homePage");
            compare(Router.activeTab, "home");
            verify(shell.topBar.visible);
            verify(findChild(bar("navHome"), "currentIndicator").visible);
            verify(!findChild(bar("navMovies"), "currentIndicator").visible);
            verify(!Router.canGoBack);
        }

        function test_everyTabNavigates_data() {
            return [
                        {
                            tag: "movies",
                            item: "navMovies",
                            page: "browsePage",
                            tab: "movies"
                        },
                        {
                            tag: "series",
                            item: "navSeries",
                            page: "browsePage",
                            tab: "series"
                        },
                        {
                            tag: "unmatched",
                            item: "navUnmatched",
                            page: "unmatchedPage",
                            tab: "unmatched"
                        },
                        {
                            tag: "settings",
                            item: "navSettings",
                            page: "settingsPage",
                            tab: "settings"
                        }
                    ];
        }

        function test_everyTabNavigates(data) {
            mouseClick(bar(data.item));
            const page = current();
            compare(page.objectName, data.page);
            compare(Router.activeTab, data.tab);
            compare(shell.stack.depth, 2);
            if (data.page === "browsePage")
                compare(page.mode, data.tab);
            if (data.item === "navSettings") {
                verify(bar("navSettings").highlighted);
                compare(page.section, "general");
            } else {
                verify(findChild(bar(data.item), "currentIndicator").visible);
                verify(!findChild(bar("navHome"), "currentIndicator").visible);
            }
            verify(page.title !== "");

            // Esc returns to Home; at Home it does nothing.
            keyClick(Qt.Key_Escape);
            compare(current().objectName, "homePage");
            keyClick(Qt.Key_Escape);
            compare(shell.stack.depth, 1);
            compare(current().objectName, "homePage");
        }

        function test_wordmarkAndHomeTabGoHome() {
            mouseClick(bar("navMovies"));
            compare(current().objectName, "browsePage");
            mouseClick(bar("wordmark"));
            compare(current().objectName, "homePage");
            compare(shell.stack.depth, 1);
            mouseClick(bar("navSeries"));
            compare(current().objectName, "browsePage");
            mouseClick(bar("navHome"));
            compare(current().objectName, "homePage");
        }

        function test_altLeftGoesBack() {
            Router.openUnmatched();
            compare(current().objectName, "unmatchedPage");
            keyClick(Qt.Key_Left, Qt.AltModifier);
            compare(current().objectName, "homePage");
        }

        // US-007: grid -> detail -> back keeps the grid's scroll position (the page stays alive in the StackView).
        // T-019: the grid is the page's scroller (AppPage.flickable); 100 movies make it scroll.
        function test_backKeepsScrollPosition() {
            const folder = TestEnv.addLibraryFolder("lib/Filmler");
            verify(TestEnv.buildLibrary(folder, 100, 0));
            TestEnv.refreshLibrary();
            Router.openBrowse("movies");
            const grid = current();
            compare(grid.objectName, "browsePage");
            tryCompare(grid.grid, "count", 100);
            tryVerify(() => grid.flickable.contentHeight > 4000);
            grid.flickable.contentY = 900;
            verify(grid.scrolled);

            Router.openMovie(42);
            const detail = current();
            compare(detail.objectName, "moviePage");
            compare(detail.itemId, 42);
            compare(Router.activeTab, "movies");

            keyClick(Qt.Key_Escape);
            compare(current(), grid);
            compare(grid.flickable.contentY, 900);
            compare(Router.depth, 2);
            TestEnv.clearLibrary();
            TestEnv.refreshLibrary();
            tryCompare(grid.grid, "count", 0);
        }

        function test_seriesDetailAndSettingsSection() {
            Router.openSeries(7);
            compare(current().objectName, "seriesPage");
            compare(current().itemId, 7);
            Router.openSettings("tmdb");
            compare(current().objectName, "settingsPage");
            compare(current().section, "tmdb");
        }

        function test_placeholderPagesShowTitleAndEmptyState() {
            const open = [() => Router.goHome(), () => Router.openBrowse("movies"), () => Router.openBrowse("series"), (
                              ) => Router.openUnmatched(), () => Router.openSettings(""), () => Router.openMovie(1), ()
                          => Router.openSeries(1)];
            for (const action of open) {
                action();
                const page = current();
                const title = findChild(page, "pageTitle");
                verify(title !== null && title.text !== "", page.objectName + " has no title");
                compare(title.text, page.title);
                // Settings (T-010): its own heading in the section navigation; Router.openSettings("") = General.
                if (page.objectName === "settingsPage") {
                    compare(page.section, "general");
                    verify(page.generalSection.visible);
                    verify(!page.librarySection.visible);
                    compare(findChild(page, "settingsHeading").text, page.title);
                } else if (page.objectName === "homePage") {
                    // Home (T-016): the setup screen while the library is empty.
                    verify(page.setupView.visible);
                } else if (page.objectName === "browsePage") {
                    // T-019: an empty library's grid (after its first fill).
                    tryVerify(() => !page.loading);
                    compare(findChild(page, "emptyTitle").text, qsTrId(page.mode === "series" ? "no_series" :
                                                                                                "no_movies"));
                } else if (page.objectName === "moviePage" || page.objectName === "seriesPage") {
                    // T-020 / T-021: an id that is not in the library.
                    compare(findChild(page, "emptyTitle").text, qsTrId("item_gone"));
                } else if (page.objectName === "unmatchedPage") {
                    compare(findChild(page, "emptyTitle").text, qsTrId("all_matched"));
                } else {
                    fail("unexpected page " + page.objectName);
                }
            }
        }

        function test_topBarSolidFollowsScroll() {
            verify(shell.topBar.solid, "placeholder pages start solid");
            const home = current();
            home.transparentTopBar = true;
            Qt.createQmlObject("import QtQuick; Item { width: 10; height: 4000 }", home.contentColumn);
            tryVerify(() => home.flickable.contentHeight > 4000);
            home.flickable.contentY = 0;
            verify(!shell.topBar.solid);
            home.flickable.contentY = Theme.topbarSolidThreshold + 1;
            verify(shell.topBar.solid);
            home.flickable.contentY = 0;
            home.transparentTopBar = false;
        }

        function test_unmatchedCountBadgeHiddenAtZero() {
            const tab = bar("navUnmatched");
            const badge = findChild(tab, "countBadge");
            verify(!badge.visible);
            shell.topBar.unmatchedCount = 3;
            verify(badge.visible);
            compare(badge.text, Fmt.count(3));
            compare(tab.Accessible.description, qsTrId("unmatched_count", 3));
            verify(tab.Accessible.description.indexOf("3") >= 0);
            shell.topBar.unmatchedCount = 0;
            verify(!badge.visible);
            compare(tab.Accessible.description, "");
        }

        // Tab order: wordmark -> tabs -> search field -> settings -> page content (docs/03-design.md, keyboard).
        function test_tabOrder() {
            const order = ["wordmark", "navHome", "navMovies", "navSeries", "navUnmatched", "searchField",
                           "navSettings"];
            bar("wordmark").forceActiveFocus(Qt.TabFocusReason);
            for (let i = 1; i < order.length; ++i) {
                keyClick(Qt.Key_Tab);
                verify(bar(order[i]).activeFocus, "Tab did not reach " + order[i]);
                // Text fields show the focus by their accent border.
                if (order[i] === "searchField")
                    verify(Qt.colorEqual(bar(order[i]).background.border.color, Theme.colorAccent));
                else
                    verify(findChild(bar(order[i]), "focusRing").visible, "no focus ring on " + order[i]);
            }
            keyClick(Qt.Key_Tab);
            // Home's setup screen (T-016; a key is stored, so no banner): its first button is the TMDB step's.
            verify(current().setupView.keyButton.activeFocus, "Tab did not enter the page");
            // Enter on a focused tab navigates.
            bar("navMovies").forceActiveFocus(Qt.TabFocusReason);
            keyClick(Qt.Key_Return);
            compare(current().objectName, "browsePage");
        }

        function test_searchFieldWidthFollowsWindow() {
            verify(shell.compact);
            compare(bar("searchField").width, Theme.searchWidthSm);
            root.width = 1440;
            verify(!shell.compact);
            tryCompare(bar("searchField"), "width", Theme.searchWidth);
            root.width = 1024;
            tryCompare(bar("searchField"), "width", Theme.searchWidthSm);
        }

        function test_accessibleNames() {
            for (const name of ["wordmark", "navHome", "navMovies", "navSeries", "navUnmatched", "navSettings",
                                "searchField"])
                verify(bar(name).Accessible.name !== "", name + " has no accessible name");
            compare(bar("navSettings").Accessible.name, bar("navSettings").text);
        }
    }
}
