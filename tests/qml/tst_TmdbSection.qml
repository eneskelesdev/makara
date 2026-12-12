// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import Makara
import MakaraTest

// T-014 (US-001, ADR-007): Settings > TMDB and Home's "no TMDB key" banner in the real shell at 1024 x 640, on the fake
// service graph (TestAppContext: FakeTmdbServer as TMDB, InMemorySecretStore, empty MAKARA_TMDB_API_KEY):
// banner + "Go to Settings" without a key, "Save and test" (verified / invalid, not saved / no network, saved anyway /
// store failure), the environment-variable state, the keychain notice, keyboard use and accessible names, and that QML
// only ever sees the mask of a stored key.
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
        readonly property string otherKey: "test-key-other-5555"
        readonly property string wrongKey: "wrong-key-test-1234"
        readonly property string envKey: "env-key-test-9876"

        function page() {
            tryCompare(shell.stack, "busy", false);
            return shell.stack.currentItem;
        }

        function tmdb() {
            return page().tmdbSection;
        }

        function openTmdb() {
            Router.openSettings("tmdb");
            const settings = page();
            compare(settings.objectName, "settingsPage");
            compare(settings.section, "tmdb");
            verify(settings.tmdbSection.visible);
            settle();
            return settings.tmdbSection;
        }

        // Stored key ("" = none) and environment value, then wait until the provider has applied them.
        function setKeys(stored, environment) {
            TestEnv.setTmdbKeys(stored, environment);
            const source = stored !== "" ? "settings" : environment !== "" ? "env" : "none";
            tryCompare(TmdbSettings, "keySource", source);
            tryCompare(TmdbSettings, "loaded", true);
            compare(TmdbSettings.state, "idle");
        }

        // Lets pending polish / layout run (waitForRendering would wait up to 5 s when nothing changes on screen).
        function settle() {
            wait(50);
        }

        function typeText(text) {
            for (const c of text)
                keyClick(c);
        }

        function enterKey(section, key) {
            section.keyField.forceActiveFocus(Qt.TabFocusReason);
            section.keyField.selectAll();
            keyClick(Qt.Key_Delete);
            typeText(key);
            compare(section.keyField.text, key);
        }

        function helpText(section) {
            return findChild(section.helpLine, "helpText").text;
        }

        name: "TmdbSection"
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

        function test_removeKeyWithKeyboard() {
            const section = openTmdb();
            const button = section.removeButton;
            const dialog = section.removeDialog;
            verify(button.visible);
            compare(button.Accessible.name, "Remove key");
            section.keyField.forceActiveFocus(Qt.TabFocusReason);
            keyClick(Qt.Key_Tab);
            tryVerify(() => button.activeFocus);
            keyClick(Qt.Key_Return);
            tryVerify(() => dialog.rejectButton.activeFocus);
            keyClick(Qt.Key_Escape);
            tryVerify(() => !dialog.visible);
            verify(TestEnv.storedTmdbKeyIs(validKey));
            keyClick(Qt.Key_Return);
            tryVerify(() => dialog.rejectButton.activeFocus);
            keyClick(Qt.Key_Tab);
            tryVerify(() => dialog.acceptButton.activeFocus);
            keyClick(Qt.Key_Return);
            tryCompare(TmdbSettings, "keySource", "none");
            verify(!TestEnv.hasStoredTmdbKey());
            verify(!button.visible);
            verify(Router.back());
            const home = page();
            tryVerify(() => home.noKeyBanner.visible);
        }

        function test_removeFailureAndEnvironmentFallback() {
            setKeys(validKey, envKey);
            const section = openTmdb();
            TestEnv.setSecretStoreFailing(true);
            mouseClick(section.removeButton);
            tryVerify(() => section.removeDialog.opened);
            mouseClick(section.removeDialog.acceptButton);
            tryCompare(section.helpLine, "kind", "removeFailed");
            compare(helpText(section), "Couldn’t remove the saved key.");
            verify(TestEnv.storedTmdbKeyIs(validKey));
            verify(section.removeButton.visible);
            TestEnv.setSecretStoreFailing(false);
            mouseClick(section.removeButton);
            tryVerify(() => section.removeDialog.opened);
            mouseClick(section.removeDialog.acceptButton);
            tryCompare(section.helpLine, "kind", "env");
            verify(!section.removeButton.visible);
            verify(!TestEnv.hasStoredTmdbKey());
        }

        // ------------------------------------------------------------------ Home banner
        function test_noKeyBannerOpensTmdbSettings() {
            const home = page();
            verify(!home.noKeyBanner.visible, "a stored key: no banner");
            setKeys("", "");
            const banner = home.noKeyBanner;
            tryVerify(() => banner.visible);
            compare(findChild(banner, "bannerText").text, "No TMDB key: posters and details can’t be downloaded.");
            const action = findChild(banner, "bannerAction");
            compare(action.text, "Go to Settings");
            compare(action.Accessible.name, "Go to Settings");
            compare(banner.Accessible.name, findChild(banner, "bannerText").text);
            // Full width, right under the top bar; the page content starts below it.
            settle();
            compare(banner.width, home.width);
            const top = banner.mapToItem(root, 0, 0).y;
            compare(top, Theme.topbarHeight);
            verify(home.contentColumn.mapToItem(root, 0, 0).y >= top + banner.height);
            // The app keeps working: Home's own content is still there and usable.
            verify(findChild(home, "openFileButton").visible);

            // Keyboard: the action is in the Tab chain and opens Settings > TMDB.
            action.forceActiveFocus(Qt.TabFocusReason);
            verify(action.visualFocus);
            keyClick(Qt.Key_Return);
            const settings = page();
            compare(settings.objectName, "settingsPage");
            compare(settings.section, "tmdb");
            verify(settings.tmdbSection.visible);
            compare(Router.depth, 2);
        }

        function test_bannerByMouseAndWithAnEnvironmentKey() {
            setKeys("", "");
            const home = page();
            tryVerify(() => home.noKeyBanner.visible);
            settle();
            mouseClick(findChild(home.noKeyBanner, "bannerAction"));
            compare(page().section, "tmdb");
            Router.goHome();
            setKeys("", envKey);
            verify(!page().noKeyBanner.visible, "an environment key is a key");
        }

        // ------------------------------------------------------------------ Save and test
        function test_validKeyIsVerifiedAndStored() {
            setKeys("", "");
            const section = openTmdb();
            compare(section.keyField.displayText, "");
            compare(section.keyField.placeholderText, "Paste your TMDB API key");
            compare(helpText(section), "The key is stored only on this computer.");
            verify(!section.saveButton.enabled, "nothing to save in an empty field");
            const validBefore = TestEnv.keyBecameValidCount();

            enterKey(section, validKey);
            verify(section.saveButton.enabled);
            keyClick(Qt.Key_Return);
            compare(TmdbSettings.state, "testing");
            verify(section.saveButton.loading);
            compare(helpText(section), "Testing…");
            tryCompare(TmdbSettings, "state", "verified", 10000);
            compare(helpText(section), "Verified");
            compare(findChild(section.helpLine, "helpIcon").name, "circle-check");
            verify(!section.keyField.error);
            // Stored; the field is cleared and shows only the mask.
            verify(TestEnv.storedTmdbKeyIs(validKey));
            compare(section.keyField.text, "");
            compare(TmdbSettings.maskedKey, "••••0000");
            compare(section.keyField.displayText, "••••0000");
            compare(TmdbSettings.keySource, "settings");
            compare(TestEnv.keyBecameValidCount(), validBefore + 1);
            verify(!section.saveButton.loading);

            Router.goHome();
            verify(!page().noKeyBanner.visible);
        }

        function test_saveButtonByMouse() {
            setKeys("", "");
            const section = openTmdb();
            enterKey(section, validKey);
            mouseClick(section.saveButton);
            tryCompare(TmdbSettings, "state", "verified", 10000);
            verify(TestEnv.storedTmdbKeyIs(validKey));
        }

        function test_invalidKeyIsNotStored() {
            TestEnv.setTmdbServerMode("invalidKey");
            const section = openTmdb();
            compare(TmdbSettings.maskedKey, "••••0000");
            const validBefore = TestEnv.keyBecameValidCount();
            enterKey(section, wrongKey);
            keyClick(Qt.Key_Return);
            tryCompare(TmdbSettings, "state", "invalid", 10000);
            compare(helpText(section), "Invalid key. Not saved.");
            compare(findChild(section.helpLine, "helpIcon").name, "circle-x");
            verify(section.keyField.error);
            // The previous key stays; the typed text stays for correction.
            verify(TestEnv.storedTmdbKeyIs(validKey));
            compare(TmdbSettings.maskedKey, "••••0000");
            compare(TmdbSettings.keySource, "settings");
            compare(section.keyField.text, wrongKey);
            compare(TestEnv.keyBecameValidCount(), validBefore);
            // Editing the field clears the error.
            keyClick(Qt.Key_Backspace);
            compare(TmdbSettings.state, "idle");
            verify(!section.keyField.error);
        }

        function test_withoutNetworkTheKeyIsSavedAnyway() {
            setKeys("", "");
            verify(TestEnv.setTmdbOnline(false));
            const section = openTmdb();
            const validBefore = TestEnv.keyBecameValidCount();
            enterKey(section, otherKey);
            keyClick(Qt.Key_Return);
            tryCompare(TmdbSettings, "state", "offline", 10000);
            compare(helpText(section), "Couldn’t verify, no network. The key was saved anyway.");
            compare(findChild(section.helpLine, "helpIcon").name, "triangle-alert");
            verify(TestEnv.storedTmdbKeyIs(otherKey));
            compare(TmdbSettings.keySource, "settings");
            compare(TmdbSettings.maskedKey, "••••5555");
            compare(section.keyField.text, "");
            compare(TestEnv.keyBecameValidCount(), validBefore);
        }

        function test_storeFailureKeepsThePreviousKey() {
            TestEnv.setSecretStoreFailing(true);
            const section = openTmdb();
            enterKey(section, otherKey);
            keyClick(Qt.Key_Return);
            tryCompare(TmdbSettings, "state", "failed", 10000);
            compare(helpText(section), "Couldn’t save the key.");
            verify(TestEnv.storedTmdbKeyIs(validKey));
            compare(TmdbSettings.maskedKey, "••••0000");
        }

        // ------------------------------------------------------------------ Environment variable, keychain notice
        function test_environmentKeyIsShown() {
            setKeys("", envKey);
            const section = openTmdb();
            compare(TmdbSettings.keySource, "env");
            compare(helpText(section), "Read from environment variable (MAKARA_TMDB_API_KEY)");
            compare(findChild(section.helpLine, "helpIcon").name, "circle-check");
            compare(section.keyField.placeholderText, "Empty: environment variable in use");
            compare(section.keyField.displayText, "", "the environment key is never shown");
            // A saved key wins over the environment.
            enterKey(section, validKey);
            keyClick(Qt.Key_Return);
            tryCompare(TmdbSettings, "state", "verified", 10000);
            compare(TmdbSettings.keySource, "settings");
        }

        function test_settingsKeyWinsOverEnvironment() {
            setKeys(validKey, envKey);
            const section = openTmdb();
            compare(TmdbSettings.keySource, "settings");
            compare(helpText(section), "The key is stored only on this computer.");
            compare(section.keyField.displayText, "••••0000");
        }

        function test_keychainNotice() {
            const section = openTmdb();
            verify(!section.keychainNotice.visible);
            TestEnv.setKeychainAvailable(false);
            verify(!TmdbSettings.keychainAvailable);
            verify(section.keychainNotice.visible);
            compare(section.keychainNotice.Accessible.name,
                    "The keyring is unavailable; credentials are kept in a file only you can read.");
            LanguageManager.setLanguage("tr");
            compare(section.keychainNotice.Accessible.name,
                    "Anahtar zinciri kullanılamıyor; bilgiler yalnızca sizin okuyabileceğiniz bir dosyada saklanıyor.");
            TestEnv.setKeychainAvailable(true);
            verify(!section.keychainNotice.visible);
        }

        // ------------------------------------------------------------------ QML sees no key
        function test_qmlSeesOnlyTheMask() {
            setKeys(validKey, envKey);
            const values = [TmdbSettings.keySource, TmdbSettings.maskedKey, TmdbSettings.state,
                            TmdbSettings.environmentVariable];
            for (const value of values) {
                verify(String(value).indexOf(validKey) < 0, value);
                verify(String(value).indexOf(envKey) < 0, value);
            }
            const section = openTmdb();
            compare(section.keyField.text, "");
        }

        // ------------------------------------------------------------------ Keyboard, accessibility, languages
        function test_keyboardAndAccessibleNames() {
            const section = openTmdb();
            compare(section.Accessible.name, "TMDB");
            compare(section.keyField.Accessible.name, "API key");
            compare(section.keyField.Accessible.description, helpText(section));
            compare(section.saveButton.Accessible.name, "Save and test");
            compare(section.helpLine.Accessible.name, helpText(section));
            // Tab: field -> button (once there is something to save).
            section.keyField.forceActiveFocus(Qt.TabFocusReason);
            typeText("x");
            keyClick(Qt.Key_Tab);
            compare(root.Window.activeFocusItem, section.saveButton);
            verify(section.saveButton.visualFocus);
            // Esc in the field leaves it; a second Esc goes back Home.
            section.keyField.forceActiveFocus(Qt.TabFocusReason);
            keyClick(Qt.Key_Escape);
            verify(!section.keyField.activeFocus);
            compare(page().objectName, "settingsPage");
            keyClick(Qt.Key_Escape);
            compare(page().objectName, "homePage");
        }

        function test_turkishTexts() {
            setKeys("", "");
            LanguageManager.setLanguage("tr");
            const section = openTmdb();
            compare(findChild(section, "sectionTitle").text, "TMDB");
            compare(section.keyField.placeholderText, "TMDB API anahtarını yapıştır");
            compare(section.saveButton.text, "Kaydet ve test et");
            compare(helpText(section), "Anahtar yalnızca bu bilgisayarda saklanır.");
            enterKey(section, validKey);
            keyClick(Qt.Key_Return);
            tryCompare(TmdbSettings, "state", "verified", 10000);
            compare(helpText(section), "Doğrulandı");
            setKeys("", envKey);
            compare(helpText(section), "Ortam değişkeninden okunuyor (MAKARA_TMDB_API_KEY)");
            Router.goHome();
            setKeys("", "");
            compare(findChild(page().noKeyBanner, "bannerAction").text, "Ayarlara git");
        }

        function test_nothingCutOffAtMinimumSize_data() {
            return [
                        {
                            tag: "en",
                            language: "en"
                        },
                        {
                            tag: "tr",
                            language: "tr"
                        }
                    ];
        }

        function test_nothingCutOffAtMinimumSize(data) {
            LanguageManager.setLanguage(data.language);
            setKeys("", "");
            TestEnv.setKeychainAvailable(false);
            const section = openTmdb();
            const right = root.width;
            for (const item of [section.keyField, section.saveButton, section.helpLine, section.keychainNotice])
                verify(item.mapToItem(root, item.width, 0).x <= right + 0.5, item.objectName + " leaves the window");
            const texts = [];
            const walk = node => {
                if (node instanceof Text && node.visible)
                texts.push(node);
                for (const child of node.children)
                walk(child);
            };
            walk(section);
            verify(texts.length > 0);
            for (const t of texts)
                verify(!t.truncated, "'" + t.text + "' cut off");
            Router.goHome();
            const banner = page().noKeyBanner;
            tryVerify(() => banner.visible);
            settle();
            verify(!findChild(banner, "bannerText").truncated);
            const action = findChild(banner, "bannerAction");
            verify(action.mapToItem(root, action.width, 0).x <= right + 0.5);
        }
    }
}
