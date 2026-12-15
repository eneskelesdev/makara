// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import Makara
import MakaraTest

// T-005, T-023: the player page with a FakePlayerEngine (no VideoSurface): controls that hide, seek bar, every key of
// US-009, messages and chips, diagnostics panel and the "can't be played" view (US-010).
Item {
    id: root

    width: 1024
    height: 640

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
            hideDelay: 300
        }
    }

    SignalSpy {
        id: closeSpy

        signalName: "closeRequested"
    }

    SignalSpy {
        id: toggleSpy

        signalName: "fullScreenToggleRequested"
    }

    SignalSpy {
        id: exitSpy

        signalName: "exitFullScreenRequested"
    }

    TestCase {
        id: testCase

        property PlayerPage page: null

        function child(name) {
            const item = findChild(testCase.page, name);
            verify(item !== null, "no child " + name);
            return item;
        }

        function diagValue(row) {
            return findChild(child("diagRow" + row), "value").text;
        }

        // Loads the page and waits for the queued load() on the fake engine.
        function openPage() {
            testCase.page = createTemporaryObject(pageComponent, root);
            verify(testCase.page !== null);
            testCase.page.forceActiveFocus();
            tryVerify(() => fake.callNames().indexOf("load") >= 0, 1000);
            for (const spy of [closeSpy, toggleSpy, exitSpy]) {
                spy.target = testCase.page;
                spy.clear();
            }
        }

        function startPlayback(duration) {
            fake.emitDuration(duration);
            fake.emitFileLoaded();
            fake.emitPaused(false);
        }

        function setTracks() {
            fake.setTrackList([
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
                                      channels: 2
                                  },
                                  {
                                      type: "subtitle",
                                      id: 1,
                                      lang: "tur",
                                      codec: "subrip",
                                      selected: true
                                  }
                              ]);
        }

        name: "PlayerPage"
        when: windowShown

        function init() {
            LanguageManager.setLanguage("tr");
            fake.clearCalls();
            fake.setDiagnosticsValues({
                                          hwdecRequested: "auto-safe",
                                          hwdecCurrent: "",
                                          hwdecInterop: "",
                                          glRenderer: "",
                                          glVendor: "",
                                          videoCodec: "",
                                          width: 0,
                                          height: 0,
                                          fps: 0,
                                          droppedFrames: 0,
                                          decoderDroppedFrames: 0,
                                          firstFrameMs: -1
                                      });
            openPage();
        }

        // T-020: "Resume" opens the file at the saved position.
        function test_loadsTheFileAtTheStartPosition() {
            fake.clearCalls();
            const resumed = createTemporaryObject(pageComponent, root, {
                                                      "filePath": "/x/resumed.mkv",
                                                      "startPosition": 4360
                                                  });
            verify(resumed !== null);
            tryVerify(() => fake.callNames().indexOf("load") >= 0, 1000);
            compare(fake.lastCallArgs("load"), ["/x/resumed.mkv", 4360]);
        }

        function test_loadsTheFileAndShowsTheTime() {
            compare(fake.lastCallArgs("load"), ["/x/film.mkv", 0]);
            startPlayback(125);
            fake.emitPosition(65.4);
            compare(child("timeText").text, "00:01:05 / 00:02:05");
        }

        function test_playPauseButtonAndSpace() {
            startPlayback(60);
            const button = child("playButton");
            compare(button.text, "Duraklat (Space)");
            mouseClick(button);
            compare(fake.lastCallArgs("setPaused"), [true]);
            fake.emitPaused(true);
            compare(button.text, "Oynat (Space)");

            keyClick(Qt.Key_Space);
            compare(fake.lastCallArgs("setPaused"), [false]);
            fake.emitPaused(false);
            compare(button.text, "Duraklat (Space)");

            LanguageManager.setLanguage("en");
            compare(button.text, "Pause (Space)");
        }

        function test_seekBarClickJumpsToThatPosition() {
            startPlayback(100);
            const bar = child("seekBar");
            mouseClick(bar, bar.width / 4, bar.height / 2);
            const args = fake.lastCallArgs("seek");
            compare(args.length, 2);
            fuzzyCompare(args[0], 25, 0.5);
        }

        function test_fullScreenByKeyButtonAndDoubleClick() {
            keyClick(Qt.Key_F);
            compare(toggleSpy.count, 1);
            mouseClick(child("fullScreenButton"));
            compare(toggleSpy.count, 2);
            mouseDoubleClickSequence(child("videoArea"), root.width / 2, root.height / 3);
            compare(toggleSpy.count, 3);

            // Esc: full screen first, then the player.
            testCase.page.fullScreen = true;
            keyClick(Qt.Key_Escape);
            compare(exitSpy.count, 1);
            compare(closeSpy.count, 0);
            testCase.page.fullScreen = false;
            keyClick(Qt.Key_Escape);
            compare(exitSpy.count, 1);
            compare(closeSpy.count, 1);
        }

        function test_diagnosticsPanelShowsLiveValuesAndToggles() {
            const panel = child("diagnosticsPanel");
            verify(!panel.visible, "closed by default");
            keyClick(Qt.Key_D, Qt.ControlModifier | Qt.ShiftModifier);
            verify(panel.visible);
            compare(diagValue(0), "auto-safe");
            compare(diagValue(1), "bilinmiyor");

            fake.setDiagnosticsValues({
                                          hwdecCurrent: "vaapi",
                                          hwdecInterop: "vaapi",
                                          glRenderer: "Mesa Intel(R) UHD Graphics (CML GT2)",
                                          glVendor: "Intel",
                                          videoCodec: "hevc",
                                          width: 3840,
                                          height: 2160,
                                          fps: 23.976,
                                          droppedFrames: 1234,
                                          decoderDroppedFrames: 2,
                                          firstFrameMs: 412
                                      });
            compare(diagValue(1), "vaapi");
            compare(diagValue(2), "vaapi");
            compare(diagValue(3), "Mesa Intel(R) UHD Graphics (CML GT2)");
            compare(diagValue(4), "Intel");
            compare(diagValue(5), "hevc");
            compare(diagValue(6), "3840 × 2160");
            compare(diagValue(7), "23,98");
            compare(diagValue(8), "1.234 / 2");
            compare(diagValue(9), "412 ms");
            verify(diagValue(10) !== "", "QPA platform");

            LanguageManager.setLanguage("en");
            compare(diagValue(7), "23.98");
            compare(diagValue(8), "1,234 / 2");
            compare(findChild(child("diagRow1"), "value").text, "vaapi");

            keyClick(Qt.Key_D, Qt.ControlModifier | Qt.ShiftModifier);
            verify(!panel.visible);
            keyClick(Qt.Key_D, Qt.ControlModifier | Qt.ShiftModifier);
            verify(panel.visible);
        }

        // QA: diagnostics labels, "unknown" and the controls switch TR <-> EN in place (no page reload).
        function test_labelsSwitchLanguageInPlace() {
            const label = row => child("diagRow" + row).children[0].text;
            const trLabels = ["hwdec isteği", "hwdec etkin", "Interop", "GL oluşturucu", "GL üreticisi", "Video kodeği",
                              "Çözünürlük", "Kare hızı", "Düşen kare (çıkış / çözücü)", "İlk kare", "QPA platformu"];
            const enLabels = ["hwdec requested", "hwdec active", "Interop", "GL renderer", "GL vendor", "Video codec",
                              "Resolution", "Frame rate", "Dropped frames (output / decoder)", "First frame",
                              "QPA platform"];
            for (let i = 0; i < trLabels.length; ++i)
                compare(label(i), trLabels[i], "TR row " + i);
            compare(diagValue(1), "bilinmiyor");
            compare(diagValue(9), "bilinmiyor");
            compare(child("fullScreenButton").text, "Tam ekran (F)");
            const pageBefore = testCase.page;

            LanguageManager.setLanguage("en");
            verify(testCase.page === pageBefore, "page not recreated");
            for (let i = 0; i < enLabels.length; ++i)
                compare(label(i), enLabels[i], "EN row " + i);
            compare(diagValue(1), "unknown");
            compare(diagValue(9), "unknown");
            compare(child("fullScreenButton").text, "Full screen (F)");

            LanguageManager.setLanguage("tr");
            compare(label(0), trLabels[0]);
            compare(diagValue(1), "bilinmiyor");
        }

        // US-010: within 5 s the message, the file path and "Back"; no crash, controls gone.
        function test_unplayableFileShowsTheErrorView() {
            const errorView = child("errorView");
            verify(!errorView.visible);
            const started = Date.now();
            fake.emitError("unrecognized file format");
            tryVerify(() => errorView.visible, 5000);
            verify(Date.now() - started <= 5000);
            compare(child("errorTitle").text, "Bu dosya oynatılamıyor");
            compare(child("errorPath").text, "/x/film.mkv");
            const back = child("errorBackButton");
            compare(back.text, "Geri");
            verify(back.activeFocus, "Back takes the keyboard focus");

            // Space no longer controls playback: it presses the focused button.
            fake.clearCalls();
            keyClick(Qt.Key_Space);
            compare(fake.callNames().length, 0);
            compare(closeSpy.count, 1);
            closeSpy.clear();

            keyClick(Qt.Key_Return);
            compare(closeSpy.count, 1);
            mouseClick(back);
            compare(closeSpy.count, 2);

            LanguageManager.setLanguage("en");
            compare(child("errorTitle").text, "This file can’t be played");
            compare(back.text, "Back");
        }

        // ------------------------------------------------------------ controls that hide
        function controlsShown() {
            return testCase.page.controlsVisible;
        }

        function test_controlsHideWhilePlayingAndComeBack() {
            startPlayback(100);
            const controls = child("playerControls");
            const video = child("videoArea");
            mouseMove(video, 500, 300);
            verify(controlsShown());
            compare(video.cursorShape, Qt.ArrowCursor);
            tryVerify(() => !controlsShown(), 2000);
            compare(video.cursorShape, Qt.BlankCursor);
            tryVerify(() => !controls.visible, 2000);

            testCase.page.hideDelay = 1000;
            mouseMove(video, 520, 310);
            verify(controlsShown());
            compare(video.cursorShape, Qt.ArrowCursor);
            tryCompare(controls, "opacity", 1, 1000);

            // Over the controls they stay.
            testCase.page.hideDelay = 300;
            const button = child("playButton");
            mouseMove(button, button.width / 2, button.height / 2);
            wait(900);
            verify(controlsShown());
            mouseMove(video, 500, 300);
            tryVerify(() => !controlsShown(), 2000);
        }

        function test_controlsStayWhilePaused() {
            startPlayback(100);
            mouseMove(child("videoArea"), 500, 300);
            tryVerify(() => !controlsShown(), 2000);
            fake.emitPaused(true);
            verify(controlsShown());
            wait(900);
            verify(controlsShown());
            fake.emitPaused(false);
            verify(controlsShown(), "the countdown starts over");
            tryVerify(() => !controlsShown(), 2000);
        }

        function test_controlsStayWithMenuOrPanelOpen() {
            startPlayback(100);
            mouseMove(child("videoArea"), 500, 300);
            mouseClick(child("speedButton"));
            mouseMove(child("videoArea"), 500, 200);
            wait(900);
            verify(controlsShown());
            keyClick(Qt.Key_Escape);
            tryVerify(() => !testCase.page.menuOpen, 2000);
            mouseClick(child("tracksButton"));
            verify(testCase.page.panelOpen);
            mouseMove(child("videoArea"), 300, 200);
            wait(900);
            verify(controlsShown());
            keyClick(Qt.Key_Escape);
            verify(!testCase.page.panelOpen);
            compare(closeSpy.count, 0);
            tryVerify(() => !controlsShown(), 2000);
        }

        function test_titleIsTheGivenOneOrTheFileName() {
            compare(child("playerTitle").text, "film.mkv");
            testCase.page.title = "Severance – S01E02 – Half Loop";
            compare(child("playerTitle").text, "Severance – S01E02 – Half Loop");
            mouseClick(child("backButton"));
            compare(closeSpy.count, 1);
        }

        // ------------------------------------------------------------ seek bar
        function test_seekBarShowsTheTimeUnderThePointerAndDrags() {
            startPlayback(100);
            const bar = child("seekBar");
            const tip = child("seekTip");
            verify(!tip.visible);
            mouseMove(bar, bar.width / 2, bar.height / 2);
            tryVerify(() => tip.visible, 1000);
            compare(child("seekTipText").text, "00:00:50");
            tryCompare(child("seekTrack"), "height", 6, 1000);

            mousePress(bar, bar.width / 4, bar.height / 2);
            mouseMove(bar, bar.width * 3 / 4, bar.height / 2, -1, Qt.LeftButton);
            compare(child("seekTipText").text, "00:01:15");
            mouseRelease(bar, bar.width * 3 / 4, bar.height / 2);
            fuzzyCompare(fake.lastCallArgs("seek")[0], 75, 0.5);
        }

        function test_abMarksAndChip() {
            startPlayback(100);
            verify(!child("abMarkA").visible);
            verify(!child("abChip").visible);
            fake.emitPosition(20);
            keyClick(Qt.Key_L);
            const bar = child("seekBar");
            const markA = child("abMarkA");
            verify(markA.visible);
            compare(markA.color, Theme.colorInfo);
            fuzzyCompare(markA.x + markA.width / 2, bar.width * 0.2, 1);
            verify(!child("abRange").visible);
            compare(child("abChip").text, "A: 00:00:20");
            fake.emitPosition(60);
            keyClick(Qt.Key_L);
            verify(child("abMarkB").visible);
            const range = child("abRange");
            verify(range.visible);
            fuzzyCompare(range.width, bar.width * 0.4, 1);
            compare(child("abChip").text, "00:00:20 – 00:01:00");
            // The chips stay when the controls are gone.
            mouseMove(child("videoArea"), 500, 300);
            tryVerify(() => !child("playerControls").visible, 3000);
            verify(child("abChip").visible);
            keyClick(Qt.Key_L);
            verify(!child("abChip").visible);
        }

        // ------------------------------------------------------------ keys (US-009 table)
        function test_keys_data() {
            const shift = Qt.ShiftModifier;
            return [
                        {
                            tag: "left",
                            key: Qt.Key_Left,
                            call: "seek",
                            first: -5
                        },
                        {
                            tag: "right",
                            key: Qt.Key_Right,
                            call: "seek",
                            first: 5
                        },
                        {
                            tag: "shift+left",
                            key: Qt.Key_Left,
                            modifiers: shift,
                            call: "seek",
                            first: -30
                        },
                        {
                            tag: "shift+right",
                            key: Qt.Key_Right,
                            modifiers: shift,
                            call: "seek",
                            first: 30
                        },
                        {
                            tag: "up",
                            key: Qt.Key_Up,
                            call: "setVolume",
                            first: 55
                        },
                        {
                            tag: "down",
                            key: Qt.Key_Down,
                            call: "setVolume",
                            first: 45
                        },
                        {
                            tag: "m",
                            key: Qt.Key_M,
                            call: "setMuted",
                            first: true
                        },
                        {
                            tag: "[",
                            key: Qt.Key_BracketLeft,
                            call: "setSpeed",
                            first: 0.9
                        },
                        {
                            tag: "]",
                            key: Qt.Key_BracketRight,
                            call: "setSpeed",
                            first: 1.1
                        },
                        {
                            tag: "z",
                            key: Qt.Key_Z,
                            call: "setSubDelay",
                            first: -0.1
                        },
                        {
                            tag: "x",
                            key: Qt.Key_X,
                            call: "setSubDelay",
                            first: 0.1
                        },
                        {
                            tag: "a",
                            key: Qt.Key_A,
                            call: "selectAudioTrack",
                            first: 2
                        },
                        {
                            tag: "s",
                            key: Qt.Key_S,
                            call: "selectSubtitleTrack",
                            first: 0
                        }
                    ];
        }

        function test_keys(data) {
            startPlayback(100);
            setTracks();
            Player.setVolume(50);
            fake.clearCalls();
            keyClick(data.key, data.modifiers ?? Qt.NoModifier);
            const args = fake.lastCallArgs(data.call);
            verify(args.length > 0, data.call + " was not called");
            if (typeof data.first === "number")
                fuzzyCompare(args[0], data.first, 0.001);
            else
                compare(args[0], data.first);
            if (Player.muted)
                Player.toggleMute();
        }

        function test_resetKeys() {
            startPlayback(100);
            setTracks();
            Player.setSpeed(1.5);
            verify(child("speedChip").visible);
            compare(child("speedChip").text, "1,5x");
            keyClick(Qt.Key_Backspace);
            compare(Player.speed, 1);
            verify(!child("speedChip").visible);
            Player.setSubDelay(1);
            keyClick(Qt.Key_Z, Qt.ShiftModifier);
            compare(Player.subDelay, 0);
        }

        // T-008 note: with the focus on the seek bar, Alt+Left leaves; plain Left still seeks.
        function test_altLeftLeavesFromTheSeekBar() {
            startPlayback(100);
            child("seekBar").forceActiveFocus(Qt.TabFocusReason);
            fake.clearCalls();
            keyClick(Qt.Key_Left, Qt.AltModifier);
            compare(closeSpy.count, 1);
            compare(fake.lastCallArgs("seek").length, 0);
            keyClick(Qt.Key_Left);
            compare(fake.lastCallArgs("seek")[0], -5);
        }

        // ------------------------------------------------------------ messages, end of the file
        function test_osdShowsForAShortTime() {
            startPlayback(100);
            const osd = child("osd");
            verify(!osd.shown);
            keyClick(Qt.Key_Right);
            verify(osd.shown);
            compare(osd.text, "+5 sn");
            compare(osd.kind, "info");
            fuzzyCompare(osd.x + osd.width / 2, root.width / 2, 1);
            fuzzyCompare(osd.y + osd.height / 2, root.height / 2, 1);
            const started = Date.now();
            tryVerify(() => !osd.shown, 3000);
            verify(Date.now() - started >= 1200);
            // B right after A is refused: a warning.
            keyClick(Qt.Key_L);
            keyClick(Qt.Key_L);
            compare(osd.kind, "warning");
        }

        function test_endOfFileLeaves() {
            startPlayback(100);
            fake.emitEof();
            compare(closeSpy.count, 1);
        }

        function test_removedPageStopsPlayback() {
            startPlayback(100);
            fake.clearCalls();
            testCase.page.destroy();
            tryVerify(() => fake.callNames().indexOf("stop") >= 0, 1000);
            verify(!Player.loaded);
        }
    }
}
