// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import Makara
import MakaraTest

// T-032 (US-021, US-033): library disks that are not connected or share their ID. Home's strips (one per disk, named by
// the disk, closed for the session until the disk was back; "Details" for an ID conflict), only the items of that disk
// dimmed on Home and in the grid, the details page, another disk at the old mount point, the fit at 1024 x 640 in
// Turkish and English. Library: "Arsiv Filmi" on ARSIV, "Yedek Filmi" on YEDEK. The other surfaces' offline look is
// tested with them (tst_ContinueShelf, tst_UnmatchedPage, tst_SeriesDetailPage).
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

        property double archiveMovie: 0

        function current() {
            tryCompare(shell.stack, "busy", false);
            return shell.stack.currentItem;
        }

        function child(parent, name) {
            const item = findChild(parent, name);
            verify(item !== null, name + " not found");
            return item;
        }

        function banner(index) {
            const item = current().diskBanners.itemAt(index);
            verify(item !== null, "no strip " + index);
            return item;
        }

        // Strips as "kind:disk".
        function banners() {
            const all = [];
            for (let i = 0; i < current().diskBanners.count; ++i)
                all.push((banner(i).duplicate ? "error:" : "info:") + banner(i).diskName);
            return all;
        }

        // The posters' state by title, on Home's shelf.
        function posterAvailable(title) {
            const list = current().recentShelf.list;
            for (let i = 0; i < list.count; ++i) {
                const item = list.itemAtIndex(i);
                if (item && item.title === title)
                    return item.available;
            }
            fail("no poster " + title);
            return false;
        }

        name: "OfflinePresentation"
        when: windowShown

        function init() {
            LanguageManager.setLanguage("tr");
            TestEnv.clearLibrary();
            TestEnv.clearVolumes();
            Router.start();
            TestEnv.mount("1111-AAAA", TestEnv.makeDir("disk"), "ARSIV");
            TestEnv.mount("2222-BBBB", TestEnv.makeDir("disk2"), "YEDEK");
            const archive = TestEnv.addVolumeFolder("disk/Filmler");
            const series = TestEnv.addVolumeFolder("disk/Diziler");
            const spare = TestEnv.addVolumeFolder("disk2/Filmler");
            verify(archive > 0 && series > 0 && spare > 0);
            testCase.archiveMovie = TestEnv.addShelfItem(archive, "movie", "Arsiv Filmi", 2019, 10);
            verify(testCase.archiveMovie > 0);
            verify(TestEnv.addShelfItem(spare, "movie", "Yedek Filmi", 2020, 20) > 0);
            TestEnv.refreshLibrary();
            compare(Library.mode, "home");
            compare(current().diskBanners.count, 0);
        }

        function test_stripNamesTheDiskOnce() {
            const home = current();
            verify(home.transparentTopBar);
            verify(TestEnv.unmount(TestEnv.path("disk")));
            compare(banners(), ["info:ARSIV"]); // two folders, one disk; at once
            verify(!home.transparentTopBar);
            const strip = banner(0);
            compare(strip.Accessible.name,
                    "ARSIV bağlı değil. Bu diskteki öğeler soluk gösteriliyor; oynatmak için diski takın.");
            verify(strip.text.startsWith("<b>ARSIV</b> bağlı değil."));
            verify(!child(strip, "bannerAction").visible);
            tryVerify(() => strip.mapToItem(shell, 0, 0).y === Theme.topbarHeight);
            tryVerify(() => !posterAvailable("Arsiv Filmi"));
            verify(posterAvailable("Yedek Filmi"));
            verify(!findChild(home.hero, "offlineBadge")?.visible, "the featured item is on the other disk");

            LanguageManager.setLanguage("en");
            tryCompare(strip.Accessible, "name",
                       "ARSIV is not connected. Items on this disk are dimmed; connect the disk to play them.");

            TestEnv.mount("1111-AAAA", TestEnv.path("disk"), "ARSIV");
            compare(home.diskBanners.count, 0);
            tryVerify(() => posterAvailable("Arsiv Filmi"));
            verify(home.transparentTopBar);
        }

        function test_closedUntilTheDiskWasBack() {
            verify(TestEnv.unmount(TestEnv.path("disk")));
            verify(TestEnv.unmount(TestEnv.path("disk2")));
            compare(banners(), ["info:ARSIV", "info:YEDEK"]);
            tryVerify(() => child(current().hero, "offlineBadge").visible);
            wait(50);
            mouseClick(banner(0).closeButton);
            compare(banners(), ["info:YEDEK"]);
            // Another disk's change does not bring it back; its own does.
            TestEnv.mount("2222-BBBB", TestEnv.path("disk2"), "YEDEK");
            compare(banners(), []);
            TestEnv.mount("1111-AAAA", TestEnv.path("disk"), "ARSIV");
            verify(TestEnv.unmount(TestEnv.path("disk")));
            compare(banners(), ["info:ARSIV"]);
        }

        function test_closedByKeyboard() {
            verify(TestEnv.unmount(TestEnv.path("disk")));
            wait(50);
            banner(0).closeButton.forceActiveFocus(Qt.TabFocusReason);
            keyClick(Qt.Key_Space);
            compare(banners(), []);
            verify(current().hero.playButton.activeFocus, "the focus did not go on");
        }

        function test_diskNames() {
            // Without a label: the last mount point's name. A folder known by its path: the path, with its markup
            // characters as they are.
            TestEnv.mount("3333-CCCC", TestEnv.makeDir("Harici"), "");
            verify(TestEnv.addVolumeFolder("Harici/Filmler") > 0);
            verify(TestEnv.unmount(TestEnv.path("Harici")));
            compare(banners(), ["info:Harici"]);
            verify(banner(0).text.indexOf("3333") < 0);

            TestEnv.mount("3333-CCCC", TestEnv.path("Harici"), "A <b> & B");
            verify(TestEnv.unmount(TestEnv.path("Harici")));
            compare(banners(), ["info:A <b> & B"]);
            verify(banner(0).text.startsWith("<b>A &lt;b&gt; &amp; B</b> bağlı"));
            verify(banner(0).Accessible.name.startsWith("A <b> & B bağlı"));
        }

        // US-033: another disk at the folder's old path is not the folder's disk.
        function test_anotherDiskAtTheOldPath() {
            verify(TestEnv.unmount(TestEnv.path("disk")));
            TestEnv.mount("9999-FFFF", TestEnv.path("disk"), "BASKA");
            compare(banners(), ["info:ARSIV"]);
            tryVerify(() => !posterAvailable("Arsiv Filmi"));
            verify(posterAvailable("Yedek Filmi"));
        }

        function test_sameIdOnTwoDisks() {
            const items = Library.itemCount;
            TestEnv.mountClone("1111-AAAA", TestEnv.makeDir("klon"), "ARSIV");
            compare(banners(), ["error:ARSIV"]);
            const strip = banner(0);
            compare(strip.Accessible.name, "Disk kimliği birden fazla diskte bulundu: ARSIV. "
                    + "İlgili klasörler güvenlik için çevrimdışı tutuluyor.");
            verify(!strip.closeButton.visible);
            tryVerify(() => !posterAvailable("Arsiv Filmi"));
            verify(posterAvailable("Yedek Filmi"));
            compare(Library.itemCount, items);

            wait(50);
            mouseClick(child(strip, "bannerAction"));
            compare(current().objectName, "settingsPage");
            compare(current().section, "library");
            Router.goHome();
            verify(TestEnv.unmount(TestEnv.path("klon")));
            compare(banners(), []);
            tryVerify(() => posterAvailable("Arsiv Filmi"));
        }

        function test_gridAndDetails() {
            verify(TestEnv.unmount(TestEnv.path("disk")));
            verify(Router.openBrowse("movies"));
            const grid = current().grid;
            tryCompare(grid, "count", 2);
            for (let i = 0; i < 2; ++i) {
                let cell = null;
                tryVerify(() => (cell = grid.itemAtIndex(i)) !== null);
                const archive = findChild(cell, "offlineVeil").visible;
                compare(archive, cell.model.title === "Arsiv Filmi", cell.model.title);
            }
            Router.openMovie(testCase.archiveMovie);
            const page = current();
            verify(child(page, "detailOfflineBadge").visible);
            compare(child(page, "detailOfflineBadge").text, "ARSIV bağlı değil");
            compare(child(page, "factDisk").text, "ARSIV");
            compare(child(page, "factStatus").text, "Bağlı değil");
        }

        function test_fit_data() {
            return [
                        {
                            "tag": "tr"
                        },
                        {
                            "tag": "en"
                        }
                    ];
        }

        function test_fit(data) {
            LanguageManager.setLanguage(data.tag);
            TestEnv.mountClone("1111-AAAA", TestEnv.makeDir("klon"), "ARSIV");
            verify(TestEnv.unmount(TestEnv.path("disk2")));
            compare(banners(), ["error:ARSIV", "info:YEDEK"]);
            wait(100);
            for (let i = 0; i < 2; ++i) {
                const text = child(banner(i), "bannerText");
                verify(!text.truncated, data.tag + ": cut off: " + text.text);
                verify(banner(i).width <= root.width);
            }
            verify(banner(1).y >= banner(0).y + banner(0).height);
        }
    }
}
