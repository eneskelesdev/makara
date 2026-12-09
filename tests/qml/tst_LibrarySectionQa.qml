// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import Makara
import MakaraTest

// QA (T-009): Settings > Library inside the real shell at the minimum window size (1024 x 640): keyboard access (Tab
// reaches every row's buttons, the focused button is scrolled into view, Space / Enter work, the remove dialog
// starts on Cancel and gives the focus back), accessible names, long name / disk label / path (elide + tool tip, path
// wrapped in full, nothing leaves the row), Turkish and English texts of every state, badge, note and error.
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

        readonly property string uuid: "7C1E4B2A-93F0-4D6E-B8A1-2F5C90D13E77"

        function fileUrl(path) {
            return "file://" + path;
        }

        function page() {
            tryCompare(shell.stack, "busy", false);
            return shell.stack.currentItem;
        }

        function section() {
            return page().librarySection;
        }

        function repeater() {
            return findChild(section(), "folderRepeater");
        }

        function rowAt(index) {
            return repeater().itemAt(index);
        }

        function part(row, name) {
            return findChild(row, name);
        }

        function addOk(path) {
            compare(Folders.addFromUrl(fileUrl(path)), "");
        }

        function settle() {
            tryVerify(() => {
                          for (let i = 0; i < repeater().count; ++i) {
                              if (rowAt(i).height < Theme.listRowIconSize)
                              return false;
                          }
                          return true;
                      });
            waitForRendering(shell);
        }

        function rectIn(item, target) {
            const p = item.mapToItem(target, 0, 0);
            return {
                left: p.x,
                right: p.x + item.width,
                top: p.y,
                bottom: p.y + item.height
            };
        }

        name: "LibrarySectionQa"
        when: windowShown

        function init() {
            LanguageManager.setLanguage("en");
            TestEnv.clearLibrary();
            TestEnv.clearVolumes();
            Router.start("");
            Router.openSettings("library");
            tryCompare(shell.stack, "busy", false);
            section().errorText = "";
            section().expandedFolderId = -1;
        }

        function cleanupTestCase() {
            LanguageManager.setLanguage("en");
            TestEnv.clearLibrary();
            Router.start("");
        }

        // NFR-11: Tab from the add button reaches the details and remove buttons of every row, in order; every stop
        // shows its focus ring, has an accessible name and is scrolled into the visible part of the page.
        function test_tabReachesEveryRowAndScrollsIntoView() {
            TestEnv.mount(uuid, TestEnv.path("arsiv"), "ARSIV");
            for (const name of ["A", "B", "C", "D", "E", "F"])
                addOk(TestEnv.makeDir("arsiv/" + name));
            settle();
            const flick = page().flickable;
            verify(flick.contentHeight > flick.height, "six rows should not fit at 640 px (test premise)");

            section().addButton.forceActiveFocus(Qt.TabFocusReason);
            const expected = [];
            for (let i = 0; i < 6; ++i)
                expected.push(part(rowAt(i), "detailsButton"), part(rowAt(i), "removeButton"));
            const hidden = [];
            for (let i = 0; i < expected.length; ++i) {
                const item = expected[i];
                keyClick(Qt.Key_Tab);
                const focused = root.Window.activeFocusItem;
                compare(focused, item, "Tab order: stop " + i + " should be " + item.objectName + " of row " + Math.floor(
                            i / 2));
                verify(focused.Accessible.name !== "", "no accessible name");
                const ring = findChild(focused, "focusRing");
                verify(ring && ring.visible, "focus ring not shown");
                waitForRendering(shell);
                const r = rectIn(focused, flick);
                if (r.top < Theme.topbarHeight || r.bottom > flick.height)
                    hidden.push("row " + Math.floor(i / 2) + " " + focused.objectName + " y " + r.top + ".."
                                + r.bottom);
            }
            // The page must follow the keyboard focus (viewport below the top bar: topbarHeight .. flick.height).
            compare(hidden.length, 0, "focused buttons outside the visible page: " + hidden.join("; "));
        }

        // Fix round 1 (AppPage scrolls to the focus): Shift+Tab back from the last row scrolls up step by step and the
        // add button ends up visible again.
        function test_shiftTabScrollsBackUp() {
            TestEnv.mount(uuid, TestEnv.path("arsiv"), "ARSIV");
            for (const name of ["A", "B", "C", "D", "E", "F"])
                addOk(TestEnv.makeDir("arsiv/" + name));
            settle();
            const flick = page().flickable;
            part(rowAt(5), "removeButton").forceActiveFocus(Qt.TabFocusReason);
            waitForRendering(shell);
            verify(flick.contentY > 0, "focusing the last row did not scroll down");
            const hidden = [];
            let previousY = flick.contentY;
            for (let i = 0; i < 12; ++i) {
                keyClick(Qt.Key_Backtab);
                waitForRendering(shell);
                const focused = root.Window.activeFocusItem;
                verify(flick.contentY <= previousY, "Shift+Tab scrolled down");
                previousY = flick.contentY;
                const r = rectIn(focused, flick);
                if (r.top < Theme.topbarHeight || r.bottom > flick.height)
                    hidden.push((focused.objectName || String(focused)) + " y " + r.top + ".." + r.bottom);
            }
            compare(root.Window.activeFocusItem, section().addButton);
            compare(hidden.length, 0, "focused items outside the visible page: " + hidden.join("; "));
        }

        // Focus on an item that is already fully visible does not move the page; a mouse click on a partly visible
        // button does not jump the page (buttons take focus from Tab only).
        function test_noJumpWhenAlreadyVisibleOrClicked() {
            TestEnv.mount(uuid, TestEnv.path("arsiv"), "ARSIV");
            for (const name of ["A", "B", "C", "D", "E", "F"])
                addOk(TestEnv.makeDir("arsiv/" + name));
            settle();
            const flick = page().flickable;
            flick.contentY = 100;
            waitForRendering(shell);
            const visibleButton = part(rowAt(1), "detailsButton");
            const r = rectIn(visibleButton, flick);
            verify(r.top >= Theme.topbarHeight + Theme.space4 && r.bottom <= flick.height - Theme.space4,
                   "test premise: row 1 visible");
            visibleButton.forceActiveFocus(Qt.TabFocusReason);
            waitForRendering(shell);
            compare(flick.contentY, 100, "focusing a visible item moved the page");

            // Scroll so that row 4's details button is cut by the bottom edge of the page, then click its visible half.
            shell.forceActiveFocus();
            flick.contentY = 0;
            waitForRendering(shell);
            const target = part(rowAt(4), "detailsButton");
            const atZero = rectIn(target, flick);
            const cut = Math.max(0, atZero.top + target.height / 2 - flick.height);
            flick.contentY = cut;
            waitForRendering(shell);
            const q = rectIn(target, flick);
            verify(q.top < flick.height && q.bottom > flick.height, "test premise: button partly visible");
            mouseClick(target, target.width / 2, 2);
            waitForRendering(shell);
            compare(flick.contentY, cut, "a mouse click scrolled the page");
            verify(part(rowAt(4), "folderDetails").visible, "the click did not reach the button");
        }

        // Focus inside an open dialog (overlay, not page content) does not scroll the page; closing the dialog gives
        // the focus back to the remove button, which is then visible.
        function test_dialogFocusDoesNotScrollPage() {
            TestEnv.mount(uuid, TestEnv.path("arsiv"), "ARSIV");
            for (const name of ["A", "B", "C", "D", "E", "F"])
                addOk(TestEnv.makeDir("arsiv/" + name));
            settle();
            const flick = page().flickable;
            const remove = part(rowAt(5), "removeButton");
            remove.forceActiveFocus(Qt.TabFocusReason);
            waitForRendering(shell);
            const scrolled = flick.contentY;
            keyClick(Qt.Key_Return);
            const dialog = section().removeDialog;
            tryCompare(dialog, "opened", true);
            tryVerify(() => dialog.rejectButton.activeFocus);
            keyClick(Qt.Key_Tab);
            keyClick(Qt.Key_Tab);
            compare(flick.contentY, scrolled, "focus moves in the dialog scrolled the page");
            keyClick(Qt.Key_Escape);
            tryCompare(dialog, "visible", false);
            tryVerify(() => remove.activeFocus);
            compare(flick.contentY, scrolled);
            const r = rectIn(remove, flick);
            verify(r.top >= Theme.topbarHeight && r.bottom <= flick.height);
        }

        // Space toggles the details; Enter on remove opens the dialog with Cancel focused; Esc closes it, nothing is
        // removed and the focus is back on the remove button.
        function test_keyboardActivatesDetailsAndRemove() {
            TestEnv.mount(uuid, TestEnv.path("arsiv"), "ARSIV");
            addOk(TestEnv.makeDir("arsiv/Filmler"));
            settle();
            const row = rowAt(0);
            const details = part(row, "detailsButton");
            details.forceActiveFocus(Qt.TabFocusReason);
            keyClick(Qt.Key_Space);
            verify(part(row, "folderDetails").visible);
            compare(details.Accessible.checked, true);
            keyClick(Qt.Key_Space);
            verify(!part(row, "folderDetails").visible);

            const remove = part(row, "removeButton");
            remove.forceActiveFocus(Qt.TabFocusReason);
            keyClick(Qt.Key_Return);
            const dialog = section().removeDialog;
            tryCompare(dialog, "opened", true);
            tryVerify(() => dialog.rejectButton.activeFocus, 5000, "focus not on Cancel");
            keyClick(Qt.Key_Escape);
            tryCompare(dialog, "visible", false);
            compare(repeater().count, 1);
            tryVerify(() => remove.activeFocus, 5000, "focus not returned to the remove button");
            // Esc in the dialog did not navigate away from Settings.
            compare(page().objectName, "settingsPage");

            // Tab inside the dialog stays in the dialog; Enter on the confirm button removes.
            keyClick(Qt.Key_Return);
            tryCompare(dialog, "opened", true);
            tryVerify(() => dialog.rejectButton.activeFocus);
            keyClick(Qt.Key_Tab);
            verify(dialog.acceptButton.activeFocus, "Tab does not reach the remove button of the dialog");
            keyClick(Qt.Key_Return);
            tryCompare(dialog, "visible", false);
            compare(repeater().count, 0);
        }

        // Every interactive item of the section has an accessible name and role; the rows announce name, disk, state.
        function test_accessibleNames() {
            TestEnv.mount(uuid, TestEnv.path("arsiv"), "ARSIV");
            addOk(TestEnv.makeDir("arsiv/Filmler"));
            verify(TestEnv.unmount(TestEnv.path("arsiv")));
            settle();
            const s = section();
            compare(s.addButton.Accessible.name, qsTrId("add_folder"));
            const row = rowAt(0);
            compare(row.Accessible.role, Accessible.ListItem);
            compare(row.Accessible.name, "Filmler, ARSIV, " + qsTrId("st_offline"));
            compare(part(row, "detailsButton").Accessible.name, qsTrId("details"));
            compare(part(row, "removeButton").Accessible.name, qsTrId("remove"));
            s.addFolderUrl(fileUrl(TestEnv.path("yok")));
            const error = findChild(s, "addError");
            compare(error.Accessible.role, Accessible.AlertMessage);
            compare(error.Accessible.name, qsTrId("err_folder_read"));
        }

        // 1024 x 640: a long folder name and disk label elide (tool tip with the full text on hover); the long path
        // wraps and shows in full; the row's buttons stay inside the row and the window.
        function test_longTextsAtMinimumSize() {
            const longLabel = "EXTERNAL-BACKUP-DISK-WITH-A-VERY-LONG-LABEL-NAME-2026-ARCHIVE-COPY-NUMBER-TWO-AND-MORE";
            const longName = "A very long folder name that keeps going well past the width of the settings list at "
                  + "the minimum window size of Makara";
            TestEnv.mount(uuid, TestEnv.path("arsiv"), longLabel);
            const dir = TestEnv.makeDir("arsiv/Çok Uzun Bir Alt Klasör Adı/İkinci Seviye Klasör/Üçüncü Seviye/"
                                        + longName);
            addOk(dir);
            settle();
            const row = rowAt(0);
            const nameText = part(row, "folderName");
            const diskText = part(row, "diskName");
            const pathText = part(row, "folderPath");
            const removeButton = part(row, "removeButton");

            verify(nameText.truncated, "long folder name not elided");
            compare(nameText.elide, Text.ElideRight);
            compare(pathText.text, dir);
            verify(!pathText.truncated, "the path must be shown in full");
            verify(pathText.lineCount >= 2, "the long path should wrap");
            for (const item of [nameText, diskText, pathText, removeButton]) {
                const r = rectIn(item, row);
                verify(r.left >= 0 && r.right <= row.width + 0.5, item.objectName + " leaves the row (" + r.right
                       + " > " + row.width + ")");
                const w = rectIn(item, shell);
                verify(w.right <= shell.width, item.objectName + " leaves the window");
            }
            // Name and buttons do not overlap.
            verify(rectIn(nameText, row).right <= rectIn(part(row, "detailsButton"), row).left,
                   "folder name runs under the buttons");

            // Hover over the elided name: tool tip with the full name.
            mouseMove(nameText, 5, nameText.height / 2);
            tryVerify(() => {
                          const tip = findTip(nameText);
                          return tip !== null && tip.visible && tip.text === longName;
                      }, 3000, "no tool tip with the full folder name");
            mouseMove(shell, 1, shell.height - 1);
        }

        // AppText shows its tool tip through a Loader child once hovered while truncated.
        function findTip(text) {
            for (let i = 0; i < text.children.length; ++i) {
                const loader = text.children[i];
                if (loader.sourceComponent === undefined || !loader.item)
                    continue;
                for (let j = 0; j < loader.item.data.length; ++j) {
                    const d = loader.item.data[j];
                    if (d && d.delay !== undefined && d.text !== undefined)
                        return d;
                }
            }
            return null;
        }

        function test_texts_data() {
            return [
                        {
                            tag: "tr",
                            language: "tr",
                            online: "Bağlı",
                            offline: "Bağlı değil",
                            missing: "Klasör diskte bulunamadı",
                            dup: "Disk kimliği çakışıyor",
                            byPath: "Yolla tanınıyor",
                            moved: "Disk yeni yola bağlandı (önceki: %1)",
                            errDup: "Bu klasör zaten kütüphanede",
                            errRead: "Klasör okunamıyor",
                            add: "Kütüphane klasörü ekle",
                            never: "Henüz taranmadı",
                            uuidLabel: "Disk kimliği (UUID)"
                        },
                        {
                            tag: "en",
                            language: "en",
                            online: "Connected",
                            offline: "Not connected",
                            missing: "Folder not found on disk",
                            dup: "Disk ID conflict",
                            byPath: "Identified by path",
                            moved: "Disk mounted at a new path (was: %1)",
                            errDup: "This folder is already in the library",
                            errRead: "Folder can’t be read",
                            add: "Add library folder",
                            never: "Not scanned yet",
                            uuidLabel: "Disk ID (UUID)"
                        }
                    ];
        }

        // Every state, the badge, the moved note, the errors and the details in Turkish and English (literal texts,
        // not just "some translation"); switching the language retranslates the visible rows.
        function test_texts(data) {
            LanguageManager.setLanguage(data.language);
            const s = section();
            compare(s.addButton.text, data.add);

            TestEnv.mount(uuid, TestEnv.path("arsiv"), "ARSIV");
            const dir = TestEnv.makeDir("arsiv/Filmler");
            const gone = TestEnv.makeDir("arsiv/Diziler");
            addOk(dir);
            addOk(gone);
            addOk(TestEnv.makeDir("paylasim/Belgeseller"));
            settle();
            compare(part(rowAt(0), "statusText").text, data.online);
            verify(part(rowAt(2), "byPathBadge").visible);
            compare(part(rowAt(2), "byPathBadge").text, data.byPath);

            s.addFolderUrl(fileUrl(dir));
            compare(findChild(s, "addErrorText").text, data.errDup);
            s.addFolderUrl(fileUrl(TestEnv.path("yok")));
            compare(findChild(s, "addErrorText").text, data.errRead);

            verify(TestEnv.unmount(TestEnv.path("arsiv")));
            compare(part(rowAt(0), "statusText").text, data.offline);
            TestEnv.mount(uuid, TestEnv.path("arsiv2"), "ARSIV");
            TestEnv.makeDir("arsiv2/Filmler");
            // arsiv2/Diziler does not exist: that folder is missing on the (connected) disk.
            TestEnv.mount("FFFF-0000", TestEnv.path("bos"), "BOS");
            compare(part(rowAt(0), "statusText").text, data.online);
            compare(part(rowAt(0), "movedNote").text, data.moved.replace("%1", dir));
            compare(part(rowAt(1), "statusText").text, data.missing);
            TestEnv.mount(uuid.toLowerCase(), TestEnv.path("klon"), "ARSIV");
            compare(part(rowAt(0), "statusText").text, data.dup);

            part(rowAt(2), "detailsButton").clicked();
            compare(part(rowAt(2), "detailLastScan").value, data.never);
            compare(part(rowAt(0), "detailUuid").label, data.uuidLabel);

            // Switch to the other language: the rows follow.
            const other = data.language === "tr" ? "en" : "tr";
            LanguageManager.setLanguage(other);
            verify(part(rowAt(0), "statusText").text !== data.dup, "state text not retranslated");
            compare(part(rowAt(0), "statusText").text, qsTrId("st_dup"));
            compare(part(rowAt(2), "byPathBadge").text, qsTrId("by_path"));
        }
    }
}
