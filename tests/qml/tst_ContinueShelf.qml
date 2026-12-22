// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import Makara
import MakaraTest

// T-028 (US-018, US-005, US-016, US-021): "Continue watching" on Home in the real shell: the cards, what they open the
// player with, their menu, the offline look, the featured item following the shelf, and the update after the player
// closes.
Item {
    id: root

    width: 1024
    height: 640

    AppShell {
        id: shell

        anchors.fill: parent
        focus: true
    }

    FakePlayerEngine {
        id: engine
    }

    TestCase {
        id: testCase

        property real movieId: 0
        property real seriesId: 0
        property var episodes: []

        function current() {
            tryCompare(shell.stack, "busy", false);
            return shell.stack.currentItem;
        }

        function child(item, name) {
            const found = findChild(item, name);
            verify(found !== null, "no " + name);
            return found;
        }

        function card(index) {
            const home = current();
            const list = home.continueShelf.list;
            list.forceLayout(); // rows that were just removed are gone from `count` first
            tryVerify(() => list.itemAtIndex(index) !== null);
            home.ensureVisible(list.itemAtIndex(index));
            return list.itemAtIndex(index);
        }

        function playback(fileFilter, position, watched, at) {
            verify(TestEnv.sql("INSERT OR REPLACE INTO playback_state (file_id, position_s, duration_s, watched,"
                               + " last_played_at) SELECT id, " + (position > 0 ? position : "NULL") + ", 7080, " + (
                                   watched ? 1 : 0) + ", " + at + " FROM media_files WHERE " + fileFilter));
        }

        // The player on top: file name and start position; back to Home.
        function played() {
            const player = current();
            compare(player.objectName, "playerScreen");
            const result = [player.filePath.split("/").pop(), player.startPosition];
            Router.back();
            compare(current().objectName, "homePage");
            return result;
        }

        function openMenu(index) {
            const item = card(index);
            mouseClick(child(item, "cardMore"));
            const menu = current().continueMenu;
            tryCompare(menu, "opened", true);
            return menu;
        }

        // "Remove from row" of the card, up to the confirmation.
        function askRemove(index) {
            const menu = openMenu(index);
            mouseClick(menu.itemAt(3));
            const dialog = current().removeDialog;
            tryCompare(dialog, "opened", true);
            return dialog;
        }

        name: "ContinueShelf"
        when: windowShown

        function init() {
            LanguageManager.setLanguage("tr");
            TestEnv.clearLibrary();
            TestEnv.clearVolumes();
            Router.start();
            TestEnv.mount("1111-AAAA", TestEnv.makeDir("disk"), "ARSIV");
            const folder = TestEnv.addVolumeFolder("disk/Arsiv");
            verify(folder > 0);
            testCase.movieId = TestEnv.addShelfItem(folder, "movie", "Tuz Gölü", 2019, 10);
            testCase.seriesId = TestEnv.addShelfItem(folder, "series", "Frekans", 2017, 20);
            testCase.episodes = [TestEnv.addEpisodeFile(folder, testCase.seriesId, 1, 2), TestEnv.addEpisodeFile(folder,
                                                                                                                 testCase.seriesId,
                                                                                                                 2, 1)];
            TestEnv.refreshLibrary();
        }

        function fill() {
            playback("movie_id = " + testCase.movieId, 4360, false, 100);
            playback("id = " + testCase.episodes[0], 0, true, 200);
            TestEnv.refreshLibrary();
        }

        function test_emptyShelfIsHidden() {
            const home = current();
            verify(!home.continueShelf.visible);
            verify(home.recentShelf.visible);
            verify(!child(home.hero, "heroKicker").visible);
            compare(home.hero.titleText.text, "Frekans"); // the newest item
            compare(home.hero.playButton.text, "Oynat");
        }

        function test_cardsPlayWithoutAsking() {
            fill();
            const home = current();
            verify(home.continueShelf.visible);
            tryVerify(() => home.continueShelf.y < home.recentShelf.y);
            compare(home.continueShelf.count, 2);
            compare(card(0).title, "Frekans");
            compare(card(0).subtitle, "Sıradaki: S2 B1");
            verify(!child(card(0), "cardProgress").visible);
            compare(card(1).title, "Tuz Gölü");
            compare(card(1).subtitle, "46 dk kaldı");
            verify(child(card(1), "cardProgress").visible);
            mouseClick(card(1));
            compare(played()[1], 4360);
            mouseClick(card(0));
            compare(played(), ["S2E1.mkv", 0]);
            // Keyboard.
            const list = home.continueShelf.list;
            list.currentIndex = 1;
            list.forceActiveFocus(Qt.TabFocusReason);
            keyClick(Qt.Key_Return);
            compare(played()[1], 4360);
        }

        function test_featuredItem() {
            fill();
            const hero = current().hero;
            verify(child(hero, "heroKicker").visible);
            compare(hero.titleText.text, "Frekans");
            compare(hero.playButton.text, "Oynat · S2 B1");
            verify(!child(hero, "heroProgress").visible);
            mouseClick(hero.playButton);
            compare(played(), ["S2E1.mkv", 0]);

            playback("id = " + testCase.episodes[1], 1720, false, 300);
            TestEnv.refreshLibrary();
            compare(hero.playButton.text, "Devam et · S2 B1");
            verify(child(hero, "heroProgress").visible);
            const bar = child(hero, "detailProgress");
            const label = child(hero, "detailProgressText");
            tryVerify(() => Math.abs(bar.y + bar.height / 2 - label.y - label.height / 2) <= 1);
            mouseClick(hero.playButton);
            compare(played(), ["S2E1.mkv", 1720]);

            playback("movie_id = " + testCase.movieId, 4360, false, 400);
            TestEnv.refreshLibrary();
            compare(hero.titleText.text, "Tuz Gölü");
            compare(hero.playButton.text, "Devam et (01:12:40)");
            mouseClick(hero.playButton);
            compare(played()[1], 4360);
            mouseClick(hero.detailsButton);
            compare(current().objectName, "moviePage");
        }

        function test_menu() {
            fill();
            const home = current();
            let menu = openMenu(1);
            compare(menu.itemAt(0).text, "Detaylar");
            compare(menu.itemAt(1).text, "İzlendi olarak işaretle");
            compare(menu.itemAt(3).text, "Listeden kaldır");
            mouseClick(menu.itemAt(0));
            compare(current().objectName, "moviePage");
            Router.back();
            compare(current(), home);

            // Watched: the series goes on with nothing after S2 E1.
            menu = openMenu(0);
            mouseClick(menu.itemAt(1));
            tryCompare(home.continueShelf, "count", 1);
            compare(card(0).title, "Tuz Gölü");
            tryCompare(menu, "visible", false);

            let dialog = askRemove(0);
            compare(dialog.title, "“Tuz Gölü” listeden kaldırılsın mı?");
            verify(findChild(dialog.contentItem, "removeContinueText").text.startsWith("Kaldığın yer silinir"));
            verify(dialog.rejectButton.activeFocus);
            mouseClick(dialog.rejectButton);
            tryCompare(dialog, "visible", false);
            compare(home.continueShelf.count, 1);
            dialog = askRemove(0);
            mouseClick(dialog.acceptButton);
            tryCompare(home.continueShelf, "visible", false);
            Router.openMovie(testCase.movieId);
            compare(current().movie.savedPosition, 0);
        }

        function test_removedSeries() {
            fill();
            const home = current();
            // A right click opens nothing.
            mouseClick(card(0), 20, 20, Qt.RightButton);
            verify(!home.continueMenu.visible);
            compare(current(), home);
            const dialog = askRemove(0);
            verify(findChild(dialog.contentItem, "removeContinueText").text.startsWith("Bir bölümünü"));
            mouseClick(dialog.acceptButton);
            tryCompare(home.continueShelf, "count", 1);
            compare(card(0).title, "Tuz Gölü");
        }

        function test_offline() {
            fill();
            const home = current();
            verify(TestEnv.unmount(TestEnv.path("disk")));
            tryCompare(card(0), "available", false);
            compare(home.continueShelf.count, 2);
            verify(child(card(0), "offlineVeil").visible);
            verify(child(card(0), "offlineBadge").visible);
            verify(child(home.hero, "offlineBadge").visible);
        }

        // Played to 20 minutes and closed: Home knows without being asked.
        function test_updatedAfterPlaying() {
            const home = current();
            verify(!home.continueShelf.visible);
            Router.openMovie(testCase.movieId);
            mouseClick(child(current(), "detailPlay"));
            const player = current();
            compare(player.objectName, "playerScreen");
            Player.attachEngine(engine);
            Player.open(player.filePath, 0, player.fileId);
            tryVerify(() => engine.callNames().indexOf("load") >= 0);
            engine.emitDuration(7080);
            engine.emitFileLoaded();
            engine.emitPosition(1199.5);
            engine.emitPosition(1200);
            Player.detachEngine(engine);
            Router.goHome();
            tryCompare(home.continueShelf, "count", 1, 500);
            compare(current(), home);
            compare(card(0).title, "Tuz Gölü");
            compare(card(0).minutesLeft, 98);
        }

        function test_longTextsFit_data() {
            return [
                        {
                            "tag": "tr"
                        },
                        {
                            "tag": "en"
                        }
                    ];
        }

        function test_longTextsFit(data) {
            LanguageManager.setLanguage(data.tag);
            verify(TestEnv.sql("UPDATE series SET title = '" + "Uzun Bir Dizi Adı ".repeat(12) + "', overview = '"
                               + "Uzun özet metni. ".repeat(40) + "'"));
            fill();
            playback("id = " + testCase.episodes[1], 1720, false, 300);
            TestEnv.refreshLibrary();
            const hero = current().hero;
            const body = child(hero, "heroBody");
            verify(body.mapToItem(root, 0, 0).y >= Theme.topbarHeight, "under the top bar: " + body.mapToItem(root, 0,
                                                                                                              0).y);
            verify(hero.titleText.truncated);
            for (const button of [hero.playButton, hero.detailsButton])
                verify(button.width >= button.implicitWidth);
        }
    }
}
