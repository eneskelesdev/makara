// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import Makara
import MakaraTest

// QA (T-014, US-001, NFR-07/11/13): Settings > TMDB in the real shell at 1024 x 640 on the fake service graph, beyond
// the developer's tests: double click / Enter twice while testing saves once; language switch and leaving the page while
// a test runs; after a save no item of the window shows the full key (text, placeholder, accessible name/description);
// the banner does not flash while a stored key is read again; focus ring of the field; nothing cut off in every help
// state (TR and EN).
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

        readonly property string validKey: "test-key-0000"
        readonly property string secretKey: "qa-secret-key-7777"
        readonly property string envKey: "qa-env-key-4321"

        function page() {
            tryCompare(shell.stack, "busy", false);
            return shell.stack.currentItem;
        }

        function openTmdb() {
            Router.openSettings("tmdb");
            const settings = page();
            compare(settings.objectName, "settingsPage");
            compare(settings.section, "tmdb");
            wait(50);
            return settings.tmdbSection;
        }

        function setKeys(stored, environment) {
            TestEnv.setTmdbKeys(stored, environment);
            const source = stored !== "" ? "settings" : environment !== "" ? "env" : "none";
            tryCompare(TmdbSettings, "keySource", source);
            tryCompare(TmdbSettings, "loaded", true);
        }

        function enterKey(section, key) {
            section.keyField.forceActiveFocus(Qt.TabFocusReason);
            section.keyField.selectAll();
            keyClick(Qt.Key_Delete);
            for (const c of key)
                keyClick(c);
            compare(section.keyField.text, key);
        }

        function helpText(section) {
            return findChild(section.helpLine, "helpText").text;
        }

        // Every string an item of the tree shows or announces.
        function visibleStrings(node, out) {
            for (const name of ["text", "displayText", "placeholderText", "title"]) {
                if (node[name] !== undefined && node[name] !== null)
                    out.push(String(node[name]));
            }
            if (node.Accessible) {
                out.push(String(node.Accessible.name));
                out.push(String(node.Accessible.description));
            }
            for (const child of node.children)
                visibleStrings(child, out);
            return out;
        }

        name: "TmdbSectionQa"
        when: windowShown

        function init() {
            LanguageManager.setLanguage("en");
            verify(TestEnv.setTmdbOnline(true));
            TestEnv.setTmdbServerMode("normal");
            setKeys(validKey, "");
            Router.start("");
            compare(page().objectName, "homePage");
        }

        function cleanupTestCase() {
            LanguageManager.setLanguage("system");
            TestEnv.setTmdbOnline(true);
            TestEnv.setTmdbServerMode("normal");
            TestEnv.setTmdbKeys(validKey, "");
            Router.start("");
        }

        // ------------------------------------------------------------------ races
        function test_doubleClickAndEnterTwiceSaveOnce() {
            setKeys("", "");
            TestEnv.setTmdbServerMode("slow");
            const section = openTmdb();
            const before = TestEnv.keyBecameValidCount();
            enterKey(section, secretKey);
            mouseClick(section.saveButton);
            mouseClick(section.saveButton);
            mouseDoubleClickSequence(section.saveButton);
            section.keyField.forceActiveFocus(Qt.TabFocusReason);
            keyClick(Qt.Key_Return);
            keyClick(Qt.Key_Enter);
            compare(TmdbSettings.state, "testing");
            verify(section.keyField.readOnly, "the field is read-only while testing");
            // Typing during the test does not change what is being saved.
            keyClick("x");
            compare(section.keyField.text, secretKey);
            tryCompare(TmdbSettings, "state", "verified", 10000);
            wait(300);
            compare(TestEnv.keyBecameValidCount(), before + 1, "exactly one verification");
            verify(TestEnv.storedTmdbKeyIs(secretKey));
            compare(section.keyField.text, "");
        }

        function test_languageChangeWhileTesting() {
            setKeys("", "");
            TestEnv.setTmdbServerMode("slow");
            const section = openTmdb();
            enterKey(section, secretKey);
            keyClick(Qt.Key_Return);
            compare(helpText(section), "Testing…");
            LanguageManager.setLanguage("tr");
            compare(TmdbSettings.state, "testing");
            compare(helpText(section), "Test ediliyor…");
            compare(section.saveButton.text, "Kaydet ve test et");
            compare(section.keyField.text, secretKey, "the typed key survives the language switch");
            tryCompare(TmdbSettings, "state", "verified", 10000);
            compare(helpText(section), "Doğrulandı");
            LanguageManager.setLanguage("en");
            compare(helpText(section), "Verified");
            compare(section.keyField.displayText, "••••7777");
        }

        function test_leavingThePageWhileTesting() {
            setKeys("", "");
            TestEnv.setTmdbServerMode("slow");
            let section = openTmdb();
            const before = TestEnv.keyBecameValidCount();
            enterKey(section, secretKey);
            keyClick(Qt.Key_Return);
            compare(TmdbSettings.state, "testing");
            Router.goHome();
            const home = page();
            compare(home.objectName, "homePage");
            verify(home.noKeyBanner.visible, "no key yet while the test runs");
            tryCompare(TmdbSettings, "state", "verified", 10000);
            tryVerify(() => !home.noKeyBanner.visible, 2000, "the banner goes once the key is saved");
            compare(TestEnv.keyBecameValidCount(), before + 1);
            section = openTmdb();
            compare(section.keyField.text, "");
            compare(section.keyField.displayText, "••••7777");
            verify(TestEnv.storedTmdbKeyIs(secretKey));
        }

        function test_reopeningAfterInvalidStartsClean() {
            TestEnv.setTmdbServerMode("invalidKey");
            let section = openTmdb();
            enterKey(section, secretKey);
            keyClick(Qt.Key_Return);
            tryCompare(TmdbSettings, "state", "invalid", 10000);
            Router.goHome();
            section = openTmdb();
            // The rejected key is not kept anywhere once the page is gone, and its error is not shown again.
            compare(section.keyField.text, "");
            compare(section.keyField.displayText, "••••0000");
            verify(TestEnv.storedTmdbKeyIs(validKey));
            compare(TmdbSettings.state, "idle");
            verify(!section.keyField.error);
            // The same when only the section changes (the page stays).
            enterKey(section, secretKey);
            keyClick(Qt.Key_Return);
            tryCompare(TmdbSettings, "state", "invalid", 10000);
            Router.openSettings("general");
            wait(50);
            section = openTmdb();
            compare(TmdbSettings.state, "idle");
            verify(!section.keyField.error);
        }

        // ------------------------------------------------------------------ secrecy in the UI
        function test_noItemShowsTheFullKeyAfterASave() {
            setKeys("", envKey);
            let section = openTmdb();
            for (const s of visibleStrings(root, []))
                verify(s.indexOf(envKey) < 0, "environment key visible: " + s);
            enterKey(section, secretKey);
            keyClick(Qt.Key_Return);
            tryCompare(TmdbSettings, "state", "verified", 10000);
            const strings = visibleStrings(root, []);
            // Sanity: the walk reaches the field (its mask is among the strings).
            verify(strings.some(s => s.indexOf("••••7777") >= 0), "the walk did not reach the key field");
            for (const s of strings)
                verify(s.indexOf(secretKey) < 0 && s.indexOf(envKey) < 0, "full key visible: " + s);
            // Also in Turkish and after the offline path.
            LanguageManager.setLanguage("tr");
            verify(TestEnv.setTmdbOnline(false));
            enterKey(section, "qa-offline-key-2468");
            keyClick(Qt.Key_Return);
            tryCompare(TmdbSettings, "state", "offline", 10000);
            for (const s of visibleStrings(root, []))
                verify(s.indexOf("qa-offline-key-2468") < 0, "full key visible: " + s);
            compare(section.keyField.displayText, "••••2468");
        }

        // ------------------------------------------------------------------ banner
        function test_bannerDoesNotFlashWhileTheKeyIsReadAgain() {
            const banner = page().noKeyBanner;
            verify(!banner.visible);
            let shown = 0;
            const watch = () => {
                if (banner.visible)
                ++shown;
            };
            banner.visibleChanged.connect(watch);
            TestEnv.setTmdbKeys(validKey, "");
            wait(200);
            TestEnv.setTmdbKeys(validKey, envKey);
            wait(200);
            banner.visibleChanged.disconnect(watch);
            compare(shown, 0);
        }

        function test_bannerKeyboardFromHomeInTurkish() {
            LanguageManager.setLanguage("tr");
            setKeys("", "");
            const home = page();
            tryVerify(() => home.noKeyBanner.visible);
            const action = findChild(home.noKeyBanner, "bannerAction");
            compare(findChild(home.noKeyBanner, "bannerText").text,
                    "TMDB anahtarı yok: posterler ve film bilgileri indirilemiyor.");
            compare(action.Accessible.name, "Ayarlara git");
            // Reachable with Tab from the page.
            let reached = false;
            for (let i = 0; i < 12 && !reached; ++i) {
                keyClick(Qt.Key_Tab);
                reached = root.Window.activeFocusItem === action;
            }
            verify(reached, "Tab reaches 'Ayarlara git'");
            verify(action.visualFocus);
            keyClick(Qt.Key_Space);
            compare(page().section, "tmdb");
            verify(page().tmdbSection.visible);
        }

        // ------------------------------------------------------------------ focus
        function test_fieldShowsAFocusRing() {
            const section = openTmdb();
            const field = section.keyField;
            const before = field.background.border.width;
            field.forceActiveFocus(Qt.TabFocusReason);
            verify(field.activeFocus);
            verify(field.background.border.width > before, "thicker border with focus");
            compare(String(field.background.border.color), String(Theme.colorAccent));
            compare(field.displayText, "••••0000");
            // With focus the mask gives way to the placeholder (the field is for a new key).
            compare(findChild(field, "placeholder").text, "Paste your TMDB API key");
        }

        // ------------------------------------------------------------------ layout
        function test_everyStateFitsAtMinimumSize_data() {
            const rows = [];
            for (const language of ["en", "tr"]) {
                for (const state of ["hint", "testing", "verified", "invalid", "offline", "failed", "env"])
                    rows.push({
                                  tag: language + "-" + state,
                                  language: language,
                                  state: state
                              });
            }
            return rows;
        }

        function test_everyStateFitsAtMinimumSize(data) {
            LanguageManager.setLanguage(data.language);
            setKeys(data.state === "env" ? "" : validKey, data.state === "env" ? envKey : "");
            TestEnv.setKeychainAvailable(false);
            const section = openTmdb();
            if (data.state === "testing")
                TestEnv.setTmdbServerMode("slow");
            if (data.state === "invalid")
                TestEnv.setTmdbServerMode("invalidKey");
            if (data.state === "offline")
                verify(TestEnv.setTmdbOnline(false));
            if (data.state === "failed")
                TestEnv.setSecretStoreFailing(true);
            if (data.state !== "hint" && data.state !== "env") {
                enterKey(section, secretKey);
                keyClick(Qt.Key_Return);
                if (data.state !== "testing")
                    tryCompare(TmdbSettings, "state", data.state, 10000);
                else
                    compare(TmdbSettings.state, "testing");
            }
            wait(50);
            const card = findChild(section, "tmdbCard");
            const right = card.mapToItem(root, card.width, 0).x;
            verify(right <= root.width + 0.5);
            const texts = [];
            const walk = node => {
                if (node instanceof Text && node.visible)
                texts.push(node);
                for (const child of node.children)
                walk(child);
            };
            walk(section);
            for (const t of texts) {
                verify(!t.truncated, "'" + t.text + "' cut off");
                verify(t.mapToItem(root, t.width, 0).x <= right + 0.5, "'" + t.text + "' leaves the card");
            }
            // The help line and the keychain notice lie inside the card.
            for (const item of [section.helpLine, section.keychainNotice]) {
                const bottom = item.mapToItem(card, 0, item.height).y;
                verify(bottom <= card.height + 0.5, item.objectName + " leaves the card");
            }
            if (data.state === "testing")
                tryCompare(TmdbSettings, "state", "verified", 10000);
        }
    }
}
