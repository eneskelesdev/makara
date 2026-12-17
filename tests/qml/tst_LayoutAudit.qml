// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import QtTest
import Makara
import MakaraTest

// T-036 (US-034, NFR-13): every main screen, state and dialog at 1024 x 640, opened in Turkish, switched to English
// and back while it is open:
//  - no text is cut off or leaves the window; only texts that hold library data may be elided, and only in an AppText
//    (which shows the full text as its tool tip);
//  - every text follows the language: one that stays the same is data, a name or a technical value, not a word of ours.
// Library data of the fixture is recognizable: each of its words starts with "Zz".
Item {
    id: root

    readonly property string longTitle:
    "Zzuzun Zzbaslikli Zzfilmin Zzpencereye Zzsigmayacak Zzkadar Zzuzun Zzolan Zzadi"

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

    Component {
        id: playerComponent

        PlayerPage {
            anchors.fill: parent
            useVideoSurface: false
            engine: engine
            filePath: "/zz/" + root.longTitle + ".mkv"
        }
    }

    Component {
        id: scanCardComponent

        ScanProgressCard {
            width: root.width - 2 * Theme.pagePadding
            itemCount: 1234
        }
    }

    Component {
        id: scanPillComponent

        ScanStatusPill {}
    }

    Component {
        id: badTextsComponent

        Column {
            AppText {
                width: 40
                text: "Literal text"
            }
            AppText {
                width: 40
                elide: Text.ElideNone
                //% "Settings"
                text: qsTrId("nav_settings")
            }
            Text {
                width: 40
                elide: Text.ElideRight
                text: root.longTitle
            }
            AppText {
                x: root.width - 10
                //% "Settings"
                text: qsTrId("nav_settings")
            }
        }
    }

    TestCase {
        id: testCase

        // Words that are the same in both languages: names, licences, codecs, keys, units.
        readonly property var sameInBoth: ["Makara", "TMDB", "API", "English", "Türkçe", "UUID", "Esc", "Shift+Z", "ms",
            "Disk", "Normal", "Interop", "offscreen", "OpenSubtitles", "OpenSubtitles.com", "opensubtitles.com"]
        property var problems: []
        property var player: null
        property real archive: 0
        property real movie: 0
        property real series: 0
        property real unmatchedFile: 0

        // ------------------------------------------------------------------ walking the scene
        function collect(item, out) {
            if (!item || !item.visible || item.opacity === 0)
                return out;
            if (item instanceof Text) {
                if (item.text !== "")
                    out.push(item);
                return out;
            }
            for (let i = 0; i < item.children.length; ++i)
                collect(item.children[i], out);
            return out;
        }

        function visibleTexts() {
            return collect(T.Overlay.overlay, collect(root, []));
        }

        function plain(text) {
            return text.replace(/<[^>]*>/g, "");
        }

        function isData(text) {
            return /Zz|zz/.test(text);
        }

        // In a shelf (or another list that scrolls sideways) items may reach past the window.
        function scrollsSideways(item) {
            for (let p = item.parent; p; p = p.parent)
                if (p.contentX !== undefined && p.contentWidth > p.width + 1)
                    return true;
            return false;
        }

        function layoutProblems(texts) {
            const problems = [];
            for (const t of texts) {
                const name = "'" + plain(t.text) + "' (" + t.objectName + ")";
                if (t.truncated && !(t instanceof AppText))
                    problems.push(name + " is elided without a tool tip");
                else if (t.truncated && !isData(t.text))
                    problems.push(name + " is cut off: " + t.implicitWidth + " > " + t.width);
                if (t.elide === Text.ElideNone && t.wrapMode === Text.NoWrap && t.implicitWidth > t.width + 0.5)
                    problems.push(name + " is wider than its item: " + t.implicitWidth + " > " + t.width);
                if (!t.truncated && t.contentHeight > t.height + 1)
                    problems.push(name + " is higher than its item: " + t.contentHeight + " > " + t.height);
                const x = t.mapToItem(root, 0, 0).x;
                if ((x < -0.5 || x + t.width > root.width + 0.5) && !scrollsSideways(t))
                    problems.push(name + " leaves the window: " + x + " + " + t.width);
            }
            return problems;
        }

        // The words and decimal numbers of `text` that should differ between the languages (no \p{L} in QML's regexes).
        function isOwnWord(word) {
            if (isData(word) || testCase.sameInBoth.indexOf(word) >= 0)
                return false;
            if (/^[0-9]+[.,][0-9]+x?$/.test(word))
                return true;
            return word.length > 1 && !/[0-9/_•]/.test(word) && word.toLowerCase() !== word.toUpperCase();
        }

        function ownWords(text) {
            const trim = word => word.replace(/^[("“]+/, "").replace(/[)"”.,:;?…]+$/, "");
            const trimmed = plain(text).split(/\s+/).map(word => trim(word));
            return trimmed.filter(word => isOwnWord(word));
        }

        // Settings > About lists names and licences and TMDB's own English sentence.
        function isFixed(item) {
            for (let p = item; p; p = p.parent)
                if (["componentName", "componentLicense", "tmdbAttribution", "versionText"].indexOf(p.objectName) >= 0)
                    return true;
            return false;
        }

        function settle() {
            tryCompare(shell.stack, "busy", false);
            wait(60);
        }

        // Audits what is on the screen now, in both languages; cleanup() reports the problems.
        function audit(name) {
            const found = [];
            const seen = {};
            let fixed = [];
            for (const step of ["tr", "en", "tr again"]) {
                LanguageManager.setLanguage(step.substring(0, 2));
                settle();
                const items = visibleTexts();
                verify(items.length > 0);
                seen[step] = items.map(t => t.text);
                if (step === "tr")
                    fixed = items.map(t => isFixed(t));
                found.push(...layoutProblems(items).map(p => step + ": " + p));
            }
            if (seen["tr"].join("\n") !== seen["tr again"].join("\n"))
                found.push("not the same Turkish texts again: " + seen["tr again"].filter(text => seen["tr"].indexOf(
                                                                                              text) < 0).join(" | "));
            if (seen["tr"].length !== seen["en"].length)
                found.push("not the same number of texts: " + seen["tr"].length + ", " + seen["en"].length);
            seen["tr"].forEach((text, i) => {
                                   if (!fixed[i] && seen["en"].indexOf(text) >= 0 && ownWords(text).length > 0)
                                   found.push("the same in both languages: '" + text + "'");
                               });
            testCase.problems.push(...found.map(p => name + ": " + p));
        }

        function current() {
            tryCompare(shell.stack, "busy", false);
            return shell.stack.currentItem;
        }

        function child(parent, name) {
            const item = findChild(parent, name);
            verify(item !== null, name + " not found");
            return item;
        }

        function opened(dialog) {
            tryCompare(dialog, "opened", true);
        }

        // ------------------------------------------------------------------ the library
        function fillLibrary() {
            TestEnv.mount("1111-AAAA", TestEnv.makeDir("disk"), "ZzARSIV");
            TestEnv.mount("2222-BBBB", TestEnv.makeDir("disk2"), "ZzYEDEK");
            testCase.archive = TestEnv.addVolumeFolder("disk/ZzFilmler");
            const spare = TestEnv.addVolumeFolder("disk2/ZzDiziler");
            verify(testCase.archive > 0 && spare > 0);
            TestEnv.writeImage("backdrops/zz.png");
            testCase.movie = TestEnv.addShelfItem(testCase.archive, "movie", root.longTitle, 2019, 300, {
                                                      "backdrop": "backdrops/zz.png",
                                                      "overview": (root.longTitle + ". ").repeat(6)
                                                  });
            testCase.series = TestEnv.addShelfItem(spare, "series", "Zzdizi", 2017, 200, {
                                                       "overview": (root.longTitle + ". ").repeat(6)
                                                   });
            verify(testCase.movie > 0 && testCase.series > 0);
            verify(TestEnv.addShelfItem(testCase.archive, "pendingMovie", "Zzbekleyen", 2020, 100) > 0);
            for (let e = 2; e <= 4; ++e)
                verify(TestEnv.addEpisodeFile(spare, testCase.series, 1, e) > 0);
            verify(TestEnv.addEpisodeFile(spare, testCase.series, 2, 1) > 0);
            verify(TestEnv.sql("UPDATE episodes SET title = '" + root.longTitle
                               + "', runtime_min = 52 WHERE episode = 2"));
            verify(TestEnv.sql("INSERT OR IGNORE INTO genres (tmdb_id, name) VALUES (18, 'Zzdram')"));
            verify(TestEnv.sql("INSERT INTO series_genres (series_id, genre_id) VALUES (" + testCase.series + ", 18)"));
            verify(TestEnv.sql("INSERT INTO movie_genres (movie_id, genre_id) VALUES (" + testCase.movie + ", 18)"));
            verify(TestEnv.setMoviePlayback(testCase.movie, 1200, 6000, false));
            verify(TestEnv.sql(
                       "INSERT INTO playback_state (file_id, position_s, duration_s, watched) SELECT f.id, 1720, 3000,"
                       + " 0 FROM media_files f JOIN episodes e ON e.id = f.episode_id WHERE e.season = 1"
                       + " AND e.episode = 2"));
            for (const [title, reason, extra] of [[root.longTitle, "no_result", 0], ["Zzbelirsiz", "ambiguous", 0],
                                                  ["Zzcozulemeyen", "parse_failed", 0], ["Zzfragman", "parse_failed",
                                                                                         1]]) {
                const id = TestEnv.addShelfItem(testCase.archive, "unmatched", title, 0, 1);
                testCase.unmatchedFile = testCase.unmatchedFile || id;
                verify(TestEnv.sql("UPDATE media_files SET unmatched_reason = '" + reason + "', is_extra = " + extra
                                   + ", parsed_kind = 'movie', parsed_title = 'The Matrix', parsed_year = 1999 WHERE id = "
                                   + id));
            }
            TestEnv.refreshLibrary();
            compare(Library.mode, "home");
        }

        function unplug() {
            verify(TestEnv.unmount(TestEnv.path("disk")));
        }

        name: "LayoutAudit"
        when: windowShown

        function init() {
            failOnWarning(/ReferenceError|TypeError/);
            LanguageManager.setLanguage("tr");
            TestEnv.setTmdbKeys("test-key-0000", "");
            tryCompare(TmdbSettings, "loaded", true);
            verify(TestEnv.setTmdbOnline(true));
            TestEnv.setTmdbServerMode("normal");
            TestEnv.clearLibrary();
            TestEnv.clearVolumes();
            Unmatched.extrasShown = false;
            testCase.unmatchedFile = 0;
            Router.start();
        }

        function cleanup() {
            shell.fixMatchDialog.close();
            PlayGate.cancel();
            shell.toast.close();
            if (testCase.player) {
                testCase.player.destroy();
                testCase.player = null;
            }
            Router.goHome();
            current();
            tryVerify(() => collect(T.Overlay.overlay, []).length === 0);
            TestEnv.clearLibrary();
            TestEnv.clearVolumes();
            const problems = testCase.problems;
            testCase.problems = [];
            verify(problems.length === 0, problems.length + " problem(s):\n  " + problems.join("\n  "));
        }

        // The audit itself: each planted mistake is found.
        function test_auditFindsMistakes() {
            const bad = createTemporaryObject(badTextsComponent, root);
            audit("planted");
            const found = testCase.problems.join("\n");
            testCase.problems = [];
            bad.destroy();
            for (const expected of ["'Literal text' () is cut off", "the same in both languages: 'Literal text'",
                                    "is wider than its item", "is elided without a tool tip", "leaves the window"])
                verify(found.includes(expected), expected + " not in:\n" + found);
        }

        // ------------------------------------------------------------------ Home
        function test_setup() {
            audit("empty library");
            TestEnv.setTmdbKeys("", "");
            tryCompare(TmdbSettings, "hasKey", false);
            audit("empty library, no key");
            const folder = TestEnv.addLibraryFolder("bos/ZzFilmler");
            verify(TestEnv.addShelfItem(folder, "unmatched", "Zznope", 0, 10) > 0);
            TestEnv.refreshLibrary();
            verify(current().setupView.unmatchedLink.visible);
            audit("only unmatched files");
        }

        function test_home() {
            fillLibrary();
            const third = TestEnv.addShelfItem(testCase.archive, "movie", "Zzfilm", 2001, 50);
            verify(TestEnv.sql("INSERT INTO movie_genres (movie_id, genre_id) VALUES (" + third + ", 18)"));
            TestEnv.refreshLibrary();
            audit("home");
            const home = current();
            compare(home.genreShelves.count, 1);
            home.flickable.contentY = home.flickable.contentHeight - home.flickable.height;
            audit("home, shelves");
            home.flickable.contentY = 0;
            TestEnv.setTmdbKeys("", "");
            tryCompare(home.noKeyBanner, "visible", true);
            audit("home, no key");
            unplug();
            tryCompare(home.diskBanners, "count", 1);
            audit("home, offline");
            TestEnv.mount("1111-AAAA", TestEnv.path("disk"), "ZzARSIV");
            TestEnv.mountClone("1111-AAAA", TestEnv.makeDir("clone"), "ZzARSIV");
            tryVerify(() => home.diskBanners.count === 1 && home.diskBanners.itemAt(0).duplicate);
            audit("home, shared disk ID");
        }

        function test_scan() {
            const card = createTemporaryObject(scanCardComponent, root);
            const pill = createTemporaryObject(scanPillComponent, root, {
                                                   "y": 200
                                               });
            for (const item of [card, pill]) {
                item.scanState.folderName = "ZzFilmler";
                item.scanState.running = true;
            }
            audit("listing a folder");
            for (const item of [card, pill]) {
                item.scanState.done = 1234;
                item.scanState.total = 13800;
            }
            audit("scanning");
        }

        function test_toast() {
            for (const id of ["err_folder_read", "err_folder_dup"]) {
                shell.toast.showMessage(id, "error", [], "/" + root.longTitle);
                audit("toast " + id);
            }
        }

        // ------------------------------------------------------------------ grids and details
        function test_browse() {
            for (const mode of ["movies", "series"]) {
                verify(Router.openBrowse(mode));
                current();
                audit("no " + mode);
            }
            fillLibrary();
            for (const mode of ["movies", "series"]) {
                verify(Router.openBrowse(mode));
                const page = current();
                audit(mode);
                mouseClick(page.sortMenu);
                tryVerify(() => collect(T.Overlay.overlay, []).length > 0);
                audit(mode + ", sort menu");
                keyClick(Qt.Key_Escape);
                tryVerify(() => collect(T.Overlay.overlay, []).length === 0);
            }
            verify(TestEnv.sql("UPDATE genres SET name = '" + root.longTitle + "' WHERE tmdb_id = 18"));
            verify(Router.openBrowse("genre", "18"));
            audit("genre");
            verify(Router.openBrowse("search", "zzd"));
            audit("search");
            verify(Router.openBrowse("search", "zzhiçbiri"));
            audit("search, nothing found");
            verify(TestEnv.sql("UPDATE genres SET name = 'Zzdram' WHERE tmdb_id = 18"));
            unplug();
            verify(Router.openBrowse("movies"));
            audit("movies, offline");
        }

        function test_movie() {
            fillLibrary();
            Router.openMovie(testCase.movie);
            const page = current();
            audit("movie");
            mouseClick(child(page, "detailMore"));
            opened(page.moreMenu);
            audit("movie menu");
            page.moreMenu.close();
            unplug();
            audit("movie, offline");
        }

        function test_series() {
            fillLibrary();
            Router.openSeries(testCase.series);
            const page = current();
            audit("series");
            page.scrollTo(page.list.contentHeight);
            audit("series, episodes");
            mouseClick(child(page, "seasonActions"));
            opened(page.seasonMenu);
            audit("season menu");
            page.seasonMenu.close();
            tryCompare(page.seasonMenu, "visible", false);
            mouseClick(page.list.itemAtIndex(1));
            opened(page.choiceDialog);
            audit("resume or start over");
            page.choiceDialog.close();
            tryCompare(page.choiceDialog, "visible", false);
            verify(TestEnv.unmount(TestEnv.path("disk2")));
            audit("series, offline");
        }

        // ------------------------------------------------------------------ unmatched files
        function test_unmatched() {
            Router.openUnmatched();
            current();
            audit("everything matched");
            fillLibrary();
            Unmatched.extrasShown = true;
            audit("unmatched");
            const page = current();
            page.list.positionViewAtEnd();
            audit("unmatched, end");
            unplug();
            audit("unmatched, offline");
        }

        function test_fixMatch() {
            fillLibrary();
            Router.openUnmatched();
            const page = current();
            const dialog = shell.fixMatchDialog;
            page.matchRequested(testCase.unmatchedFile);
            opened(dialog);
            audit("fix match");
            const search = () => {
                mouseClick(dialog.searchButton);
                tryVerify(() => dialog.matchState !== "searching", 20000);
            };
            dialog.titleField.text = "Zz Hiç Olmayan";
            search();
            compare(dialog.matchState, "none");
            audit("fix match, no results");
            verify(TestEnv.setTmdbOnline(false));
            search();
            compare(dialog.error, "net");
            audit("fix match, no network");
            verify(TestEnv.setTmdbOnline(true));
            TestEnv.setTmdbServerMode("invalidKey");
            search();
            compare(dialog.error, "key");
            audit("fix match, key refused");
        }

        // ------------------------------------------------------------------ settings
        function test_settings() {
            fillLibrary();
            for (const section of ["general", "library", "tmdb", "subtitles", "about"]) {
                Router.openSettings(section);
                const page = current();
                audit("settings, " + section);
                page.flickable.contentY = Math.max(0, page.flickable.contentHeight - page.flickable.height);
                audit("settings, " + section + ", end");
            }
        }

        function test_settingsLibrary() {
            Router.openSettings("library");
            const section = current().librarySection;
            audit("no folders");
            section.temporaryDialog.ask("file:///tmp/ZzFilmler");
            opened(section.temporaryDialog);
            audit("temporary location");
            section.temporaryDialog.close();
            tryCompare(section.temporaryDialog, "visible", false);
            fillLibrary();
            section.expandedFolderId = testCase.archive;
            audit("folder details");
            verify(TestEnv.addShelfItem(testCase.archive, "missing", "Zzkayip", 2001, 7) > 0);
            TestEnv.refreshLibrary();
            tryCompare(Folders, "missingCount", 1);
            audit("missing files");
            section.cleanDialog.count = 1;
            section.cleanDialog.open();
            opened(section.cleanDialog);
            audit("clean missing files");
            section.cleanDialog.close();
            tryCompare(section.cleanDialog, "visible", false);
            TestEnv.mountClone("1111-AAAA", TestEnv.makeDir("clone"), "ZzARSIV");
            audit("shared disk ID");
            verify(TestEnv.unmount(TestEnv.path("disk2")));
            audit("folder offline");
            for (const count of [1, 1234]) {
                section.confirmRemove(testCase.archive, "ZzFilmler", count);
                opened(section.removeDialog);
                audit("remove folder, " + count);
                section.removeDialog.close();
                tryCompare(section.removeDialog, "visible", false);
            }
        }

        function test_settingsTmdb() {
            Router.openSettings("tmdb");
            const section = current().tmdbSection;
            section.removeDialog.open();
            opened(section.removeDialog);
            audit("remove key");
            section.removeDialog.close();
            tryCompare(section.removeDialog, "visible", false);
            TestEnv.setTmdbServerMode("invalidKey");
            section.keyField.text = "test-key-0000";
            section.save();
            wait(300);
            audit("key refused");
            verify(TestEnv.setTmdbOnline(false));
            section.save();
            wait(300);
            audit("key not tested");
            TestEnv.setTmdbKeys("", "test-key-0000");
            tryCompare(TmdbSettings, "keySource", "env");
            audit("key from the environment");
            TestEnv.setKeychainAvailable(false);
            TestEnv.setTmdbKeys("", "");
            tryCompare(TmdbSettings, "keySource", "none");
            audit("no key, no keychain");
            TestEnv.setKeychainAvailable(true);
        }

        function test_settingsSubtitles() {
            TestEnv.setOpenSubtitlesAccount("test-key-0000", "Zzizleyici", "Zzsifre");
            tryCompare(SubtitleSettings, "hasAccount", true);
            Router.openSettings("subtitles");
            const page = current();
            const section = page.subtitlesSection;
            page.flickable.contentY = page.flickable.contentHeight - page.flickable.height;
            audit("account stored");
            for (const mode of ["normal", "badCredentials", "badApiKey", "offline"]) {
                verify(TestEnv.setOpenSubtitlesMode(mode));
                section.save();
                tryCompare(SubtitleSettings, "busy", false, 15000);
                audit("account test, " + mode + ", " + SubtitleSettings.state);
            }
            verify(TestEnv.setOpenSubtitlesMode("normal"));
            TestEnv.setKeychainAvailable(false);
            audit("no keychain");
            TestEnv.setKeychainAvailable(true);
            section.removeDialog.open();
            opened(section.removeDialog);
            audit("remove account");
            section.removeDialog.close();
            tryCompare(section.removeDialog, "visible", false);
            page.flickable.contentY = 0;
            section.addButton.clicked();
            opened(section.languageMenu);
            audit("add a language");
            section.languageMenu.close();
            TestEnv.setOpenSubtitlesAccount("", "", "");
            tryCompare(SubtitleSettings, "hasAccount", false);
        }

        // ------------------------------------------------------------------ disk dialogs
        function test_diskDialogs() {
            fillLibrary();
            Router.openMovie(testCase.movie);
            current();
            unplug();
            verify(Details.playMovie(true));
            opened(shell.insertDiskDialog);
            audit("insert the disk");
            mouseClick(shell.insertDiskDialog.acceptButton);
            audit("disk still missing");
            PlayGate.cancel();
            tryCompare(shell.insertDiskDialog, "visible", false);

            TestEnv.mount("1111-AAAA", TestEnv.path("disk"), "ZzARSIV");
            TestEnv.mountClone("1111-AAAA", TestEnv.makeDir("clone"), "ZzARSIV");
            tryCompare(Details.movie, "folderStatus", "duplicateUuid");
            verify(Details.playMovie(true));
            opened(shell.insertDiskDialog);
            audit("shared disk ID");
            PlayGate.cancel();
            tryCompare(shell.insertDiskDialog, "visible", false);
        }

        function test_fileNotFound() {
            fillLibrary();
            verify(TestEnv.sql("UPDATE media_files SET rel_path = 'zz/" + root.longTitle + ".mkv' WHERE movie_id = "
                               + testCase.movie));
            TestEnv.refreshLibrary();
            const path = TestEnv.path("disk") + "/ZzFilmler/zz/" + root.longTitle + ".mkv";
            TestEnv.setFileMissing(path, true);
            Router.openMovie(testCase.movie);
            current();
            verify(Details.playMovie(true));
            opened(shell.fileNotFoundDialog);
            audit("file not found");
            TestEnv.setFileMissing(path, false);
        }

        function test_diskLost() {
            fillLibrary();
            Router.openMovie(testCase.movie);
            verify(Details.playMovie(true));
            const screen = current();
            Player.attachEngine(engine);
            Player.open(screen.filePath, 0, screen.fileId);
            engine.emitDuration(6000);
            engine.emitFileLoaded();
            engine.emitPosition(1720);
            unplug();
            opened(child(screen, "diskLostDialog"));
            audit("disk lost");
            Player.detachEngine(engine);
        }

        function test_nextEpisode() {
            fillLibrary();
            verify(TestEnv.addEpisodeFile(testCase.archive, testCase.series, 8, 1) > 0);
            const last = TestEnv.addEpisodeFile(testCase.archive, testCase.series, 8, 2);
            verify(TestEnv.sql("UPDATE episodes SET title = '" + root.longTitle + "' WHERE season = 8"));
            TestEnv.refreshLibrary();
            Router.openSeries(testCase.series);
            current();
            verify(Details.playNextEpisode());
            const screen = current();
            Player.attachEngine(engine);
            Player.open(screen.filePath, 0, last - 1);
            tryVerify(() => engine.callNames().indexOf("load") >= 0);
            engine.emitDuration(6000);
            engine.emitFileLoaded();
            engine.emitEof();
            tryCompare(NextEpisode, "waiting", true);
            audit("next episode");
            Player.detachEngine(engine);
        }

        // ------------------------------------------------------------------ player
        function openPlayer(fileId) {
            testCase.player = playerComponent.createObject(root, {
                                                               fileId: fileId || 0
                                                           });
            testCase.player.forceActiveFocus();
            tryVerify(() => engine.callNames().indexOf("load") >= 0);
            engine.emitDuration(6000);
            engine.emitFileLoaded();
            engine.setTrackList([
                                    {
                                        type: "audio",
                                        id: 1,
                                        lang: "tur",
                                        codec: "ac3",
                                        channels: 6,
                                        selected: true
                                    },
                                    {
                                        type: "audio",
                                        id: 2,
                                        lang: "eng",
                                        codec: "aac",
                                        channels: 2,
                                        title: root.longTitle
                                    },
                                    {
                                        type: "subtitle",
                                        id: 1,
                                        lang: "tur",
                                        codec: "subrip",
                                        selected: true
                                    },
                                    {
                                        type: "subtitle",
                                        id: 2,
                                        codec: "subrip",
                                        external: true,
                                        externalPath: "/x/" + root.longTitle + ".srt"
                                    }
                                ]);
            return testCase.player;
        }

        function test_player() {
            const player = openPlayer();
            engine.emitPaused(true);
            audit("player");
            mouseClick(child(player, "speedButton"));
            tryVerify(() => player.menuOpen);
            audit("speed menu");
            player.speedMenu.close();
            tryVerify(() => !player.menuOpen);
            mouseClick(child(player, "tracksButton"));
            audit("subtitles panel");
            mouseClick(child(player, "tabAudio"));
            audit("audio panel");
            player.closePanel();
            keyClick(Qt.Key_D, Qt.ControlModifier | Qt.ShiftModifier);
            audit("diagnostics");
        }

        function test_onlineSubtitles() {
            fillLibrary();
            const player = openPlayer(testCase.unmatchedFile);
            const open = () => {
                mouseClick(child(player, "tracksButton"));
                child(player, "trackPanel").searchOnlineRequested();
            };
            open();
            compare(SubtitleSearch.state, "noAccount");
            audit("online subtitles, no account");
            player.closePanel();
            TestEnv.setOpenSubtitlesAccount("test-key-0000", "Zzizleyici", "Zzsifre");
            tryCompare(SubtitleSettings, "hasAccount", true);
            for (const mode of ["normal", "empty", "offline", "badApiKey"]) {
                verify(TestEnv.setOpenSubtitlesMode(mode));
                open();
                tryVerify(() => SubtitleSearch.state !== "searching", 15000);
                audit("online subtitles, " + mode + ", " + SubtitleSearch.state);
                if (mode === "normal") {
                    verify(TestEnv.setOpenSubtitlesMode("offline"));
                    SubtitleSearch.download(0);
                    tryCompare(SubtitleSearch, "downloadFailed", true, 15000);
                    audit("online subtitles, download failed");
                    verify(TestEnv.setOpenSubtitlesMode("quotaExceeded"));
                    SubtitleSearch.retryDownload();
                    tryCompare(SubtitleSearch, "quotaFull", true, 15000);
                    audit("online subtitles, quota");
                    child(player, "languageFilter").clicked();
                    opened(child(player, "onlinePanel").filterMenu);
                    audit("online subtitles, language filter");
                    child(player, "onlinePanel").filterMenu.close();
                }
                player.closePanel();
            }
            verify(TestEnv.setOpenSubtitlesMode("normal"));
            TestEnv.setOpenSubtitlesAccount("", "", "");
            tryCompare(SubtitleSettings, "hasAccount", false);
        }

        function test_playerError() {
            const player = openPlayer();
            engine.emitError("unrecognized file format");
            tryCompare(child(player, "errorView"), "visible", true);
            tryCompare(child(player, "playerControls"), "visible", false);
            audit("can't be played");
        }
    }
}
