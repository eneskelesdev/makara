// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import Makara
import MakaraTest

// T-039 (US-027): the player's online subtitle panel with the fake OpenSubtitles server, in every state.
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
            filePath: TestEnv.path("arsiv/film.mkv")
            title: "Inception"
        }
    }

    SignalSpy {
        id: settingsSpy

        signalName: "settingsRequested"
    }

    TestCase {
        id: testCase

        property PlayerPage page: null

        function child(name) {
            const item = findChild(testCase.page, name);
            verify(item !== null, "no child " + name);
            return item;
        }

        function openPage(fileId) {
            testCase.page = createTemporaryObject(pageComponent, root, {
                                                      fileId: fileId
                                                  });
            verify(testCase.page !== null);
            testCase.page.forceActiveFocus();
            tryVerify(() => fake.callNames().indexOf("load") >= 0, 1000);
            fake.emitDuration(100);
            fake.emitFileLoaded();
            fake.emitPaused(false);
            fake.setTrackList([]);
            fake.clearCalls();
            settingsSpy.target = testCase.page;
            settingsSpy.clear();
        }

        function openPanel(mode) {
            verify(TestEnv.setOpenSubtitlesMode(mode));
            mouseClick(child("tracksButton"));
            waitForRendering(child("trackPanel"));
            mouseClick(child("searchOnline"));
            verify(!child("trackPanel").visible);
            verify(testCase.page.panelOpen);
        }

        function account(stored) {
            TestEnv.setOpenSubtitlesAccount(stored ? "test-key-0000" : "", stored ? "test-user" : "", stored
                                            ? "test-password" : "");
            tryCompare(SubtitleSettings, "hasAccount", stored);
        }

        name: "OnlineSubtitlePanel"
        when: windowShown

        function init() {
            failOnWarning(/ReferenceError|TypeError/);
            LanguageManager.setLanguage("tr");
            TestEnv.clearLibrary();
            const folder = TestEnv.addLibraryFolder("arsiv");
            TestEnv.makeFile("arsiv/film.mkv", 200000);
            account(true);
            openPage(TestEnv.addShelfItem(folder, "unmatched", "Inception", 2010, 1));
        }

        function cleanup() {
            fake.clearCalls();
            TestEnv.setOpenSubtitlesMode("normal");
            account(false);
        }

        function test_resultsFilterAndDownload() {
            openPanel("normal");
            compare(SubtitleSearch.state, "searching");
            verify(child("searchingText").visible);
            tryCompare(SubtitleSearch, "state", "results", 10000);
            const first = child("result_0");
            compare(findChild(first, "resultName").text, "Inception.2010.1080p.BluRay.x264.tr.srt");
            compare(findChild(first, "resultLanguage").text, "Türkçe");
            compare(findChild(first, "resultDownloads").text, "5.400 indirme");
            verify(findChild(first, "resultMatch").visible);
            verify(!findChild(child("result_1"), "resultMatch").visible);
            compare(child("quotaLeft").text, "Bugün kalan: 17 / 20");
            compare(child("languageFilter").text, "Türkçe, İngilizce");

            mouseClick(child("languageFilter"));
            const menu = child("onlinePanel").filterMenu;
            tryCompare(menu, "opened", true);
            compare(menu.actions.map(a => a.text).join("|"), "Türkçe, İngilizce|Türkçe|İngilizce|Tüm diller");
            mouseClick(findChild(menu.contentItem, "menuItem_en"));
            compare(SubtitleSearch.state, "searching");
            tryCompare(SubtitleSearch, "state", "results", 10000);
            compare(findChild(child("result_0"), "resultLanguage").text, "İngilizce");
            tryCompare(menu, "visible", false);

            const button = child("download_0");
            button.forceActiveFocus(Qt.TabFocusReason);
            keyClick(Qt.Key_Return);
            verify(button.loading);
            tryVerify(() => fake.callNames().indexOf("addExternalSubtitle") >= 0, 10000);
            verify(!testCase.page.panelOpen);
            const path = fake.lastCallArgs("addExternalSubtitle")[0];
            fake.setTrackList([
                                  {
                                      type: "subtitle",
                                      id: 1,
                                      lang: "en",
                                      codec: "subrip",
                                      external: true,
                                      externalPath: path,
                                      selected: true
                                  }
                              ]);
            const osd = child("osd");
            compare(osd.text, "Altyazı yüklendi – bugün kalan: 16");
            mouseClick(child("tracksButton"));
            compare(findChild(child("subtitle_1"), "trackDetail").text,
                    "İndirildi · Inception.2010.1080p.BluRay.x264.en.srt");
            verify(!Player.paused);
            verify(fake.callNames().indexOf("setPaused") < 0);
        }

        function test_backAndEscape() {
            openPanel("normal");
            mouseClick(child("onlineBack"));
            verify(child("trackPanel").visible);
            compare(SubtitleSearch.state, "idle");
            mouseClick(child("searchOnline"));
            keyClick(Qt.Key_Escape);
            verify(!testCase.page.panelOpen);
            verify(testCase.page.activeFocus);
        }

        function test_noAccount() {
            account(false);
            openPanel("normal");
            compare(SubtitleSearch.state, "noAccount");
            const message = child("noAccountMessage");
            verify(message.visible);
            compare(findChild(message, "messageTitle").text, "OpenSubtitles hesabı tanımlı değil");
            verify(findChild(message, "onlineLoadFromFile").visible);
            waitForRendering(message);
            mouseClick(findChild(message, "goToSettings"));
            compare(settingsSpy.count, 1);
            compare(settingsSpy.signalArguments[0][0], "subtitles");
        }

        function test_messages_data() {
            return [
                        {
                            tag: "empty",
                            message: "emptyMessage",
                            title: "Altyazı bulunamadı",
                            button: "onlineLoadFromFile"
                        },
                        {
                            tag: "offline",
                            message: "errorMessage",
                            title: "Bağlantı kurulamadı",
                            button: "retrySearch"
                        },
                        {
                            tag: "badCredentials",
                            message: "authMessage",
                            title: "Giriş yapılamadı",
                            button: "goToSettings"
                        }
                    ];
        }
        function test_messages(data) {
            openPanel(data.tag);
            tryVerify(() => child(data.message).visible, 10000);
            compare(findChild(child(data.message), "messageTitle").text, data.title);
            const button = findChild(child(data.message), data.button);
            verify(button.visible);
            verify(!Player.failed);
            compare(fake.callNames().filter(name => name !== "setSubtitleInsets").length, 0);
            if (data.tag === "offline") {
                verify(TestEnv.setOpenSubtitlesMode("normal"));
                waitForRendering(button);
                mouseClick(button);
                tryCompare(SubtitleSearch, "state", "results", 10000);
            }
        }

        function test_quota() {
            openPanel("normal");
            tryCompare(SubtitleSearch, "state", "results", 10000);
            verify(TestEnv.setOpenSubtitlesMode("quotaExceeded"));
            waitForRendering(child("download_0"));
            mouseClick(child("download_0"));
            tryCompare(SubtitleSearch, "quotaFull", true, 10000);
            const note = child("quotaNote");
            verify(note.visible);
            verify(note.text.startsWith("Günlük indirme hakkı doldu. Sıfırlanma: "), note.text);
            verify(!child("download_0").enabled);
            compare(child("quotaLeft").text, "Bugün kalan: 0 / 20");
            verify(testCase.page.panelOpen);
        }

        function test_onlyForLibraryFiles() {
            testCase.page.destroy();
            wait(0);
            fake.clearCalls();
            openPage(0);
            mouseClick(child("tracksButton"));
            verify(!child("searchOnline").visible);
        }
    }
}
