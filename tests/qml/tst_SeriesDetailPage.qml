// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import Makara
import MakaraTest

// T-021 (US-008): the series detail page in the real shell on the fake service graph. Header facts and the button for
// the next episode, episode rows (watched, progress, up next, placeholder), season selector with specials last, the
// resume choice, the menus, keyboard use, offline look and the fit at 1024 x 640 in Turkish and English.
// Library: S1 E1-E3 (E1 watched, E2 stopped at 28:40), S2 E1-E12, one special.
Item {
    id: root

    width: 1024
    height: 640

    AppShell {
        id: shell

        anchors.fill: parent
        focus: true
    }

    SignalSpy {
        id: spy
    }

    TestCase {
        id: testCase

        property real seriesId: 0
        property var files: ({})

        function current() {
            tryCompare(shell.stack, "busy", false);
            return shell.stack.currentItem;
        }

        function openSeries() {
            Router.openSeries(testCase.seriesId);
            const page = current();
            compare(page.objectName, "seriesPage");
            verify(page.valid);
            tryVerify(() => page.list.contentY === page.minContentY);
            return page;
        }

        function child(item, name) {
            const found = findChild(item, name);
            verify(found !== null, "no " + name);
            return found;
        }

        function rowAt(page, index) {
            page.list.positionViewAtIndex(index, ListView.Center);
            const row = page.list.itemAtIndex(index);
            verify(row !== null, "no row " + index);
            return row;
        }

        function playback(season, episode, position, watched) {
            verify(TestEnv.sql(
                       "INSERT OR REPLACE INTO playback_state (file_id, position_s, duration_s, watched) VALUES ("
                       + testCase.files["" + season + "x" + episode] + ", " + (position > 0 ? position : "NULL")
                       + ", 3000, " + (watched ? 1 : 0) + ")"));
            TestEnv.refreshLibrary();
        }

        // The player on top: its file and start position; goes back to the page.
        function played(page) {
            const player = current();
            compare(player.objectName, "playerScreen");
            const result = [player.filePath.split("/").pop(), player.startPosition];
            Router.back();
            compare(current(), page);
            return result;
        }

        name: "SeriesDetailPage"
        when: windowShown

        function init() {
            LanguageManager.setLanguage("tr");
            TestEnv.clearLibrary();
            TestEnv.clearVolumes();
            Router.start();
            TestEnv.mount("1111-AAAA", TestEnv.makeDir("disk"), "ARSIV");
            const folder = TestEnv.addVolumeFolder("disk/Diziler");
            verify(folder > 0);
            // addShelfItem adds S1 E1 with its file.
            testCase.seriesId = TestEnv.addShelfItem(folder, "series", "Frekans", 2017, 10, {
                                                         "overview": "Bir radyo istasyonu."
                                                     });
            verify(testCase.seriesId > 0);
            verify(TestEnv.sql(
                       "DELETE FROM media_files WHERE episode_id IN (SELECT id FROM episodes WHERE series_id = "
                       + testCase.seriesId + ")"));
            verify(TestEnv.sql("DELETE FROM episodes WHERE series_id = " + testCase.seriesId));
            const files = {};
            const add = (season, episode) => {
                files["" + season + "x" + episode] = TestEnv.addEpisodeFile(folder, testCase.seriesId, season, episode);
                verify(files["" + season + "x" + episode] > 0);
            };
            add(0, 1);
            for (let e = 1; e <= 12; ++e)
                add(2, e);
            for (let e = 1; e <= 3; ++e)
                add(1, e);
            testCase.files = files;
            TestEnv.writeImage("stills/1.png");
            verify(TestEnv.sql("UPDATE series SET last_air_year = 2020 WHERE id = " + testCase.seriesId));
            verify(TestEnv.sql("INSERT OR IGNORE INTO genres (tmdb_id, name) VALUES (18, 'Dram')"));
            verify(TestEnv.sql("INSERT INTO series_genres (series_id, genre_id) VALUES (" + testCase.seriesId
                               + ", 18)"));
            verify(TestEnv.sql("UPDATE episodes SET title = 'Pilot', overview = 'İlk bölüm.', runtime_min = 52,"
                               + " still_file = 'stills/1.png' WHERE season = 1 AND episode = 1"));
            playback(1, 1, 0, true);
            playback(1, 2, 1720, false);
        }

        function test_headerAndRows() {
            const page = openSeries();
            compare(child(page, "detailTitle").text, "Frekans");
            compare(page.detailHeader.meta[0], "2017–2020");
            compare(page.detailHeader.meta[1], "Dram");
            compare(page.detailHeader.meta[2], qsTrId("season_count", 2)); // the specials are not a season
            compare(child(page, "detailWatchedCount").text, "1/16 bölüm izlendi");
            compare(child(page, "detailPlay").text, "Devam et · S1 B2");
            compare(child(page, "detailProgressText").text, "S1 B2 · 22 dk kaldı");
            compare(page.seasonSelector.currentText, "Sezon 1");
            compare(page.list.count, 3); // only what is on disk
            const first = rowAt(page, 0);
            compare(child(first, "episodeNumber").text, "1");
            compare(child(first, "episodeTitle").text, "Pilot");
            compare(child(first, "episodeRuntime").text, Fmt.durationMinutes(52));
            compare(child(first, "episodeOverview").text, "İlk bölüm.");
            compare(child(first, "episodeOverview").maximumLineCount, 2);
            tryCompare(child(first, "episodeStill"), "status", Image.Ready);
            verify(child(first, "watchedDot").visible);
            verify(!child(first, "episodeProgress").visible);
            verify(!child(first, "nextBadge").visible);
            const second = rowAt(page, 1);
            compare(child(second, "episodeTitle").text, "S1 B2"); // no title known
            verify(child(second, "stillPlaceholder").visible);
            verify(child(second, "episodeProgress").visible);
            verify(child(second, "nextBadge").visible);
            verify(child(second, "nextBar").visible);
            verify(!child(second, "watchedDot").visible);
        }

        function test_nextEpisode() {
            // Not started: "Play"; the page opens with the next episode's season.
            playback(1, 2, 0, true);
            playback(1, 3, 0, true);
            let page = openSeries();
            compare(child(page, "detailPlay").text, "Oynat · S2 B1");
            compare(page.seasonSelector.currentSeason, 2);
            mouseClick(child(page, "detailPlay"));
            compare(played(page), ["S2E1.mkv", 0]);
            // Resumed from its saved position.
            playback(2, 1, 300, false);
            compare(child(page, "detailPlay").text, "Devam et · S2 B1");
            mouseClick(child(page, "detailPlay"));
            compare(played(page), ["S2E1.mkv", 300]);
        }

        function test_seasonSelector() {
            const page = openSeries();
            const menu = page.seasonSelector.menu;
            page.seasonSelector.forceActiveFocus(Qt.TabFocusReason);
            keyClick(Qt.Key_Return);
            tryCompare(menu, "opened", true);
            compare(menu.count, 3);
            compare(menu.itemAt(0).text, "Sezon 1");
            compare(menu.itemAt(1).text, "Sezon 2");
            compare(menu.itemAt(1).hint, "12 bölüm");
            compare(menu.itemAt(2).text, "Özel bölümler");
            verify(menu.itemAt(0).current);
            keyClick(Qt.Key_Down);
            keyClick(Qt.Key_Return);
            tryCompare(page.list, "count", 12);
            compare(page.seasonSelector.currentText, "Sezon 2");
            compare(child(page, "seasonEpisodeCount").text, "12 bölüm");
            tryVerify(() => page.seasonSelector.visualFocus);
            // Specials, by mouse.
            mouseClick(page.seasonSelector);
            tryCompare(menu, "opened", true);
            mouseClick(menu.itemAt(2));
            tryCompare(page.list, "count", 1);
            compare(page.seasonSelector.currentText, "Özel bölümler");
            // Back from the player keeps the season.
            mouseClick(rowAt(page, 0));
            compare(played(page), ["S0E1.mkv", 0]);
            compare(page.series.selectedSeason, 0);
        }

        function test_clickPlaysOrAsks() {
            const page = openSeries();
            mouseClick(rowAt(page, 2));
            compare(played(page), ["S1E3.mkv", 0]);
            const dialog = page.choiceDialog;
            for (const choice of [["acceptButton", 1720], ["alternativeButton", 0]]) {
                mouseClick(rowAt(page, 1));
                tryCompare(dialog, "opened", true);
                compare(findChild(dialog.contentItem, "choiceText").text, "Bu bölümü 00:28:40 noktasında bırakmıştın.");
                compare(dialog.acceptButton.text, "Devam et (00:28:40)");
                compare(dialog.alternativeButton.text, "Baştan başla");
                wait(50); // the button row is laid out with the next frame
                mouseClick(dialog[choice[0]]);
                compare(played(page), ["S1E2.mkv", choice[1]]);
            }
            mouseClick(rowAt(page, 1));
            tryCompare(dialog, "opened", true);
            keyClick(Qt.Key_Escape);
            tryCompare(dialog, "visible", false);
            compare(current(), page);
        }

        function test_menus() {
            const page = openSeries();
            // Right click on a watched episode, the "…" button of an unwatched one.
            mouseClick(rowAt(page, 0), 300, 40, Qt.RightButton);
            tryCompare(page.episodeMenu, "opened", true);
            compare(page.episodeMenu.itemAt(1).text, qsTrId("mark_unwatched"));
            mouseClick(page.episodeMenu.itemAt(1));
            verify(!child(rowAt(page, 0), "watchedDot").visible);
            tryCompare(page.episodeMenu, "visible", false);
            mouseClick(child(rowAt(page, 2), "episodeMore"));
            tryCompare(page.episodeMenu, "opened", true);
            compare(page.episodeMenu.itemAt(1).text, qsTrId("mark_watched"));
            // The "…" button sits at the right edge of the window: the menu moves in instead of getting narrower.
            const entry = page.episodeMenu.itemAt(1);
            verify(page.episodeMenu.width >= Theme.menuMinWidth, "menu width " + page.episodeMenu.width);
            verify(entry.width >= entry.implicitWidth);
            verify(entry.mapToItem(root, entry.width, 0).x <= root.width);
            mouseClick(page.episodeMenu.itemAt(1));
            verify(child(rowAt(page, 2), "watchedDot").visible);
            verify(!child(rowAt(page, 0), "watchedDot").visible);
            tryCompare(page.episodeMenu, "visible", false);

            child(page, "seasonActions").forceActiveFocus(Qt.TabFocusReason);
            keyClick(Qt.Key_Return);
            tryCompare(page.seasonMenu, "opened", true);
            compare(page.seasonMenu.itemAt(0).text, qsTrId("mark_season_watched"));
            mouseClick(page.seasonMenu.itemAt(0));
            for (let i = 0; i < 3; ++i)
                verify(child(rowAt(page, i), "watchedDot").visible);
            compare(child(page, "detailWatchedCount").text, "3/16 bölüm izlendi");
            tryCompare(page.seasonMenu, "visible", false);

            spy.target = page;
            spy.signalName = "fixMatchRequested";
            spy.clear();
            child(page, "detailMore").forceActiveFocus(Qt.TabFocusReason);
            keyClick(Qt.Key_Return);
            tryCompare(page.moreMenu, "opened", true);
            mouseClick(page.moreMenu.itemAt(0));
            compare(spy.count, 1);
            tryCompare(shell.fixMatchDialog, "opened", true);
            shell.fixMatchDialog.reject();
            tryCompare(shell.fixMatchDialog, "visible", false);
        }

        function test_keyboard() {
            verify(Router.openBrowse("series"));
            const grid = current();
            const page = openSeries();
            verify(child(page, "detailPlay").activeFocus);
            keyClick(Qt.Key_Tab); // more
            keyClick(Qt.Key_Tab);
            verify(page.seasonSelector.activeFocus);
            keyClick(Qt.Key_Tab);
            verify(child(page, "seasonActions").activeFocus);
            keyClick(Qt.Key_Tab);
            verify(page.list.activeFocus);
            compare(page.list.currentIndex, 1); // the next episode
            verify(page.list.currentItem.showFocus);
            keyClick(Qt.Key_Menu);
            tryCompare(page.episodeMenu, "opened", true);
            keyClick(Qt.Key_Escape);
            tryCompare(page.episodeMenu, "visible", false);
            keyClick(Qt.Key_Down);
            compare(page.list.currentIndex, 2);
            // The current row is in view, below the top bar.
            const y = page.list.currentItem.mapToItem(page, 0, 0).y;
            verify(y >= Theme.topbarHeight && y + page.list.currentItem.height <= page.height);
            keyClick(Qt.Key_Return);
            compare(played(page), ["S1E3.mkv", 0]);
            compare(page.list.currentIndex, 2);
            // Back to the head: it scrolls into view.
            child(page, "detailPlay").forceActiveFocus(Qt.BacktabFocusReason);
            tryCompare(page.list, "contentY", page.minContentY);
            verify(child(page, "detailPlay").mapToItem(page, 0, 0).y >= Theme.topbarHeight);
            keyClick(Qt.Key_Escape);
            compare(current(), grid);
        }

        function test_offline() {
            const page = openSeries();
            verify(TestEnv.unmount(TestEnv.path("disk")));
            tryVerify(() => child(page, "detailOfflineBadge").visible);
            compare(child(page, "detailOfflineBadge").text, "ARSIV bağlı değil");
            verify(child(rowAt(page, 0), "offlineVeil").visible);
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
            verify(TestEnv.sql("UPDATE series SET title = '" + "Uzun Dizi Adı ".repeat(12) + "', overview = '"
                               + "Uzun özet. ".repeat(60) + "'"));
            verify(TestEnv.sql("UPDATE episodes SET title = '" + "Uzun Bölüm Adı ".repeat(12) + "', overview = '"
                               + "Uzun özet. ".repeat(60) + "', runtime_min = 125"));
            const page = openSeries();
            const button = child(page, "detailPlay");
            verify(button.width >= button.implicitWidth);
            const row = rowAt(page, 1);
            verify(child(row, "episodeTitle").truncated);
            const badge = child(row, "nextBadge");
            const runtime = child(row, "episodeRuntime");
            verify(badge.mapToItem(row, badge.width, 0).x <= runtime.mapToItem(row, 0, 0).x);
            verify(child(row, "episodeOverview").lineCount <= 2);
            page.activate(row.model);
            tryCompare(page.choiceDialog, "opened", true);
            for (const name of ["rejectButton", "alternativeButton", "acceptButton"])
                verify(page.choiceDialog[name].width >= page.choiceDialog[name].implicitWidth - 0.5, name
                       + " is cut off");
            page.choiceDialog.close();
            tryCompare(page.choiceDialog, "visible", false);
        }
    }
}
