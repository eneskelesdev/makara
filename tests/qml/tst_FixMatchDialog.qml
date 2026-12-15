// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import Makara
import MakaraTest

// T-030 (US-020): "Fix match" in the real shell against the fake TMDB: opened from the Unmatched page and the detail
// pages, form, results, no results, errors, applying, cancelling, keyboard, fit at 1024 x 640.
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

        readonly property var dialog: shell.fixMatchDialog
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

        function inDialog(name) {
            return child(testCase.dialog.contentItem, name);
        }

        function result(index) {
            dialog.resultList.forceLayout();
            const item = dialog.resultList.itemAtIndex(index);
            verify(item !== null, "no result " + index);
            return item;
        }

        function addFile(title, set) {
            const id = TestEnv.addShelfItem(testCase.folder, "unmatched", title, 0, 1);
            verify(id > 0);
            verify(TestEnv.sql("UPDATE media_files SET unmatched_reason = 'no_result', " + set + " WHERE id = " + id));
            return id;
        }

        function addMatrix() {
            return addFile("matrix", "parsed_kind = 'movie', parsed_title = 'The Matrix', parsed_year = 1999");
        }

        function open(fileId) {
            TestEnv.refreshLibrary();
            Router.openUnmatched();
            compare(current().objectName, "unmatchedPage");
            current().matchRequested(fileId);
            tryCompare(dialog, "opened", true);
        }

        function search() {
            mouseClick(dialog.searchButton);
            tryVerify(() => dialog.matchState !== "searching", 10000);
        }

        name: "FixMatchDialog"
        when: windowShown

        function init() {
            LanguageManager.setLanguage("tr");
            TestEnv.setTmdbKeys("test-key-0000", "");
            verify(TestEnv.setTmdbOnline(true));
            TestEnv.setTmdbServerMode("normal");
            TestEnv.clearLibrary();
            testCase.folder = TestEnv.addLibraryFolder("disk/Arsiv");
            verify(testCase.folder > 0);
            Router.start();
            shell.forceActiveFocus();
        }

        function cleanup() {
            dialog.close();
            tryCompare(dialog, "visible", false);
            TestEnv.clearLibrary();
            TestEnv.clearVolumes();
        }

        function test_movie() {
            const id = addMatrix();
            open(id);
            compare(child(inDialog("fixFileName"), "noteText").text, "matrix-1.mkv");
            verify(dialog.movieButton.checked);
            compare(dialog.titleField.text, "The Matrix");
            compare(dialog.yearField.text, "1999");
            verify(dialog.titleField.activeFocus);
            verify(!dialog.acceptButton.enabled);

            search();
            compare(dialog.matchState, "results");
            verify(dialog.resultList.count > 1 && dialog.resultList.count <= 20);
            compare(child(result(0), "fixResultYear").text, "(1999)");
            verify(child(result(0), "fixResultOverview").text !== "");
            verify(child(result(0), "fixPoster").source.toString().includes("/tmdb-img/w185/"));
            verify(!dialog.acceptButton.enabled);
            mouseClick(result(0));
            verify(result(0).checked);
            verify(!inDialog("fixSeriesNote").visible);
            mouseClick(dialog.acceptButton);
            tryCompare(dialog, "visible", false, 10000);
            tryCompare(Unmatched, "fileCount", 0);
            compare(current().objectName, "unmatchedPage");
        }

        // From the detail page: the new film's page takes its place, the old film is gone.
        function test_detailPage() {
            const movie = TestEnv.addShelfItem(testCase.folder, "movie", "Eski", 1990, 5);
            TestEnv.refreshLibrary();
            Router.openMovie(movie);
            const page = current();
            compare(page.objectName, "moviePage");
            const depth = Router.depth;
            page.fixMatchRequested(movie);
            tryCompare(dialog, "opened", true);
            dialog.titleField.text = "The Matrix";
            dialog.yearField.text = "";
            search();
            mouseClick(result(0));
            mouseClick(dialog.acceptButton);
            tryCompare(dialog, "visible", false, 10000);
            tryVerify(() => current() !== page && current().valid);
            compare(current().objectName, "moviePage");
            compare(current().movie.year, 1999);
            compare(Router.depth, depth);
        }

        function test_seriesGroup() {
            const set = e
                  => "parsed_kind = 'episode', parsed_title = 'Breaking Bad', parsed_season = 1, parsed_episode = " + e
                  + ", series_group_key = 'x|y'";
            const id = addFile("b1", set(1));
            addFile("b2", set(2));
            open(id);
            verify(dialog.seriesButton.checked);
            search();
            compare(dialog.matchState, "results");
            mouseClick(result(0));
            verify(inDialog("fixSeriesNote").visible);
            compare(child(inDialog("fixSeriesNote"), "noteText").text,
                    "Bu dizi grubundaki 2 bölümün tümü seçtiğin diziye bağlanacak.");
            // Another type: the results and the choice are gone.
            mouseClick(dialog.movieButton);
            compare(dialog.matchState, "idle");
            compare(dialog.selectedId, 0);
            mouseClick(dialog.seriesButton);
            search();
            mouseClick(result(0));
            mouseClick(dialog.acceptButton);
            tryCompare(dialog, "visible", false, 10000);
            tryCompare(Unmatched, "fileCount", 0);
        }

        function test_noResultsAndErrors() {
            open(addMatrix());
            dialog.titleField.text = "Hiç Olmayan Film";
            search();
            compare(dialog.matchState, "none");
            compare(child(inDialog("fixNone"), "emptyTitle").text, "Sonuç bulunamadı");
            verify(dialog.opened);

            verify(TestEnv.setTmdbOnline(false));
            mouseClick(dialog.searchButton);
            tryCompare(dialog, "error", "net", 20000);
            verify(inDialog("fixError").visible);
            verify(dialog.opened);

            verify(TestEnv.setTmdbOnline(true));
            TestEnv.setTmdbServerMode("invalidKey");
            mouseClick(dialog.searchButton);
            tryCompare(dialog, "error", "key", 10000);
            TestEnv.setTmdbKeys("", "");
            tryCompare(TmdbSettings, "hasKey", false);
            mouseClick(dialog.searchButton);
            tryCompare(dialog, "error", "key");
            verify(dialog.opened);
            mouseClick(inDialog("fixSettings"));
            tryCompare(dialog, "visible", false);
            compare(current().objectName, "settingsPage");
        }

        function test_keyboardAndCancel() {
            open(addMatrix());
            keyClick(Qt.Key_Return); // in the title field
            tryCompare(dialog, "matchState", "results", 10000);
            dialog.resultList.forceLayout();
            dialog.searchButton.forceActiveFocus(Qt.TabFocusReason);
            keyClick(Qt.Key_Tab);
            verify(result(0).activeFocus, "Tab did not reach the results");
            keyClick(Qt.Key_Down);
            verify(result(1).activeFocus);
            keyClick(Qt.Key_Space);
            verify(result(1).checked);
            keyClick(Qt.Key_Escape);
            tryCompare(dialog, "visible", false);
            compare(Unmatched.fileCount, 1);
            compare(FixMatch.state, "idle");
        }

        function test_fits_data() {
            return [
                        {
                            "tag": "tr"
                        },
                        {
                            "tag": "en"
                        }
                    ];
        }

        function test_fits(data) {
            LanguageManager.setLanguage(data.tag);
            const set = e
                  => "parsed_kind = 'episode', parsed_title = 'Breaking Bad', parsed_season = 1, parsed_episode = " + e
                  + ", series_group_key = 'x|y'";
            const id = addFile("Cok.Uzun.Dosya.Adi.".repeat(12), set(1));
            addFile("b2", set(2));
            open(id);
            search();
            mouseClick(result(0));
            wait(50);
            const item = dialog.contentItem;
            verify(dialog.height <= root.height - 2 * Theme.space4, "height " + dialog.height);
            for (const part of [dialog.seriesButton, dialog.titleField, dialog.yearField, dialog.searchButton,
                                dialog.acceptButton]) {
                const x = part.mapToItem(item, 0, 0).x;
                verify(x >= 0 && x + part.width <= item.width + 1, part.objectName);
                verify(part.width >= part.implicitWidth || part === dialog.titleField || part === dialog.yearField);
            }
            verify(dialog.titleField.width > 200);
            verify(dialog.acceptButton.mapToItem(root, 0, dialog.acceptButton.height).y <= root.height);
        }
    }
}
