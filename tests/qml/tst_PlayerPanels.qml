// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import Makara
import MakaraTest

// T-024: speed menu (US-011), subtitle / audio panel (US-013) and subtitle delay (US-014) of the player page.
Item {
    id: root

    width: 1280
    height: 720

    FakePlayerEngine {
        id: fake
    }

    Component {
        id: pageComponent

        PlayerPage {
            anchors.fill: parent
            useVideoSurface: false
            engine: fake
            filePath: "/x/film.mkv"
        }
    }

    SignalSpy {
        id: closeSpy

        signalName: "closeRequested"
    }

    TestCase {
        id: testCase

        property PlayerPage page: null

        function child(name) {
            const item = findChild(testCase.page, name);
            verify(item !== null, "no child " + name);
            return item;
        }

        function inMenu(name) {
            return findChild(testCase.page.speedMenu.contentItem, name);
        }

        function option(index) {
            const item = inMenu("speedOption_" + index);
            verify(item !== null, "no speed option " + index);
            return item;
        }

        function setTracks(audioId, subtitleId) {
            fake.setTrackList([
                                  {
                                      type: "audio",
                                      id: 1,
                                      lang: "tur",
                                      codec: "ac3",
                                      channels: 6,
                                      selected: audioId === 1
                                  },
                                  {
                                      type: "audio",
                                      id: 2,
                                      lang: "eng",
                                      codec: "aac",
                                      channels: 2,
                                      title: "Yorum",
                                      selected: audioId === 2
                                  },
                                  {
                                      type: "subtitle",
                                      id: 1,
                                      lang: "tur",
                                      codec: "subrip",
                                      selected: subtitleId === 1
                                  },
                                  {
                                      type: "subtitle",
                                      id: 2,
                                      lang: "eng",
                                      codec: "subrip",
                                      external: true,
                                      externalPath: "/x/film.en.srt",
                                      selected: subtitleId === 2
                                  }
                              ]);
        }

        name: "PlayerPanels"
        when: windowShown

        function init() {
            LanguageManager.setLanguage("tr");
            testCase.page = createTemporaryObject(pageComponent, root);
            verify(testCase.page !== null);
            testCase.page.forceActiveFocus();
            tryVerify(() => fake.callNames().indexOf("load") >= 0, 1000);
            fake.emitDuration(100);
            fake.emitFileLoaded();
            fake.emitPaused(false);
            setTracks(1, 1);
            fake.clearCalls();
            closeSpy.target = testCase.page;
            closeSpy.clear();
        }

        function cleanup() {
            fake.clearCalls();
        }

        function test_speedMenuAppliesAPreset() {
            mouseClick(child("speedButton"));
            tryVerify(() => testCase.page.menuOpen, 1000);
            verify(option(2).current);
            // Above the button, as high as its rows.
            const menu = testCase.page.speedMenu;
            verify(menu.height > 6 * Theme.menuItemHeight, "height " + menu.height);
            compare(menu.y, -menu.height - Theme.playerMenuGap);
            tryVerify(() => option(2).activeFocus, 1000);
            mouseClick(option(4));
            fuzzyCompare(fake.lastCallArgs("setSpeed")[0], 1.5, 0.001);
            compare(Player.speed, 1.5);
            tryVerify(() => !testCase.page.menuOpen, 1000);
            compare(child("speedButton").text, "1,5x");
        }

        function test_speedMenuWithAValueThatIsNoPreset() {
            Player.setSpeed(1.3);
            mouseClick(child("speedButton"));
            tryVerify(() => testCase.page.menuOpen, 1000);
            for (let i = 0; i < 6; ++i)
                verify(!option(i).current, "option " + i);
            compare(inMenu("speedMenuValue").text, "1,3x");
            // The speed keys work with the menu open; the arrows belong to the menu.
            tryVerify(() => option(0).activeFocus, 1000);
            keyClick(Qt.Key_BracketRight);
            fuzzyCompare(Player.speed, 1.4, 0.001);
            fake.clearCalls();
            keyClick(Qt.Key_Down);
            verify(option(1).activeFocus);
            compare(fake.callNames().length, 0);
            keyClick(Qt.Key_Return);
            compare(Player.speed, 0.75);
            compare(closeSpy.count, 0);
        }

        function test_panelListsAndSelectsTracks() {
            mouseClick(child("tracksButton"));
            const panel = child("trackPanel");
            verify(panel.visible);
            waitForRendering(panel);
            compare(panel.width, 400);
            compare(panel.x + panel.width, root.width);
            verify(child("subtitleList").visible);
            compare(findChild(child("subtitle_0"), "trackName").text, "Kapalı");
            compare(findChild(child("subtitle_1"), "trackName").text, "Türkçe – SRT");
            compare(findChild(child("subtitle_1"), "trackDetail").text, "Gömülü");
            compare(findChild(child("subtitle_2"), "trackDetail").text, "Harici · film.en.srt");
            verify(child("subtitle_1").current);
            mouseClick(child("subtitle_0"));
            compare(fake.lastCallArgs("selectSubtitleTrack"), [0]);
            setTracks(1, 0);
            verify(child("subtitle_0").current);
            verify(!child("subtitle_1").current);

            mouseClick(child("tabAudio"));
            waitForRendering(panel);
            verify(!child("subtitleList").visible);
            compare(findChild(child("audio_1"), "trackName").text, "Türkçe – AC3 5.1");
            compare(findChild(child("audio_2"), "trackDetail").text, "Yorum");
            mouseClick(child("audio_2"));
            compare(fake.lastCallArgs("selectAudioTrack"), [2]);
            LanguageManager.setLanguage("en");
            compare(findChild(child("audio_1"), "trackName").text, "Turkish – AC3 5.1");

            mouseClick(child("panelClose"));
            verify(!testCase.page.panelOpen);
            verify(testCase.page.activeFocus);
        }

        function test_panelSignals() {
            const panel = child("trackPanel");
            let searches = 0;
            panel.searchOnlineRequested.connect(() => ++searches);
            mouseClick(child("tracksButton"));
            verify(!child("searchOnline").visible, "not a library file");
            panel.onlineSearchAvailable = true;
            waitForRendering(panel);
            mouseClick(child("searchOnline"));
            compare(searches, 1);
        }

        function test_delayButtonsFieldAndReset() {
            mouseClick(child("tracksButton"));
            waitForRendering(child("trackPanel"));
            const input = child("delayInput");
            compare(input.text, "0,0");
            mouseClick(child("delayPlus"));
            mouseClick(child("delayPlus"));
            fuzzyCompare(Player.subDelay, 0.2, 0.001);
            compare(input.text, "+0,2");
            mouseClick(child("delayMinus"));
            fuzzyCompare(Player.subDelay, 0.1, 0.001);
            mouseClick(child("delayReset"));
            compare(Player.subDelay, 0);

            // Typing: letters are text, not shortcuts; out of range is clamped, nonsense is dropped.
            mouseClick(input);
            input.selectAll();
            fake.clearCalls();
            for (const c of "max")
                keyClick(c);
            compare(fake.callNames().length, 0);
            keyClick(Qt.Key_Return);
            compare(Player.subDelay, 0);
            compare(input.text, "0,0");
            input.selectAll();
            for (const c of "-1,5")
                keyClick(c);
            keyClick(Qt.Key_Return);
            compare(Player.subDelay, -1.5);
            input.selectAll();
            for (const c of "99")
                keyClick(c);
            keyClick(Qt.Key_Return);
            compare(Player.subDelay, 60);

            // Esc leaves the field's panel, not the player.
            keyClick(Qt.Key_Escape);
            verify(!testCase.page.panelOpen);
            compare(closeSpy.count, 0);
        }

        function test_delayNeedsASubtitle() {
            mouseClick(child("tracksButton"));
            verify(child("delayInput").enabled);
            setTracks(1, 0);
            for (const name of ["delayInput", "delayMinus", "delayPlus", "delayReset"])
                verify(!child(name).enabled, name);
        }

        // ------------------------------------------------------------ subtitle files (T-025)
        function test_dropASubtitle() {
            const drop = child("subtitleDrop");
            compare(drop.subtitleOf(["file:///x/photo.jpg"]).toString(), "");
            compare(drop.subtitleOf(["file:///x/photo.jpg", "file:///x/film.tr.SRT"]).toString(),
                    "file:///x/film.tr.SRT");
            verify(!child("dropOverlay").visible);
            drop.fileDropped("file:///x/film.tr.srt");
            compare(fake.lastCallArgs("addExternalSubtitle"), ["/x/film.tr.srt", true]);
        }

        function test_unreadableSubtitleShowsAToast() {
            const toast = child("playerToast");
            verify(!toast.open);
            Player.loadSubtitle("file:///x/film.tr.srt");
            fake.emitSubtitleFailed("/x/film.tr.srt");
            verify(toast.open);
            compare(toast.text, "Altyazı yüklenemedi");
            compare(toast.detail, "film.tr.srt");
            verify(!Player.failed);
            LanguageManager.setLanguage("en");
            compare(toast.text, "Couldn’t load subtitles");
        }
    }
}
