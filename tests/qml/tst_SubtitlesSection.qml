// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import Makara
import MakaraTest

// T-038 (US-013, US-026): Settings > Subtitles in the real shell at 1024 x 640 with a fake OpenSubtitles server: the
// account form (save and test, refused details, stored details, removal), the language order with mouse and keyboard.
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

        property var section: null

        function page() {
            tryCompare(shell.stack, "busy", false);
            return shell.stack.currentItem;
        }

        function order() {
            return SubtitleSettings.languages.join(",");
        }

        function rowNames() {
            const names = [];
            for (let i = 0; i < section.languageRows.count; ++i)
                names.push(findChild(section.languageRows.itemAt(i), "languageName").text);
            return names.join(",");
        }

        function setAccount(key, user, password) {
            TestEnv.setOpenSubtitlesAccount(key, user, password);
            tryCompare(SubtitleSettings, "hasAccount", key !== "");
            compare(SubtitleSettings.state, "idle");
        }

        function enter(field, text) {
            field.forceActiveFocus(Qt.TabFocusReason);
            for (const c of text)
                keyClick(c);
            compare(field.text, text);
        }

        function enterAccount() {
            enter(section.keyField, "test-key-0000");
            enter(section.usernameField, "arsivci");
            enter(section.passwordField, "secret-word");
        }

        function showEnd() {
            const flickable = page().flickable;
            flickable.contentY = flickable.contentHeight - flickable.height;
            wait(50);
        }

        function helpText() {
            return findChild(section.helpLine, "helpText").text;
        }

        name: "SubtitlesSection"
        when: windowShown

        function init() {
            LanguageManager.setLanguage("en");
            verify(TestEnv.setOpenSubtitlesMode("normal"));
            setAccount("", "", "");
            SubtitleSettings.addLanguage("tr");
            SubtitleSettings.moveLanguage(SubtitleSettings.languages.indexOf("tr"), 0);
            while (SubtitleSettings.languages.length > 1)
                SubtitleSettings.removeLanguage(1);
            SubtitleSettings.addLanguage("en");
            compare(order(), "tr,en");
            Router.openSettings("subtitles");
            section = page().subtitlesSection;
            verify(section.visible);
            page().flickable.contentY = 0;
            wait(50);
        }

        function cleanupTestCase() {
            LanguageManager.setLanguage("system");
            setAccount("", "", "");
        }

        function test_saveAndTest() {
            verify(!section.saveButton.enabled);
            verify(!section.removeButton.visible);
            verify(!section.helpLine.visible);
            enterAccount();
            compare(section.passwordField.echoMode, TextInput.Password);
            verify(section.passwordField.displayText.indexOf("secret") < 0);
            showEnd();
            verify(section.saveButton.enabled);
            mouseClick(section.saveButton);
            compare(helpText(), "Testing…");
            verify(section.saveButton.loading);
            tryCompare(SubtitleSettings, "state", "signedIn", 10000);
            compare(helpText(), "Signed in · Left today: 17");
            compare(TestEnv.storedOpenSubtitlesAccount(), "test-key-0000|arsivci|secret-word");
            // The fields are empty again and show what is stored.
            for (const field of [section.keyField, section.usernameField, section.passwordField])
                compare(field.text, "");
            section.saveButton.forceActiveFocus();
            compare(findChild(section.keyField, "placeholder").text, "••••0000");
            compare(findChild(section.usernameField, "placeholder").text, "arsivci");
            compare(findChild(section.passwordField, "placeholder").text, "••••••••");
            verify(section.removeButton.visible);
            LanguageManager.setLanguage("tr");
            compare(helpText(), "Giriş başarılı · Bugün kalan: 17");
        }

        function test_refused_data() {
            return [
                        {
                            tag: "badCredentials",
                            state: "badCredentials",
                            text: "Wrong username or password. Details were not saved."
                        },
                        {
                            tag: "badApiKey",
                            state: "badKey",
                            text: "Invalid API key. Details were not saved."
                        },
                        {
                            tag: "offline",
                            state: "offline",
                            text: "Couldn’t connect to OpenSubtitles. Details were not saved."
                        }
                    ];
        }

        function test_refused(data) {
            verify(TestEnv.setOpenSubtitlesMode(data.tag));
            enterAccount();
            keyClick(Qt.Key_Return); // in the last field
            tryCompare(SubtitleSettings, "state", data.state, 10000);
            compare(helpText(), data.text);
            compare(section.keyField.error, data.state === "badKey");
            compare(section.usernameField.error, data.state === "badCredentials");
            compare(section.passwordField.error, data.state === "badCredentials");
            compare(TestEnv.storedOpenSubtitlesAccount(), "||");
            compare(section.usernameField.text, "arsivci");
            // Editing takes the message away, leaving the section the typed details.
            keyClick("x");
            verify(!section.helpLine.visible);
            Router.openSettings("general");
            Router.openSettings("subtitles");
            compare(section.passwordField.text, "");
        }

        function test_removeAccount() {
            setAccount("test-key-0000", "arsivci", "secret-word");
            showEnd();
            mouseClick(section.removeButton);
            tryVerify(() => section.removeDialog.opened);
            mouseClick(section.removeDialog.rejectButton);
            tryVerify(() => !section.removeDialog.visible);
            compare(TestEnv.storedOpenSubtitlesAccount(), "test-key-0000|arsivci|secret-word");
            mouseClick(section.removeButton);
            tryVerify(() => section.removeDialog.opened);
            mouseClick(section.removeDialog.acceptButton);
            tryCompare(SubtitleSettings, "hasAccount", false);
            compare(TestEnv.storedOpenSubtitlesAccount(), "||");
            verify(!section.removeButton.visible);
            verify(!section.saveButton.enabled);
        }

        function test_languageOrderWithMouse() {
            compare(rowNames(), "Turkish,English");
            const first = section.languageRows.itemAt(0);
            verify(!first.upButton.enabled);
            verify(first.downButton.enabled);
            verify(!section.languageRows.itemAt(1).downButton.enabled);
            compare(first.downButton.Accessible.name, "Turkish: Move down");
            mouseClick(first.downButton);
            compare(order(), "en,tr");
            compare(rowNames(), "English,Turkish");
            LanguageManager.setLanguage("tr");
            compare(order(), "en,tr");
            compare(rowNames(), "İngilizce,Türkçe");
            mouseClick(section.languageRows.itemAt(0).removeButton);
            compare(order(), "tr");
            verify(!section.languageRows.itemAt(0).removeButton.enabled);
        }

        // The menu holds more languages than the window has room for.
        function test_addLanguage() {
            mouseClick(section.addButton);
            const menu = section.languageMenu;
            tryVerify(() => menu.opened);
            compare(menu.count, menu.actions.length);
            verify(menu.count > 25);
            compare(menu.itemAt(0).text, "Arabic");
            compare(menu.height, Theme.langMenuMaxHeight);
            for (let i = 0; i < menu.count; ++i)
                keyClick(Qt.Key_Down);
            compare(menu.currentIndex, menu.count - 1);
            const last = menu.itemAt(menu.count - 1);
            compare(last.text, "Vietnamese");
            const list = menu.contentItem;
            tryVerify(() => last.mapToItem(list, 0, last.height).y <= list.height);
            keyClick(Qt.Key_Return);
            tryVerify(() => !menu.visible);
            compare(order(), "tr,en,vi");
            compare(rowNames(), "Turkish,English,Vietnamese");
        }

        function test_languageOrderWithKeyboard() {
            SubtitleSettings.addLanguage("de");
            section.languageRows.itemAt(2).upButton.forceActiveFocus(Qt.TabFocusReason);
            keyClick(Qt.Key_Return);
            compare(order(), "tr,de,en");
            verify(section.languageRows.itemAt(1).upButton.visualFocus);
            keyClick(Qt.Key_Space);
            compare(order(), "de,tr,en");
            // At the top only "Move down" still works.
            verify(section.languageRows.itemAt(0).downButton.visualFocus);
            section.languageRows.itemAt(2).removeButton.forceActiveFocus(Qt.TabFocusReason);
            keyClick(Qt.Key_Return);
            compare(order(), "de,tr");
            verify(section.languageRows.itemAt(1).removeButton.visualFocus);
            keyClick(Qt.Key_Return);
            compare(order(), "de");
            verify(section.addButton.visualFocus);
        }
    }
}
