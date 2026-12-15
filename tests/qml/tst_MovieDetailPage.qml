// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import Makara
import MakaraTest

// T-020 (US-007): the movie detail page in the real shell on the fake service graph. Facts and images, the three play
// states (saved position, not started, watched) and what they open the player with, the "…" menu, the offline look,
// Back to the grid, and the fit of long texts at 1024 x 640 in Turkish and English.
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
        id: watchedSpy

        signalName: "watchedChangeRequested"
    }

    SignalSpy {
        id: fixSpy

        signalName: "fixMatchRequested"
    }

    TestCase {
        id: testCase

        property real movieId: 0

        function current() {
            tryCompare(shell.stack, "busy", false);
            return shell.stack.currentItem;
        }

        function openMovie() {
            Router.openMovie(testCase.movieId);
            const page = current();
            compare(page.objectName, "moviePage");
            verify(page.valid);
            return page;
        }

        function child(page, name) {
            const item = findChild(page, name);
            verify(item !== null, "no " + name);
            return item;
        }

        // The player page opened by `button`: the file and where it starts.
        function playedWith(page, button) {
            mouseClick(child(page, button));
            const player = current();
            compare(player.objectName, "playerScreen");
            verify(player.filePath.endsWith(".mkv"));
            const start = player.startPosition;
            Router.back();
            compare(current(), page);
            return start;
        }

        function addMovie(folder, title, images) {
            testCase.movieId = TestEnv.addShelfItem(folder, "movie", title, 2019, 10, images ?? {});
            verify(testCase.movieId > 0);
            verify(TestEnv.sql("UPDATE movies SET runtime_min = 118, rating = 7.4 WHERE id = " + testCase.movieId));
            verify(TestEnv.sql(
                       "INSERT OR IGNORE INTO genres (tmdb_id, name) VALUES (878, 'Bilim Kurgu'), (53, 'Gerilim')"));
            verify(TestEnv.sql("INSERT INTO movie_genres (movie_id, genre_id) VALUES (" + testCase.movieId
                               + ", 878), (" + testCase.movieId + ", 53)"));
            TestEnv.refreshLibrary();
        }

        name: "MovieDetailPage"
        when: windowShown

        function init() {
            LanguageManager.setLanguage("tr");
            root.width = 1024;
            root.height = 640;
            TestEnv.clearLibrary();
            TestEnv.clearVolumes();
            Router.start();
            TestEnv.mount("1111-AAAA", TestEnv.makeDir("disk"), "ARSIV");
            const folder = TestEnv.addVolumeFolder("disk/Filmler");
            verify(folder > 0);
            TestEnv.writeImage("posters/m.png");
            TestEnv.writeImage("backdrops/m.png");
            addMovie(folder, "Tuz Gölü", {
                         "poster": "posters/m.png",
                         "backdrop": "backdrops/m.png",
                         "overview": "Bir yol hikâyesi."
                     });
        }

        function test_factsAndImages() {
            const page = openMovie();
            compare(page.title, "Tuz Gölü");
            compare(child(page, "detailTitle").text, "Tuz Gölü");
            compare(page.detailHeader.meta.length, 3);
            compare(page.detailHeader.meta[0], "2019");
            compare(page.detailHeader.meta[1], Fmt.durationMinutes(118));
            compare(page.detailHeader.meta[2], "Bilim Kurgu, Gerilim");
            compare(page.detailHeader.rating, "7,4");
            compare(child(page, "detailOverview").text, "Bir yol hikâyesi.");
            verify(page.detailHeader.height >= Math.round(page.height * 0.68));
            verify(!child(page, "detailFallback").visible);
            tryCompare(child(page, "detailBackdrop"), "status", Image.Ready);
            verify(child(page, "factFile").text.endsWith(".mkv"));
            verify(child(page, "factFolder").text.indexOf("/disk/Filmler") > 0);
            compare(child(page, "factDisk").text, "ARSIV");
            compare(child(page, "factStatus").text, qsTrId("st_online"));
            verify(!child(page, "factResolution").visible);
            verify(!child(page, "detailOfflineBadge").visible);
            verify(!shell.topBar.solid);
        }

        function test_playStates_data() {
            return [
                        {
                            "tag": "notStarted",
                            "position": 0,
                            "watched": false
                        },
                        {
                            "tag": "resumable",
                            "position": 4360,
                            "watched": false
                        },
                        {
                            "tag": "watched",
                            "position": 4360,
                            "watched": true
                        }
                    ];
        }

        function test_playStates(data) {
            if (data.position > 0)
                verify(TestEnv.setMoviePlayback(testCase.movieId, data.position, 7080, data.watched));
            const page = openMovie();
            const resumable = data.tag === "resumable";
            compare(child(page, "detailPlay").text, resumable ? "Devam et (01:12:40)" : "Oynat");
            compare(child(page, "detailStartOver").visible, resumable);
            compare(child(page, "detailProgressText").visible, resumable);
            if (resumable)
                compare(child(page, "detailProgressText").text, "46 dk kaldı");
            compare(child(page, "detailWatchedBadge").visible, data.watched);
            compare(playedWith(page, "detailPlay"), resumable ? 4360 : 0);
            if (resumable)
                compare(playedWith(page, "detailStartOver"), 0);
        }

        // The page follows what was saved while the player covered it.
        function test_savedPositionAfterPlaying() {
            const page = openMovie();
            mouseClick(child(page, "detailPlay"));
            compare(current().objectName, "playerScreen");
            verify(TestEnv.setMoviePlayback(testCase.movieId, 60, 7080, false));
            Router.back();
            compare(current(), page);
            compare(child(page, "detailPlay").text, "Devam et (00:01:00)");
        }

        function test_moreMenu() {
            const page = openMovie();
            watchedSpy.target = page;
            fixSpy.target = page;
            watchedSpy.clear();
            fixSpy.clear();
            const more = child(page, "detailMore");
            more.forceActiveFocus(Qt.TabFocusReason);
            keyClick(Qt.Key_Return);
            tryCompare(page.moreMenu, "opened", true);
            compare(page.moreMenu.itemAt(0).text, qsTrId("mark_watched"));
            compare(page.moreMenu.itemAt(1).text, qsTrId("fix_match"));
            mouseClick(page.moreMenu.itemAt(0));
            tryCompare(page.moreMenu, "visible", false);
            compare(watchedSpy.count, 1);
            compare(watchedSpy.signalArguments[0][1], true);
            mouseClick(more);
            tryCompare(page.moreMenu, "opened", true);
            mouseClick(page.moreMenu.itemAt(1));
            compare(fixSpy.count, 1);
            tryCompare(page.moreMenu, "visible", false);
            verify(TestEnv.setMoviePlayback(testCase.movieId, 0, 7080, true));
            TestEnv.refreshLibrary();
            compare(page.moreMenu.itemAt(0).text, qsTrId("mark_unwatched"));
        }

        function test_offline() {
            const page = openMovie();
            verify(TestEnv.unmount(TestEnv.path("disk")));
            tryVerify(() => child(page, "detailOfflineBadge").visible);
            compare(child(page, "detailOfflineBadge").text, "ARSIV bağlı değil");
            verify(child(page, "detailVeil").visible);
            compare(child(page, "factStatus").text, qsTrId("st_offline"));
        }

        function test_withoutImages() {
            verify(TestEnv.sql("UPDATE movies SET poster_file = NULL, backdrop_file = NULL"));
            const page = openMovie();
            verify(child(page, "detailFallback").visible);
            verify(child(page, "detailPoster").placeholderShown);
        }

        // Keyboard: the grid's Enter opens the page with the focus on "Play"; Esc and the Back button return.
        function test_backToTheGrid() {
            verify(Router.openBrowse("movies"));
            const grid = current();
            tryVerify(() => !grid.loading);
            for (const leave of [() => keyClick(Qt.Key_Escape), page => mouseClick(child(page, "detailBack"))]) {
                const page = openMovie();
                verify(child(page, "detailPlay").activeFocus);
                leave(page);
                compare(current(), grid);
            }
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
            const longTitle = "Uzun Bir Film Adı ".repeat(12).trim();
            verify(TestEnv.sql("UPDATE movies SET title = '" + longTitle + "', overview = '"
                               + "Uzun özet metni. ".repeat(40) + "'"));
            verify(TestEnv.setMoviePlayback(testCase.movieId, 4360, 7080, false));
            const page = openMovie();
            const title = child(page, "detailTitle");
            verify(title.truncated); // elided, the whole title in the tool tip (AppText)
            for (const name of ["detailTitle", "detailPlay", "detailStartOver", "detailMore", "detailOverview"]) {
                const item = child(page, name);
                const left = item.mapToItem(page, 0, 0).x;
                verify(left >= page.gutter && left + item.width <= page.width - page.gutter + 0.5, name + " overflows");
            }
            for (const name of ["detailPlay", "detailStartOver"])
                verify(child(page, name).width >= child(page, name).implicitWidth, name + " is cut off");
            // Nothing of the header slides under the top bar.
            verify(title.mapToItem(page.detailHeader, 0, 0).y >= Theme.topbarHeight);
        }
    }
}
