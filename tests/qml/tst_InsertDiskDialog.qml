// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import Makara
import MakaraTest

// T-033 (US-022, US-033): "Play" of an item whose disk is not connected, in the shell: from the details, the featured
// item, "Continue watching" and Unmatched; the dialog's states, its closing and the start of the player; the
// conflict explanation; "File not found"; the fit at 1024 x 640 in Turkish and English. The gate: tst_play_gate.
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

        readonly property var dialog: shell.insertDiskDialog
        readonly property var notFound: shell.fileNotFoundDialog
        property double folder: 0
        property double movie: 0

        function child(parent, name) {
            const item = findChild(parent, name);
            verify(item !== null, name + " not found");
            return item;
        }

        function text(name) {
            return child(dialog.contentItem, name).text;
        }

        function openMovie() {
            Router.openMovie(testCase.movie);
            tryCompare(shell.stack, "busy", false);
            return shell.stack.currentItem;
        }

        function unplug() {
            verify(TestEnv.unmount(TestEnv.path("disk")));
            tryCompare(Library.banners, "count", 1);
        }

        function plug() {
            TestEnv.mount("1111-AAAA", TestEnv.path("disk"), "ARSIV");
        }

        name: "InsertDiskDialog"
        when: windowShown

        function init() {
            LanguageManager.setLanguage("tr");
            TestEnv.clearLibrary();
            TestEnv.clearVolumes();
            Router.start();
            TestEnv.mount("1111-AAAA", TestEnv.makeDir("disk"), "ARSIV");
            testCase.folder = TestEnv.addVolumeFolder("disk/Filmler");
            testCase.movie = TestEnv.addShelfItem(testCase.folder, "movie", "Arsiv Filmi", 2019, 10);
            verify(testCase.movie > 0);
            verify(TestEnv.setMoviePlayback(testCase.movie, 1200, 6000, false));
            TestEnv.refreshLibrary();
        }

        function cleanup() {
            PlayGate.cancel();
            tryCompare(dialog, "visible", false);
            tryCompare(notFound, "visible", false);
            Router.goHome();
            tryCompare(shell.stack, "busy", false);
        }

        function test_waitsAndStarts() {
            const page = openMovie();
            unplug();
            const play = child(page, "detailPlay");
            play.forceActiveFocus(Qt.TabFocusReason);
            keyClick(Qt.Key_Return);
            tryCompare(dialog, "opened", true);
            compare(Router.currentPage, Router.Movie);
            compare(dialog.title, "Diski takın");
            compare(text("insertText"), "Bu içerik <b>ARSIV</b> üzerinde. Oynatmak için diski takın.");
            compare(text("insertStatus"), "Disk bekleniyor. Takıldığında oynatma kendiliğinden başlar.");
            verify(child(dialog.contentItem, "insertSpinner").visible);
            verify(dialog.rejectButton.activeFocus);

            mouseClick(dialog.acceptButton);
            compare(text("insertStatus"), "Disk hâlâ bulunamadı.");
            verify(dialog.opened);
            verify(!child(dialog.contentItem, "insertSpinner").visible);

            plug();
            tryCompare(PlayGate, "state", "found");
            compare(text("insertStatus"), "Disk bulundu, oynatma başlıyor…");
            compare(child(dialog.contentItem, "insertStatus").color, Theme.colorSuccess);
            verify(!dialog.acceptButton.enabled);
            tryCompare(Router, "currentPage", Router.Player);
            compare(dialog.visible, false);
        }

        function test_cancelStaysOnThePage_data() {
            return [
                        {
                            tag: "button"
                        },
                        {
                            tag: "escape"
                        }
                    ];
        }

        function test_cancelStaysOnThePage(data) {
            const page = openMovie();
            unplug();
            const play = child(page, "detailPlay");
            play.forceActiveFocus(Qt.TabFocusReason);
            keyClick(Qt.Key_Return);
            tryCompare(dialog, "opened", true);
            if (data.tag === "button")
                mouseClick(dialog.rejectButton);
            else
                keyClick(Qt.Key_Escape);
            tryCompare(dialog, "visible", false);
            compare(PlayGate.state, "");
            compare(Router.currentPage, Router.Movie);
            verify(play.activeFocus, "the focus did not return");
            plug();
            wait(1000);
            compare(Router.currentPage, Router.Movie);
        }

        function test_homeAndUnmatched() {
            const file = TestEnv.addShelfItem(testCase.folder, "unmatched", "bilinmeyen", 0, 5);
            TestEnv.refreshLibrary();
            unplug();
            verify(Library.playHero());
            tryCompare(dialog, "opened", true);
            PlayGate.cancel();
            tryCompare(dialog, "visible", false);
            verify(Library.playContinue(0));
            tryCompare(dialog, "opened", true);
            PlayGate.cancel();
            tryCompare(dialog, "visible", false);

            Router.openUnmatched();
            tryCompare(shell.stack, "busy", false);
            const list = shell.stack.currentItem.list;
            tryCompare(list, "count", 1);
            compare(Unmatched.fileCount, 1);
            verify(file > 0);
            const button = list.itemAtIndex(0).fileRow.playButton;
            verify(button.enabled);
            mouseClick(button);
            tryCompare(dialog, "opened", true);
            compare(Router.currentPage, Router.Unmatched);
        }

        function test_sharedDiskId() {
            openMovie();
            TestEnv.mountClone("1111-AAAA", TestEnv.makeDir("clone"), "ARSIV");
            tryCompare(Details.movie, "folderStatus", "duplicateUuid");
            verify(Details.playMovie(true));
            tryCompare(dialog, "opened", true);
            compare(dialog.title, "Disk kimliği çakışıyor");
            verify(text("insertText").startsWith("<b>ARSIV</b> kimliği"));
            verify(!child(dialog.contentItem, "insertStatus").visible);
            verify(!dialog.acceptButton.visible);
            compare(Router.currentPage, Router.Movie);
        }

        function test_fileNotFound() {
            TestEnv.sql("UPDATE media_files SET rel_path = 'alt/yok.mkv'");
            TestEnv.refreshLibrary();
            const path = TestEnv.path("disk") + "/Filmler/alt/yok.mkv";
            TestEnv.setFileMissing(path, true);
            openMovie();
            verify(Details.playMovie(true));
            tryCompare(notFound, "opened", true);
            verify(!dialog.visible);
            compare(Router.currentPage, Router.Movie);
            compare(child(notFound.contentItem, "notFoundPath").text, path);
            compare(child(notFound.contentItem, "notFoundText").text,
                    "<b>ARSIV</b> bağlı, ancak bu dosya diskte beklenen yerde yok:");
            compare(notFound.rejectButton.text, "Kapat");
            compare(notFound.acceptButton.text, "Yeniden tara");
            mouseClick(notFound.acceptButton);
            tryCompare(notFound, "visible", false);
            compare(PlayGate.state, "");
            TestEnv.setFileMissing(path, false);
        }

        // The folder is gone from a connected disk: the badge does not blame the disk.
        function test_missingFolderBadge() {
            const page = openMovie();
            TestEnv.mount("1111-AAAA", TestEnv.makeDir("empty"), "ARSIV");
            verify(TestEnv.unmount(TestEnv.path("disk")));
            tryCompare(Details.movie, "folderStatus", "missingOnDisk");
            compare(child(page, "detailOfflineBadge").text, "Klasör diskte bulunamadı");
        }

        function test_fit_data() {
            return [
                        {
                            tag: "tr"
                        },
                        {
                            tag: "en"
                        }
                    ];
        }

        function test_fit(data) {
            LanguageManager.setLanguage(data.tag);
            openMovie();
            TestEnv.mountClone("1111-AAAA", TestEnv.makeDir("clone"), "ARSIV");
            tryCompare(Details.movie, "folderStatus", "duplicateUuid");
            verify(Details.playMovie(true)); // the longest text
            tryCompare(dialog, "opened", true);
            verify(dialog.height <= root.height - 2 * Theme.space6);
            for (const button of [dialog.rejectButton, dialog.acceptButton])
                verify(!button.visible || button.mapToItem(dialog.contentItem, button.width, 0).x
                       <= dialog.contentItem.width + 1);
        }
    }
}
