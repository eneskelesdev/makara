// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import Makara
import MakaraTest

// T-005: spike player page with a FakePlayerEngine (no VideoSurface): controls, shortcuts, diagnostics panel and the
// "can't be played" view (US-010).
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
        }
    }

    SignalSpy {
        id: backSpy

        signalName: "backRequested"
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
            for (const spy of [backSpy, toggleSpy, exitSpy]) {
                spy.target = testCase.page;
                spy.clear();
            }
        }

        function startPlayback(duration) {
            fake.emitDuration(duration);
            fake.emitFileLoaded();
            fake.emitPaused(false);
        }

        name: "PlayerPageBasic"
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
            compare(button.text, "Duraklat");
            mouseClick(button);
            compare(fake.lastCallArgs("setPaused"), [true]);
            fake.emitPaused(true);
            compare(button.text, "Oynat");

            keyClick(Qt.Key_Space);
            compare(fake.lastCallArgs("setPaused"), [false]);
            fake.emitPaused(false);
            compare(button.text, "Duraklat");

            LanguageManager.setLanguage("en");
            compare(button.text, "Pause");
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

            // Esc only leaves full screen (T-023 adds "leave the player").
            keyClick(Qt.Key_Escape);
            compare(exitSpy.count, 0);
            testCase.page.fullScreen = true;
            keyClick(Qt.Key_Escape);
            compare(exitSpy.count, 1);
        }

        function test_diagnosticsPanelShowsLiveValuesAndToggles() {
            const panel = child("diagnosticsPanel");
            verify(panel.visible, "open by default in the spike");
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
            compare(child("fullScreenButton").text, "Tam ekran");
            const pageBefore = testCase.page;

            LanguageManager.setLanguage("en");
            verify(testCase.page === pageBefore, "page not recreated");
            for (let i = 0; i < enLabels.length; ++i)
                compare(label(i), enLabels[i], "EN row " + i);
            compare(diagValue(1), "unknown");
            compare(diagValue(9), "unknown");
            compare(child("fullScreenButton").text, "Full screen");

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
            const back = child("backButton");
            compare(back.text, "Geri");
            verify(back.activeFocus, "Back takes the keyboard focus");

            // Space no longer controls playback.
            fake.clearCalls();
            keyClick(Qt.Key_Space);
            compare(fake.callNames().length, 0);

            keyClick(Qt.Key_Return);
            compare(backSpy.count, 1);
            mouseClick(back);
            compare(backSpy.count, 2);

            LanguageManager.setLanguage("en");
            compare(child("errorTitle").text, "This file can’t be played");
            compare(back.text, "Back");
        }
    }
}
