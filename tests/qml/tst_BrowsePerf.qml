// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import Makara
import MakaraTest

// T-019 performance (US-006, NFR-03): with 2,000 movies (every other one with a poster image, the rest placeholders)
// and 300 series, the Movies page opens within 1 s: from Router.openBrowse until the grid has all its rows and the
// first screen is drawn. The first opening of the session (queued fill of the model) and a second one (model kept, new
// page) are both measured. Scrolling the whole grid screen by screen measures delegate creation / reuse
// (GridView.reuseItems, one shared poster mask); its numbers are logged for the task notes (no frame-rate budget here:
// the test renders with the software backend, see the task's manual checks for the GPU).
Item {
    id: root

    width: 1920
    height: 1080

    AppShell {
        id: shell

        anchors.fill: parent
        focus: true
    }

    TestCase {
        id: testCase

        readonly property int budgetMs: 1000

        function current() {
            tryCompare(shell.stack, "busy", false);
            return shell.stack.currentItem;
        }

        // Router.openBrowse -> grid count 2,000 and the page rendered; returns the elapsed milliseconds.
        function openMovies() {
            const start = Date.now();
            verify(Router.openBrowse("movies"));
            const page = shell.stack.currentItem;
            tryVerify(() => page.grid.count === 2000, 5000, "grid not filled");
            waitForRendering(page);
            const elapsed = Date.now() - start;
            current();
            return elapsed;
        }

        name: "BrowsePerf"
        when: windowShown

        function initTestCase() {
            const id = TestEnv.addLibraryFolder("lib/Arsiv");
            verify(id > 0);
            const start = Date.now();
            verify(TestEnv.buildLibrary(id, 2000, 300, 2));
            console.info("fixture: 2,000 movies + 300 series written in", Date.now() - start, "ms");
            TestEnv.refreshLibrary();
            Router.start("");
            current();
        }

        function test_opensWithinOneSecond() {
            const first = testCase.openMovies();
            Router.goHome();
            current();
            const again = testCase.openMovies();
            console.info("Movies page with 2,000 posters: first opening", first, "ms, again", again, "ms (budget",
                         testCase.budgetMs, "ms)");
            verify(first <= testCase.budgetMs, "first opening took " + first + " ms");
            verify(again <= testCase.budgetMs, "opening again took " + again + " ms");
        }

        // Screen by screen to the end: every step creates or reuses one screen of delegates.
        function test_scrollThroughTheWholeGrid() {
            verify(Router.openBrowse("movies"));
            const page = current();
            tryCompare(page.grid, "count", 2000);
            const grid = page.grid;
            const step = grid.height - Theme.topbarHeight;
            let steps = 0;
            let slowest = 0;
            const start = Date.now();
            grid.contentY = page.minContentY;
            while (grid.contentY < page.maxContentY - 0.5) {
                const t = Date.now();
                grid.contentY = Math.min(grid.contentY + step, page.maxContentY);
                grid.forceLayout();
                waitForRendering(grid);
                slowest = Math.max(slowest, Date.now() - t);
                ++steps;
            }
            const total = Date.now() - start;
            console.info("scrolled 2,000 posters in", steps, "screens:", total, "ms in all,", Math.round(total / steps),
                         "ms per screen, slowest", slowest, "ms");
            // The last poster is there.
            const last = grid.itemAtIndex(1999);
            verify(last !== null);
            verify(total / steps <= testCase.budgetMs, "one screen took " + Math.round(total / steps) + " ms");
        }
    }
}
