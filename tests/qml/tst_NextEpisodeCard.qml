// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import Makara
import MakaraTest

// T-043 (US-031): the "Up next" card on the shell's player page: text, focus, no controls behind it; "Play now" goes on
// in the same page, "Cancel" / Esc return to the series; the switch in Settings > General. Rules: tst_next_episode.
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

        property double series: 0
        property double first: 0
        property double second: 0

        function current() {
            tryCompare(shell.stack, "busy", false);
            return shell.stack.currentItem;
        }

        function child(parent, name) {
            const item = findChild(parent, name);
            verify(item !== null, name + " not found");
            return item;
        }

        // Plays the first episode to its end.
        function finishFirst() {
            Router.openSeries(testCase.series);
            current();
            verify(Details.playEpisode(testCase.first, false));
            const player = current();
            compare(player.objectName, "playerScreen");
            engine.clearCalls();
            Player.attachEngine(engine);
            Player.open(player.filePath, 0, player.fileId);
            tryVerify(() => engine.callNames().indexOf("load") >= 0);
            engine.emitDuration(2400);
            engine.emitFileLoaded();
            engine.emitPosition(2398.5);
            engine.emitPosition(2399.5);
            engine.emitEof();
            return player;
        }

        name: "NextEpisodeCard"
        when: windowShown

        function init() {
            failOnWarning(/ReferenceError|TypeError/);
            LanguageManager.setLanguage("tr");
            NextEpisode.autoplay = true;
            TestEnv.clearLibrary();
            Router.start();
            const folder = TestEnv.addLibraryFolder("lib/Diziler");
            testCase.series = TestEnv.addShelfItem(folder, "series", "Dark", 2017, 10);
            verify(testCase.series > 0);
            verify(TestEnv.sql("DELETE FROM media_files"));
            verify(TestEnv.sql("DELETE FROM episodes"));
            testCase.first = TestEnv.addEpisodeFile(folder, testCase.series, 1, 3);
            testCase.second = TestEnv.addEpisodeFile(folder, testCase.series, 1, 4);
            verify(TestEnv.sql("UPDATE episodes SET title = 'Yalanlar' WHERE episode = 4"));
            TestEnv.refreshLibrary();
        }

        function cleanup() {
            Player.detachEngine(engine);
            Router.goHome();
            current();
        }

        function cleanupTestCase() {
            NextEpisode.autoplay = true;
            TestEnv.clearLibrary();
            LanguageManager.setLanguage("en");
        }

        function test_playNow() {
            const player = finishFirst();
            const card = child(player, "nextEpisodeCard");
            verify(card.visible);
            compare(child(card, "nextHeadline").text, "Sıradaki: S01 B04 – Yalanlar");
            compare(child(card, "nextCountdown").text, "10 sn içinde başlıyor");
            verify(child(card, "nextPlay").activeFocus);
            tryCompare(child(player, "playerControls"), "visible", false);
            tryCompare(NextEpisode, "secondsLeft", 9, 3000);
            compare(child(card, "nextCountdown").text, "9 sn içinde başlıyor");

            engine.clearCalls();
            keyClick(Qt.Key_Return);
            verify(!card.visible);
            compare(current(), player); // the same page: full screen stays
            compare(player.fileId, testCase.second);
            tryVerify(() => engine.callNames().indexOf("load") >= 0);
            compare(engine.lastCallArgs("load")[0], player.filePath);
            engine.emitFileLoaded();
            tryCompare(child(player, "playerControls"), "visible", true);
            engine.clearCalls();
            keyClick(Qt.Key_Space); // the keys are the player's again
            verify(engine.callNames().indexOf("setPaused") >= 0);
        }

        function test_cancel_data() {
            return [
                        {
                            tag: "button"
                        },
                        {
                            tag: "escape"
                        }
                    ];
        }

        function test_cancel(data) {
            const player = finishFirst();
            if (data.tag === "button")
                mouseClick(child(player, "nextCancel"));
            else
                keyClick(Qt.Key_Escape);
            tryCompare(Router, "currentPage", Router.Series);
            compare(current().objectName, "seriesPage");
            verify(!NextEpisode.waiting);
        }

        function test_switchedOffInSettings() {
            Router.openSettings("general");
            const toggle = child(current(), "autoplayToggle");
            compare(toggle.text, "Sonraki bölümü otomatik oynat");
            verify(toggle.checked);
            mouseClick(toggle);
            verify(!toggle.checked);
            verify(!NextEpisode.autoplay);
            Router.goHome();
            finishFirst();
            tryCompare(Router, "currentPage", Router.Series);
            verify(!NextEpisode.waiting);
        }
    }
}
