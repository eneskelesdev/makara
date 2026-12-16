// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import Makara
import MakaraTest

// T-029 (US-019, US-021): the Unmatched page in the real shell: rows, reasons, "Play" and "Match", the top bar's
// number, the empty state, the extras group, offline rows, keyboard and fit at 1024 x 640.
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
        id: matchSpy

        signalName: "matchRequested"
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

        function row(index) {
            const list = current().list;
            list.forceLayout();
            list.positionViewAtIndex(index, ListView.Contain);
            const item = list.itemAtIndex(index);
            verify(item !== null, "no row " + index);
            return item;
        }

        // addedAt is part of the file name: "<title>-<addedAt>.mkv".
        function addFile(title, addedAt, reason, extra) {
            const id = TestEnv.addShelfItem(testCase.folder, "unmatched", title, 0, addedAt);
            verify(id > 0);
            verify(TestEnv.sql("UPDATE media_files SET unmatched_reason = '" + reason + "', is_extra = " + (extra ? 1 :
                                                                                                                    0) + " WHERE id = "
                               + id));
            return id;
        }

        // "Match" opens the fix dialog (T-030).
        function closeFixDialog() {
            tryCompare(shell.fixMatchDialog, "opened", true);
            shell.fixMatchDialog.reject();
            tryCompare(shell.fixMatchDialog, "visible", false);
        }

        function open() {
            TestEnv.refreshLibrary();
            Router.openUnmatched();
            compare(current().objectName, "unmatchedPage");
            matchSpy.target = current();
            matchSpy.clear();
            return current();
        }

        name: "UnmatchedPage"
        when: windowShown

        function init() {
            LanguageManager.setLanguage("tr");
            TestEnv.clearLibrary();
            TestEnv.clearVolumes();
            Router.start();
            TestEnv.mount("1111-AAAA", TestEnv.makeDir("disk"), "ARSIV");
            testCase.folder = TestEnv.addVolumeFolder("disk/Arsiv");
            verify(testCase.folder > 0);
            TestEnv.refreshLibrary();
            Unmatched.extrasShown = false;
        }

        function test_rows() {
            const first = addFile("a", 1, "parse_failed");
            addFile("b", 2, "ambiguous");
            addFile("c", 3, "no_result");
            const page = open();
            compare(page.list.count, 3);
            compare(child(page.list, "countText").text, "3 dosya");
            compare(child(row(0), "unmatchedFileName").text, "a-1.mkv");
            compare(child(row(0), "unmatchedFileName").font.family, Theme.fontFamilyMono);
            verify(child(row(0), "unmatchedFolder").text.endsWith("/disk/Arsiv/unmatched"));
            compare(child(row(0), "reasonBadge").text, "Ad çözümlenemedi");
            compare(child(row(1), "reasonBadge").text, "Birden fazla aday");
            compare(child(row(2), "reasonBadge").text, "TMDB’de sonuç yok");
            verify(!child(row(0), "offlineBadge").visible);

            mouseClick(row(0).fileRow.matchButton);
            compare(matchSpy.count, 1);
            compare(matchSpy.signalArguments[0][0], first);
            closeFixDialog();
            mouseClick(row(0).fileRow.playButton);
            compare(current().objectName, "playerScreen");
            compare(current().fileId, first);
            compare(current().startPosition, 0);
            Router.back();
            compare(current(), page);

            verify(TestEnv.sql("INSERT INTO playback_state (file_id, position_s, duration_s) VALUES (" + first
                               + ", 754, 3000)"));
            TestEnv.refreshLibrary();
            compare(row(0).fileRow.playButton.text, "Devam et (00:12:34)");
            mouseClick(row(0).fileRow.playButton);
            compare(current().startPosition, 754);
        }

        function test_badgeAndEmptyState() {
            const tab = child(shell.topBar, "navUnmatched");
            const page = open();
            verify(!child(tab, "countBadge").visible);
            compare(child(page.list, "emptyTitle").text, "Tüm dosyalar eşleşti");
            verify(child(page.list, "emptyTitle").visible);
            verify(!child(page.list, "countText").visible);
            const id = addFile("a", 1, "no_result");
            addFile("b", 2, "no_result");
            TestEnv.refreshLibrary();
            verify(child(tab, "countBadge").visible);
            compare(child(tab, "countBadge").text, "2");
            verify(!child(page.list, "emptyTitle").visible);
            verify(TestEnv.sql("UPDATE media_files SET match_state = 'pending', unmatched_reason = NULL"));
            TestEnv.refreshLibrary();
            verify(!child(tab, "countBadge").visible);
            verify(child(page.list, "emptyTitle").visible);
            compare(page.list.count, 0);
        }

        function test_extras() {
            addFile("a", 1, "no_result");
            addFile("fragman", 2, "parse_failed", true);
            const page = open();
            compare(Library.unmatchedCount, 1);
            compare(page.list.count, 2);
            const button = row(1).extrasButton;
            verify(button.visible);
            compare(button.text, "Ekstralar (1)");
            mouseClick(button);
            compare(page.list.count, 3);
            compare(child(row(2), "unmatchedFileName").text, "fragman-2.mkv");
            verify(!child(row(2), "reasonBadge").visible);
            mouseClick(row(1).extrasButton);
            compare(page.list.count, 2);
        }

        function test_offline() {
            addFile("a", 1, "no_result");
            const page = open();
            verify(TestEnv.unmount(TestEnv.path("disk")));
            tryCompare(row(0).fileRow, "available", false);
            compare(page.list.count, 1);
            verify(child(row(0), "offlineBadge").visible);
            verify(row(0).fileRow.playButton.enabled); // asks for the disk (tst_InsertDiskDialog)
            verify(row(0).fileRow.matchButton.enabled);
        }

        function test_keyboard() {
            for (let i = 10; i < 40; ++i)
                addFile("f", i, "no_result");
            const page = open();
            child(shell.topBar, "navSettings").forceActiveFocus(Qt.TabFocusReason);
            keyClick(Qt.Key_Tab);
            verify(row(0).fileRow.playButton.activeFocus, "Tab did not reach Play");
            keyClick(Qt.Key_Tab);
            verify(row(0).fileRow.matchButton.activeFocus, "Tab did not reach Match");
            verify(row(0).fileRow.matchButton.visualFocus);
            keyClick(Qt.Key_Down);
            verify(row(1).fileRow.matchButton.activeFocus, "Down did not move to the next row");
            keyClick(Qt.Key_Return);
            compare(matchSpy.count, 1);
            closeFixDialog();
            verify(row(1).fileRow.matchButton.activeFocus, "the dialog did not give the focus back");
            keyClick(Qt.Key_End);
            compare(page.list.currentIndex, 29);
            const last = page.list.currentItem;
            verify(last.fileRow.matchButton.activeFocus);
            const y = last.mapToItem(root, 0, 0).y;
            verify(y >= Theme.topbarHeight && y + last.height <= root.height, "the last row is not in view: " + y);
            keyClick(Qt.Key_Home);
            compare(page.list.contentY, page.list.originY);
            // The focused row is matched meanwhile: the focus goes on to the row in its place.
            keyClick(Qt.Key_Down);
            verify(TestEnv.sql("UPDATE media_files SET match_state = 'pending' WHERE added_at = 11"));
            TestEnv.refreshLibrary();
            compare(page.list.count, 29);
            page.list.forceLayout();
            tryVerify(() => page.list.currentItem.fileRow.matchButton.activeFocus);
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
            const id = addFile("The.Extraordinarily.Long.File.Name.".repeat(6), 1, "no_result");
            verify(TestEnv.sql("INSERT INTO playback_state (file_id, position_s, duration_s) VALUES (" + id
                               + ", 4360, 7080)"));
            open();
            verify(TestEnv.unmount(TestEnv.path("disk")));
            tryCompare(row(0).fileRow, "available", false);
            const file = row(0).fileRow;
            wait(50);
            verify(child(file, "unmatchedFileName").truncated);
            verify(child(file, "unmatchedFileName").width > 150, "file name: " + child(file,
                                                                                       "unmatchedFileName").width);
            for (const button of [file.playButton, file.matchButton]) {
                verify(button.width >= button.implicitWidth);
                verify(button.mapToItem(root, 0, 0).x + button.width <= root.width - Theme.pageGutterSm);
            }
        }
    }
}
