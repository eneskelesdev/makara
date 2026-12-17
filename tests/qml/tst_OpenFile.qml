// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import Makara
import MakaraTest

// T-044 (US-032): Ctrl+O opens the file chooser; a video dropped on the window plays, on the open player in its place;
// a subtitle goes to the player, other files are refused. Rules: tst_external_file.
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

        function current() {
            tryCompare(shell.stack, "busy", false);
            return shell.stack.currentItem;
        }

        name: "OpenFile"
        when: windowShown

        function init() {
            failOnWarning(/ReferenceError|TypeError/);
            Router.start();
            current();
            shell.focusPage();
        }

        function cleanup() {
            Player.detachEngine(engine);
            Router.goHome();
            current();
        }

        function test_ctrlO() {
            keyClick(Qt.Key_O, Qt.ControlModifier);
            tryCompare(shell.openVideoDialog, "visible", true);
            shell.openVideoDialog.close();
            tryCompare(shell.openVideoDialog, "visible", false);
        }

        function test_drop() {
            const video = TestEnv.makeFile("indirilen/Film.mkv");
            const second = TestEnv.makeFile("indirilen/Film 2.mp4");
            verify(!TestEnv.drop(shell, ["file:///x/photo.jpg"]));
            verify(!TestEnv.drop(shell, ["file:///x/film.srt"])); // no player to load it
            compare(Router.currentPage, Router.Home);

            verify(TestEnv.drop(shell, ["file:///x/photo.jpg", "file://" + video]));
            tryCompare(Router, "currentPage", Router.Player);
            const player = current();
            compare(player.filePath, video);
            verify(player.fileId < 0);
            verify(!findChild(shell, "videoDrop").containsDrag);

            // On the player: a subtitle is its own, another video plays instead.
            Player.attachEngine(engine);
            Player.open(player.filePath, 0, player.fileId);
            tryVerify(() => engine.callNames().indexOf("load") >= 0);
            engine.emitFileLoaded();
            engine.clearCalls();
            verify(TestEnv.drop(shell, ["file://" + TestEnv.makeFile("indirilen/Film.srt")]));
            compare(current(), player);
            compare(player.filePath, video);
            verify(TestEnv.drop(shell, ["file://" + second]));
            tryCompare(player, "filePath", second);
            compare(current(), player);
        }
    }
}
