// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import Makara
import MakaraTest

// T-027 (US-017): marks set in the menus of the detail pages show at once on the page, and on Home's shelf and the
// grids without anybody asking for a refresh.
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

        property real folder: 0

        function current() {
            tryCompare(shell.stack, "busy", false);
            return shell.stack.currentItem;
        }

        function child(item, name) {
            const found = findChild(item, name);
            verify(found !== null, "no " + name);
            return found;
        }

        function dot(view) {
            return child(view.itemAtIndex(0), "watchedDot");
        }

        // The first poster of Home's shelf.
        function shelfDot(home) {
            return child(child(child(home, "recentShelf"), "shelfPoster"), "watchedDot");
        }

        function choose(button, menu, index) {
            mouseClick(button);
            tryCompare(menu, "opened", true);
            mouseClick(menu.itemAt(index));
        }

        name: "WatchedMarks"
        when: windowShown

        function init() {
            LanguageManager.setLanguage("tr");
            TestEnv.clearLibrary();
            TestEnv.clearVolumes();
            Router.start();
            TestEnv.mount("1111-AAAA", TestEnv.makeDir("disk"), "ARSIV");
            testCase.folder = TestEnv.addVolumeFolder("disk/Arsiv");
            verify(testCase.folder > 0);
        }

        function test_movie() {
            const id = TestEnv.addShelfItem(testCase.folder, "movie", "Tuz Gölü", 2019, 10);
            verify(TestEnv.setMoviePlayback(id, 4360, 7080, false));
            TestEnv.refreshLibrary();
            const home = current();
            tryVerify(() => findChild(home, "shelfPoster") !== null);
            verify(!shelfDot(home).visible);
            compare(child(home, "shelfPoster").progressShown, true);

            Router.openMovie(id);
            const page = current();
            compare(child(page, "detailPlay").text, "Devam et (01:12:40)");
            choose(child(page, "detailMore"), page.moreMenu, 0);
            // At once, with the saved position gone.
            verify(child(page, "detailWatchedBadge").visible);
            compare(child(page, "detailPlay").text, "Oynat");
            compare(page.movie.savedPosition, 0);
            tryCompare(child(home, "shelfPoster"), "watched", true, 300);
            compare(child(home, "shelfPoster").progressShown, false);

            tryCompare(page.moreMenu, "visible", false);
            choose(child(page, "detailMore"), page.moreMenu, 0);
            verify(!child(page, "detailWatchedBadge").visible);
            tryCompare(child(home, "shelfPoster"), "watched", false, 300);
            Router.back();
            compare(current(), home);
            verify(!shelfDot(home).visible);
        }

        function test_series() {
            const id = TestEnv.addShelfItem(testCase.folder, "series", "Frekans", 2017, 10);
            verify(TestEnv.addEpisodeFile(testCase.folder, id, 1, 2) > 0);
            verify(TestEnv.addEpisodeFile(testCase.folder, id, 2, 1) > 0);
            TestEnv.refreshLibrary();
            verify(Router.openBrowse("series"));
            const grid = current();
            tryVerify(() => !grid.loading);
            tryVerify(() => findChild(grid, "watchedDot") !== null);
            const gridDot = child(grid, "watchedDot");
            verify(!gridDot.visible);

            Router.openSeries(id);
            const page = current();
            const headerDot = child(page.detailHeader, "watchedDot");
            choose(child(page, "seasonActions"), page.seasonMenu, 0);
            compare(child(page, "detailWatchedCount").text, "2/3 bölüm izlendi");
            compare(child(page, "detailPlay").text, "Oynat · S2 B1");
            verify(!headerDot.visible);
            tryCompare(page.seasonMenu, "visible", false);

            page.selectSeason(2);
            tryVerify(() => page.list.itemAtIndex(0) !== null);
            choose(child(page.list.itemAtIndex(0), "episodeMore"), page.episodeMenu, 1);
            compare(child(page, "detailWatchedCount").text, "3/3 bölüm izlendi");
            verify(headerDot.visible);
            verify(dot(page.list).visible);
            tryCompare(page.episodeMenu, "visible", false);
            Router.back();
            compare(current(), grid);
            tryVerify(() => gridDot.visible, 300);
        }
    }
}
