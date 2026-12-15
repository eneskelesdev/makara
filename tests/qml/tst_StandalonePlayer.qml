// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import Makara
import MakaraTest

// T-052: the player-only window: the notice comes and goes with the controls, "Details" opens the dialog, Esc keeps the
// order of the shell's player (panel, full screen, close), the end of the file closes the window.
Item {
    id: root

    width: 200
    height: 200

    FakePlayerEngine {
        id: fake
    }

    Component {
        id: windowComponent

        StandalonePlayerWindow {
            testEngine: fake
            filePath: "/x/film.mkv"
            message: "reason"
            pathLabel: "Database file"
            path: "/x/library.sqlite"
        }
    }

    TestCase {
        id: testCase

        property StandalonePlayerWindow window: null

        function child(name) {
            const item = findChild(testCase.window.page, name);
            verify(item !== null, "no child " + name);
            return item;
        }

        name: "StandalonePlayer"
        when: windowShown

        function init() {
            LanguageManager.setLanguage("tr");
            fake.clearCalls();
            testCase.window = createTemporaryObject(windowComponent, root);
            verify(testCase.window !== null);
            tryVerify(() => fake.callNames().indexOf("load") >= 0, 1000);
            testCase.window.requestActivate();
            tryVerify(() => testCase.window.active, 3000);
            fake.emitDuration(100);
            fake.emitFileLoaded();
            fake.emitPaused(false);
        }

        function test_noticeFollowsTheControls() {
            const notice = child("playerNotice");
            verify(notice.visible);
            compare(notice.text, "Profil açılamadı. Bu oynatmada kalınan yer kaydedilmeyecek.");
            testCase.window.page.hideDelay = 100;
            mouseMove(child("videoArea"), 600, 360); // an earlier test left the pointer over the controls
            tryVerify(() => !notice.visible, 3000);
            fake.emitPaused(true);
            tryVerify(() => notice.visible, 1000);
            LanguageManager.setLanguage("en");
            compare(notice.text, "Couldn’t open your profile. Your position won’t be saved for this playback.");
        }

        function test_detailsDialog() {
            mouseClick(findChild(child("playerNotice"), "bannerAction"));
            const dialog = testCase.window.dialog;
            tryVerify(() => dialog.opened, 2000);
            compare(dialog.title, "Profil açılamadı");
            verify(dialog.acceptButton.activeFocus);
            compare(dialog.acceptButton.text, "Kapat");
            compare(findChild(dialog.contentItem, "startupErrorPath").text, "/x/library.sqlite");
            keyClick(Qt.Key_Return);
            tryVerify(() => !dialog.visible, 2000);
            verify(testCase.window.visible);
        }

        function test_escapeOrderAndClose() {
            mouseClick(child("tracksButton"));
            verify(testCase.window.page.panelOpen);
            keyClick(Qt.Key_Escape);
            verify(!testCase.window.page.panelOpen);
            verify(testCase.window.visible);
            keyClick(Qt.Key_F);
            tryCompare(testCase.window, "visibility", Window.FullScreen, 2000);
            keyClick(Qt.Key_Escape);
            tryVerify(() => testCase.window.visibility !== Window.FullScreen, 2000);
            verify(testCase.window.visible);
            fake.clearCalls();
            keyClick(Qt.Key_Escape);
            tryVerify(() => !testCase.window.visible, 2000);
            verify(fake.callNames().indexOf("stop") >= 0);
        }

        function test_endOfTheFileCloses() {
            fake.emitEof();
            tryVerify(() => !testCase.window.visible, 2000);
        }

        function test_unplayableFile() {
            fake.emitError("x");
            const back = child("errorBackButton");
            tryVerify(() => back.visible, 1000);
            mouseClick(back);
            tryVerify(() => !testCase.window.visible, 2000);
        }
    }
}
