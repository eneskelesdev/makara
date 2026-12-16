// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import Makara
import MakaraTest

// T-034 (US-024): the disk is pulled while its film plays (FakePlayerEngine on the shell's player page): the dialog
// with the stored position, no controls and keys behind it, "OK" / Esc back to the details, where the film is offline
// and "Resume" continues from that position once the disk is back. Rescan in Settings > Library. Rules: tst_disk_loss.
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

        property double movie: 0

        function current() {
            tryCompare(shell.stack, "busy", false);
            return shell.stack.currentItem;
        }

        function child(parent, name) {
            const item = findChild(parent, name);
            verify(item !== null, name + " not found");
            return item;
        }

        // Opens the details and plays the film up to `position` seconds.
        function playTo(position) {
            Router.openMovie(testCase.movie);
            verify(Details.playMovie(false));
            const player = current();
            compare(player.objectName, "playerScreen");
            engine.clearCalls();
            Player.attachEngine(engine);
            Player.open(player.filePath, 0, player.fileId);
            tryVerify(() => engine.callNames().indexOf("load") >= 0);
            engine.emitDuration(6000);
            engine.emitFileLoaded();
            engine.emitPosition(position - 0.5);
            engine.emitPosition(position);
            return player;
        }

        name: "DiskLostDialog"
        when: windowShown

        function init() {
            LanguageManager.setLanguage("tr");
            TestEnv.clearLibrary();
            TestEnv.clearVolumes();
            Router.start();
            TestEnv.mount("1111-AAAA", TestEnv.makeDir("disk"), "ARSIV");
            const folder = TestEnv.addVolumeFolder("disk/Filmler");
            testCase.movie = TestEnv.addShelfItem(folder, "movie", "Arsiv Filmi", 2019, 10);
            verify(testCase.movie > 0);
            TestEnv.refreshLibrary();
        }

        function cleanup() {
            Player.detachEngine(engine);
            PlayGate.cancel();
            Router.goHome();
            current();
        }

        function test_lostAndResumed_data() {
            return [
                        {
                            tag: "ok"
                        },
                        {
                            tag: "escape"
                        }
                    ];
        }

        function test_lostAndResumed(data) {
            const player = playTo(1720);
            const dialog = child(player, "diskLostDialog");
            verify(!dialog.visible);
            verify(TestEnv.unmount(TestEnv.path("disk")));
            tryCompare(dialog, "opened", true);
            compare(engine.callNames().pop(), "stop");
            compare(dialog.title, "Disk bağlantısı kesildi");
            compare(child(dialog.contentItem, "diskLostText").text,
                    "<b>ARSIV</b> çıkarıldı ya da bağlantısı koptu. Kaldığın yer kaydedildi: 00:28:40.");
            verify(dialog.acceptButton.activeFocus);
            verify(!dialog.rejectButton.visible);
            tryCompare(child(player, "playerControls"), "visible", false);
            verify(!child(player, "errorView").visible);

            if (data.tag === "ok")
                mouseClick(dialog.acceptButton);
            else
                keyClick(Qt.Key_Escape);
            tryCompare(Router, "currentPage", Router.Movie);
            const page = current();
            compare(page.objectName, "moviePage");
            verify(!DiskLoss.lost);
            verify(child(page, "detailOfflineBadge").visible);
            compare(child(page, "detailPlay").text, "Devam et (00:28:40)");

            TestEnv.mount("1111-AAAA", TestEnv.makeDir("disk1/Filmler").replace("/Filmler", ""), "ARSIV");
            tryCompare(Details.movie, "available", true);
            mouseClick(child(page, "detailPlay"));
            const again = current();
            compare(again.objectName, "playerScreen");
            compare(again.startPosition, 1720);
            verify(again.filePath.startsWith(TestEnv.path("disk1")));
        }

        function test_withoutAPosition() {
            const player = playTo(5);
            verify(TestEnv.unmount(TestEnv.path("disk")));
            const dialog = child(player, "diskLostDialog");
            tryCompare(dialog, "opened", true);
            compare(child(dialog.contentItem, "diskLostText").text, "<b>ARSIV</b> çıkarıldı ya da bağlantısı koptu.");
        }

        function test_rescanButton() {
            Router.openSettings("library");
            const button = child(current(), "rescanButton");
            verify(button.visible);
            compare(button.text, "Yeniden tara");
            let finished = 0;
            const count = () => ++finished;
            Scanner.scanFinished.connect(count);
            mouseClick(button);
            tryVerify(() => finished === 1);
            Scanner.scanFinished.disconnect(count);
            tryCompare(button, "loading", false);
        }
    }
}
