// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import Makara
import MakaraTest

// T-040 (US-028): genre shelves below "Recently added" in the shell; the title and "See all" open the genre's grid
// (name + count, no tab selected, Back / Esc to Home), dimmed posters while the disk is not connected.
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

        // Home with the shelves "Dram" (3 movies, 1 series) and "Gerilim" (3 movies).
        function openHome() {
            TestEnv.mount("1111-AAAA", TestEnv.makeDir("disk"), "ARSIV");
            const folder = TestEnv.addVolumeFolder("disk/Arsiv");
            verify(folder > 0);
            verify(TestEnv.sql("INSERT OR REPLACE INTO genres (tmdb_id, name) VALUES (18, 'Dram'), (53, 'Gerilim')"));
            for (let i = 0; i < 3; ++i) {
                const movie = TestEnv.addShelfItem(folder, "movie", "Film " + i, 2000 + i, 10 + i);
                verify(TestEnv.sql("INSERT INTO movie_genres (movie_id, genre_id) VALUES (" + movie + ", 18), ("
                                   + movie + ", 53)"));
            }
            const series = TestEnv.addShelfItem(folder, "series", "Dizi", 2010, 5);
            verify(TestEnv.sql("INSERT INTO series_genres (series_id, genre_id) VALUES (" + series + ", 18)"));
            TestEnv.refreshLibrary();
            const page = current();
            compare(page.genreShelves.count, 2);
            return page;
        }

        function scrollTo(page, shelf) {
            tryVerify(() => shelf.y > page.recentShelf.y && shelf.height > 0);
            page.ensureVisible(shelf);
            wait(20);
        }

        name: "GenreShelves"
        when: windowShown

        function init() {
            failOnWarning(/ReferenceError|TypeError/);
            LanguageManager.setLanguage("tr");
            TestEnv.clearLibrary();
            TestEnv.clearVolumes();
            TestEnv.refreshLibrary();
            Router.start("");
            current();
        }

        function cleanupTestCase() {
            TestEnv.clearLibrary();
            TestEnv.clearVolumes();
            TestEnv.refreshLibrary();
            LanguageManager.setLanguage("en");
        }

        function test_shelves() {
            const page = openHome();
            const drama = page.genreShelves.itemAt(0);
            const thriller = page.genreShelves.itemAt(1);
            compare(drama.title, "Dram");
            compare(drama.count, 4);
            compare(thriller.title, "Gerilim");
            compare(thriller.count, 3);
            // "See all" stands on the title's baseline.
            const title = findChild(drama, "shelfTitle");
            const label = drama.seeAllLink.contentItem.children[0];
            compare(Math.round(label.mapToItem(drama, 0, label.baselineOffset).y), Math.round(title.mapToItem(drama, 0,
                                                                                                              title.baselineOffset).y));
            tryVerify(() => drama.y > page.recentShelf.y && thriller.y > drama.y);
            scrollTo(page, drama);
            const poster = () => drama.list.itemAtIndex(0);
            tryVerify(() => poster() && poster().available);
            verify(TestEnv.unmount(TestEnv.path("disk")));
            tryVerify(() => !poster().available);
            drama.list.forceActiveFocus(Qt.TabFocusReason);
            keyClick(Qt.Key_Return);
            compare(current().objectName, "moviePage");
        }

        function test_openGrid_data() {
            return [
                        {
                            tag: "title",
                            target: "shelfTitle"
                        },
                        {
                            tag: "see all",
                            target: "seeAllLink"
                        }
                    ];
        }

        function test_openGrid(data) {
            const home = openHome();
            const shelf = home.genreShelves.itemAt(0);
            scrollTo(home, shelf);
            mouseClick(findChild(shelf, data.target));
            const page = current();
            compare(page.objectName, "browsePage");
            compare(page.mode, "genre");
            compare(page.title, "Dram");
            tryCompare(page, "count", 4);
            compare(findChild(page, "countText").text, "4 başlık");
            verify(page.sortMenu.visible);
            compare(Router.activeTab, "");
            const back = findChild(page, "browseBack");
            verify(back.visible);
            if (data.target === "shelfTitle")
                mouseClick(back);
            else
                keyClick(Qt.Key_Escape);
            compare(current().objectName, "homePage");
        }
    }
}
