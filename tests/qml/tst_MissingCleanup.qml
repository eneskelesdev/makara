// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import Makara
import MakaraTest

// T-042 (US-030): the "Missing files" card of Settings > Library: hidden without missing files, count, confirmation
// with the focus on Cancel, Cancel changes nothing, "Clear missing files" removes the records.
Item {
    id: root

    width: 1024
    height: 640

    LibrarySection {
        id: section

        width: root.width
    }

    TestCase {
        id: testCase

        readonly property var card: findChild(section, "missingCard")
        readonly property var button: findChild(section, "cleanMissingButton")

        name: "MissingCleanup"
        when: windowShown

        function init() {
            failOnWarning(/ReferenceError|TypeError/);
            LanguageManager.setLanguage("tr");
            TestEnv.clearLibrary();
            const folder = TestEnv.addLibraryFolder("lib/Arsiv");
            verify(TestEnv.addShelfItem(folder, "movie", "Duran", 2000, 5) > 0);
            verify(!card.visible);
            for (const [title, at] of [["Biri", 1], ["Ikisi", 2]]) {
                verify(TestEnv.addShelfItem(folder, "missing", title, 2001, at) > 0);
                TestEnv.setFileMissing(TestEnv.path("lib/Arsiv/missing/" + title + "-" + at + ".mkv"), true);
            }
            TestEnv.refreshLibrary();
            tryCompare(card, "visible", true);
            waitForRendering(section);
        }

        function cleanupTestCase() {
            TestEnv.clearLibrary();
            LanguageManager.setLanguage("en");
        }

        function test_cancelKeepsEverything() {
            compare(Folders.missingCount, 2);
            verify(findChild(section, "missingText").text.includes("bulunamayan 2 öğe"));
            mouseClick(button);
            tryCompare(section.cleanDialog, "opened", true);
            verify(findChild(section.cleanDialog.contentItem, "cleanMissingText").text.startsWith("2 öğenin kaydı"));
            keyClick(Qt.Key_Return); // the focus is on Cancel
            tryCompare(section.cleanDialog, "visible", false);
            compare(Folders.missingCount, 2);
            verify(card.visible);
        }

        function test_clean() {
            mouseClick(button);
            tryCompare(section.cleanDialog, "opened", true);
            section.cleanDialog.accept();
            tryCompare(section.cleanDialog, "visible", false);
            compare(section.errorText, "");
            compare(Folders.missingCount, 0);
            verify(!card.visible);
            compare(findChild(findChild(section, "folderRepeater").itemAt(0), "itemCount").text, qsTrId("item_count",
                                                                                                        1));
        }
    }
}
