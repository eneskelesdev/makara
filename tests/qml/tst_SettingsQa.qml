// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import Makara
import MakaraTest

// QA (T-010, US-034, NFR-11, NFR-13): the settings page inside the real shell at the minimum window size (1024 x 640).
// - Back navigation stays in sync with the Router stack: switching sections does not stack pages, one Esc (or Alt+Left)
//   goes back to Home.
// - A language switch retranslates the Library rows (status, buttons, accessible names), an open remove dialog and its
//   Fmt number (TR "1.234", EN "1,234"), Fmt bindings (decimal comma / point) and an open toast; the page, its section,
//   the keyboard focus and the scroll position stay.
// - Nothing in the settings navigation, the General section or the placeholders is cut off in either language.
// - Keyboard: Tab walks the three language rows in order; Space / Enter select.
Item {
    id: root

    width: 1024
    height: 640

    AppShell {
        id: shell

        anchors.fill: parent
        focus: true
    }

    // A Fmt binding written the ADR-008 way (`revision` dependency): it must follow the interface language.
    Text {
        id: fmtProbe

        visible: false
        text: {
            Fmt.revision;
            return Fmt.speed(1.3) + "|" + Fmt.signedSeconds(0.3) + "|" + Fmt.count(1380);
        }
    }

    TestCase {
        id: testCase

        readonly property string uuid: "0A6E2C1D-5B7F-4E3A-9C8D-1F2E3D4C5B6A"
        readonly property var navNames: ["navGeneral", "navLibrary", "navTmdb", "navSubtitles", "navAbout"]

        function page() {
            tryCompare(shell.stack, "busy", false);
            return shell.stack.currentItem;
        }

        function part(name) {
            const item = findChild(page(), name);
            verify(item !== null, name + " not found");
            return item;
        }

        function library() {
            return page().librarySection;
        }

        function rowAt(index) {
            return findChild(library(), "folderRepeater").itemAt(index);
        }

        function addLibraryFolder(itemCount) {
            TestEnv.mount(uuid, TestEnv.path("arsiv"), "ARSIV");
            compare(Folders.addFromUrl("file://" + TestEnv.makeDir("arsiv/Filmler")), "");
            tryVerify(() => rowAt(0) !== null && rowAt(0).height > 0);
            if (itemCount > 0)
                verify(TestEnv.addMediaFiles(rowAt(0).folderId, itemCount));
            return rowAt(0);
        }

        function windowRect(item) {
            const p = item.mapToItem(root, 0, 0);
            return {
                left: p.x,
                right: p.x + item.width,
                top: p.y,
                bottom: p.y + item.height
            };
        }

        name: "SettingsQa"
        when: windowShown

        function init() {
            LanguageManager.setLanguage("en");
            TestEnv.clearLibrary();
            TestEnv.clearVolumes();
            Router.start("");
            Router.openSettings("general");
            page().flickable.contentY = 0;
        }

        function cleanup() {
            shell.toast.close();
        }

        function cleanupTestCase() {
            LanguageManager.setLanguage("system");
            TestEnv.clearLibrary();
            Router.start("");
        }

        // ------------------------------------------------------------------ Router stack / back navigation
        // Section links replace the section in place: the stack stays [Home, Settings], so one Esc goes Home and a
        // second Esc on Home does nothing (no hidden Settings entries left behind).
        function test_escAfterSwitchingSectionsGoesHomeOnce() {
            compare(Router.depth, 2);
            const settings = page();
            for (const name of ["navLibrary", "navTmdb", "navSubtitles", "navAbout", "navGeneral", "navLibrary"]) {
                mouseClick(part(name));
                compare(Router.depth, 2, name + " pushed a page");
                compare(shell.stack.depth, 2, name + ": StackView out of sync with the Router");
                compare(page(), settings);
            }
            compare(settings.section, "library");
            part("navLibrary").forceActiveFocus(Qt.TabFocusReason);
            keyClick(Qt.Key_Escape);
            compare(page().objectName, "homePage");
            compare(Router.depth, 1);
            compare(shell.stack.depth, 1);
            keyClick(Qt.Key_Escape);
            compare(page().objectName, "homePage");
            compare(Router.depth, 1);
        }

        function test_altLeftAfterSwitchingSectionsGoesHome() {
            Router.openSettings("about");
            Router.openSettings("subtitles");
            compare(Router.depth, 2);
            keyClick(Qt.Key_Left, Qt.AltModifier);
            compare(page().objectName, "homePage");
            // Re-opening Settings from Home starts on the requested (default) section, not the last one.
            Router.openSettings("");
            compare(page().section, "general");
        }

        // The top bar's Settings tab while Settings is open: same page object, no push, General section.
        function test_topBarSettingsTabWhileOpen() {
            const settings = page();
            Router.openSettings("library");
            mouseClick(findChild(shell.topBar, "navSettings"));
            compare(page(), settings);
            compare(Router.depth, 2);
            compare(settings.section, "general");
        }

        // A section hidden by a switch does not keep the keyboard focus: Tab from the nav reaches the visible section.
        function test_tabFromNavigationReachesVisibleSectionOnly() {
            Router.openSettings("library");
            const nav = part("navAbout");
            nav.forceActiveFocus(Qt.TabFocusReason);
            keyClick(Qt.Key_Tab);
            const focused = root.Window.activeFocusItem;
            verify(focused === library().addButton, "Tab after the nav should reach the Library add button, got " + (
                       focused ? focused.objectName : "null"));
            Router.openSettings("general");
            nav.forceActiveFocus(Qt.TabFocusReason);
            keyClick(Qt.Key_Tab);
            compare(root.Window.activeFocusItem, part("languageSystem"));
        }

        // ------------------------------------------------------------------ Keyboard on the language rows
        function test_tabWalksLanguageRowsAndSelects() {
            const rows = [part("languageSystem"), part("languageTr"), part("languageEn")];
            rows[0].forceActiveFocus(Qt.TabFocusReason);
            verify(rows[0].visualFocus);
            verify(findChild(rows[0], "focusRing").visible);
            keyClick(Qt.Key_Tab);
            verify(rows[1].activeFocus);
            verify(findChild(rows[1], "focusRing").visible);
            keyClick(Qt.Key_Tab);
            verify(rows[2].activeFocus);
            keyClick(Qt.Key_Backtab);
            verify(rows[1].activeFocus);
            keyClick(Qt.Key_Return);
            compare(LanguageManager.language, "tr");
            verify(rows[1].Accessible.checked);
            verify(!rows[2].Accessible.checked);
            verify(rows[1].activeFocus, "focus lost after selecting with the keyboard");
            rows[0].forceActiveFocus(Qt.TabFocusReason);
            keyClick(Qt.Key_Space);
            compare(LanguageManager.language, "system");
            verify(rows[0].Accessible.checked);
        }

        // ------------------------------------------------------------------ Language switch: what follows
        // Library rows, accessible names and the section stay put across the switch; focus and scroll too.
        function test_switchRetranslatesLibraryRows() {
            Router.openSettings("library");
            const settings = page();
            const row = addLibraryFolder(3);
            const status = findChild(row, "statusText");
            const details = findChild(row, "detailsButton");
            const remove = findChild(row, "removeButton");
            compare(status.text, "Connected");
            compare(details.text, "Details");
            compare(findChild(row, "itemCount").text, "3 items");
            compare(library().addButton.text, "Add library folder");
            compare(findChild(library(), "sectionTitle").text, "Library");
            compare(row.Accessible.name, "Filmler, ARSIV, Connected");

            details.forceActiveFocus(Qt.TabFocusReason);
            const y = settings.flickable.contentY;
            LanguageManager.setLanguage("tr");
            tryCompare(status, "text", "Bağlı", 1000);
            compare(details.text, "Detaylar");
            compare(details.Accessible.name, "Detaylar");
            compare(remove.Accessible.name, "Kaldır");
            compare(findChild(row, "itemCount").text, "3 öğe");
            compare(library().addButton.text, "Kütüphane klasörü ekle");
            compare(findChild(library(), "sectionTitle").text, "Kütüphane");
            compare(row.Accessible.name, "Filmler, ARSIV, Bağlı");
            compare(part("navLibrary").Accessible.name, "Kütüphane");
            compare(findChild(shell.topBar, "navHome").text, "Ana sayfa");
            compare(page(), settings);
            compare(settings.section, "library");
            compare(settings.flickable.contentY, y);
            verify(details.activeFocus, "focus lost on language change");
        }

        // Open remove dialog: title, body with the Fmt count (group separator), note and buttons follow the switch.
        function test_switchRetranslatesOpenDialogWithNumber() {
            Router.openSettings("library");
            const row = addLibraryFolder(1234);
            tryCompare(row, "itemCount", 1234);
            const remove = findChild(row, "removeButton");
            waitForRendering(shell); // the row grows when its count arrives: click once it is laid out
            mouseClick(remove);
            const dialog = library().removeDialog;
            tryCompare(dialog, "opened", true);
            compare(dialog.title, "Remove the “Filmler” folder?");
            const texts = () => {
                const found = [];
                const walk = item => {
                    if (item.text !== undefined && typeof item.text === "string" && item.visible)
                    found.push(item.text);
                    for (const child of item.children)
                    walk(child);
                };
                walk(dialog.contentItem);
                return found.join("\n");
            };
            verify(texts().indexOf("1,234") >= 0, "EN count: " + texts());
            compare(dialog.rejectText, "Cancel");

            LanguageManager.setLanguage("tr");
            tryCompare(dialog, "title", "“Filmler” klasörü kaldırılsın mı?", 1000);
            verify(texts().indexOf("1.234") >= 0, "TR count (group separator): " + texts());
            verify(texts().indexOf("Diskteki dosyalar silinmez.") >= 0, "TR note: " + texts());
            compare(dialog.rejectText, "İptal");
            compare(dialog.acceptText, "Kaldır");
            verify(dialog.opened, "the dialog closed on the language change");
            dialog.close();
            tryCompare(dialog, "visible", false);
        }

        // NFR-13 (e): number formats follow the interface language at run time.
        function test_fmtBindingFollowsLanguage() {
            compare(fmtProbe.text, "1.3x|+0.3 s|1,380");
            LanguageManager.setLanguage("tr");
            tryCompare(fmtProbe, "text", "1,3x|+0,3 sn|1.380", 1000);
            LanguageManager.setLanguage("en");
            tryCompare(fmtProbe, "text", "1.3x|+0.3 s|1,380", 1000);
        }

        // An open toast belongs to "every visible text" (US-034: notifications, error messages). Toast.show() takes a
        // translation ID (T-016), so the open message follows the language change.
        function test_openToastFollowsLanguage() {
            //% "Folder can’t be read"
            shell.toast.show(QT_TRID_NOOP("err_folder_read"), "error");
            verify(shell.toast.open);
            const english = shell.toast.text;
            compare(english, qsTrId("err_folder_read"));
            LanguageManager.setLanguage("tr");
            const turkish = qsTrId("err_folder_read");
            verify(turkish !== english, "test premise: the message has a Turkish translation");
            tryCompare(shell.toast, "text", turkish, 1000);
            compare(findChild(shell.toast, "toastText").text, turkish);
            compare(shell.toast.Accessible.name, turkish);
            shell.toast.close();
        }

        // ------------------------------------------------------------------ 1024 x 640, both languages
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
            compare(root.width, 1024);
            compare(root.height, 640);
            waitForRendering(shell);
            const settings = page();
            verify(settings.flickable.contentWidth <= settings.flickable.width + 0.5, "horizontal overflow");
            verify(!part("settingsHeading").truncated, "settings heading cut off");
            for (const name of navNames) {
                const item = part(name);
                const r = windowRect(item);
                verify(r.left >= 0 && r.right <= root.width, name + " leaves the window");
                // Every text of the link (its label) is shown in full.
                const texts = [];
                const walk = node => {
                    if (node instanceof Text)
                    texts.push(node);
                    for (const child of node.children)
                    walk(child);
                };
                walk(item);
                verify(texts.length > 0);
                for (const t of texts)
                    verify(!t.truncated, name + ": '" + t.text + "' cut off");
            }
            const main = part("settingsMain");
            const mainRect = windowRect(main);
            verify(mainRect.right <= root.width, "section column leaves the window: " + mainRect.right);
            for (const key of ["general", "library", "tmdb", "subtitles", "about"]) {
                Router.openSettings(key);
                waitForRendering(shell);
                const sectionItem = key === "general" ? settings.generalSection : key === "library"
                                                        ? settings.librarySection : part(key + "Section");
                const title = findChild(sectionItem, "sectionTitle");
                verify(!title.truncated, key + " title cut off: " + title.text);
                verify(windowRect(title).right <= root.width);
            }
            Router.openSettings("general");
            waitForRendering(shell);
            for (const name of ["languageSystem", "languageTr", "languageEn"]) {
                const row = part(name);
                const r = windowRect(row);
                verify(r.left >= 0 && r.right <= root.width, name + " leaves the window");
                const label = findChild(row, "radioLabel");
                verify(!label.truncated, name + " label cut off");
                const description = findChild(row, "radioDescription");
                if (description.visible)
                    verify(!description.truncated, name + " description cut off");
                const lr = windowRect(label);
                verify(lr.right <= r.right, name + ": label leaves the row");
            }
            for (const name of ["navHome", "navMovies", "navSeries", "navSettings"]) {
                const tab = findChild(shell.topBar, name);
                verify(windowRect(tab).right <= root.width, name + " leaves the window");
            }
        }
    }
}
