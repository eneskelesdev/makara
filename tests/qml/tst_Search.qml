// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import Makara
import MakaraTest

// T-041 (US-029): the search field of the top bar in the shell. Ctrl+F, results from 2 characters on while the field
// keeps the keyboard, Down to the posters, a result and back, Esc and an emptied field return to the page before, no
// tab selected, "No results for ...", the field's compact and wide look.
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

        readonly property var field: shell.topBar.searchField

        function current() {
            tryCompare(shell.stack, "busy", false);
            return shell.stack.currentItem;
        }

        function type(text) {
            for (const c of text)
                keyClick(c);
        }

        function openSearch(text) {
            keyClick(Qt.Key_F, Qt.ControlModifier);
            verify(field.activeFocus);
            type(text);
            const page = current();
            compare(page.objectName, "browsePage");
            compare(page.mode, "search");
            return page;
        }

        name: "Search"
        when: windowShown

        function init() {
            failOnWarning(/ReferenceError|TypeError/);
            LanguageManager.setLanguage("tr");
            root.width = 1024;
            TestEnv.clearLibrary();
            const folder = TestEnv.addLibraryFolder("lib/Arsiv");
            verify(TestEnv.addShelfItem(folder, "movie", "Kuzey Işığı", 2019, 10) > 0);
            verify(TestEnv.addShelfItem(folder, "movie", "Işık", 2001, 11) > 0);
            verify(TestEnv.addShelfItem(folder, "series", "Işıklar", 2010, 12) > 0);
            TestEnv.refreshLibrary();
            Router.start("");
            current();
        }

        function cleanupTestCase() {
            TestEnv.clearLibrary();
            TestEnv.refreshLibrary();
            LanguageManager.setLanguage("en");
            Router.start("");
        }

        function test_typeAndEscape() {
            verify(Router.openBrowse("movies"));
            tryCompare(current(), "count", 2);
            keyClick(Qt.Key_F, Qt.ControlModifier);
            verify(field.activeFocus);
            type("i");
            compare(current().mode, "movies");
            type("sik");
            const page = current();
            compare(page.mode, "search");
            verify(field.activeFocus, "typing lost the focus");
            compare(field.text, "isik");
            tryCompare(page, "count", 2);
            compare(page.title, "“isik” için sonuçlar");
            compare(findChild(page, "countText").text, "2 başlık");
            verify(!page.sortMenu.visible);
            compare(Router.activeTab, "");
            keyClick(Qt.Key_Escape);
            compare(current().mode, "movies");
            compare(field.text, "");
            verify(!field.activeFocus);
            compare(Router.activeTab, "movies");
        }

        function test_resultAndBack() {
            const page = openSearch("isi");
            tryCompare(page, "count", 3);
            keyClick(Qt.Key_Down);
            verify(page.grid.activeFocus);
            compare(page.grid.currentIndex, 0);
            keyClick(Qt.Key_Return);
            compare(current().objectName, "moviePage");
            compare(field.text, "isi");
            keyClick(Qt.Key_Escape);
            compare(current(), page);
            compare(field.text, "isi");
            keyClick(Qt.Key_Escape);
            compare(current().objectName, "homePage");
            compare(field.text, "");
        }

        function test_emptiedFieldGoesBack() {
            openSearch("ku");
            keyClick(Qt.Key_Backspace);
            compare(current().mode, "search");
            keyClick(Qt.Key_Backspace);
            compare(current().objectName, "homePage");
            verify(field.activeFocus, "the next word can be typed");
            type("ku");
            compare(current().mode, "search");
            // Another section empties the field.
            Router.openBrowse("series");
            current();
            compare(field.text, "");
        }

        function test_noResults() {
            const page = openSearch("zeplin");
            tryVerify(() => page.empty);
            compare(findChild(page, "emptyTitle").text, "“zeplin” için sonuç yok");
            compare(findChild(page, "emptyText").text, qsTrId("no_results_hint"));
            verify(!findChild(page, "emptyAction").visible);
            keyClick(Qt.Key_Return); // nothing to go to: the page takes the keyboard
            verify(!field.activeFocus);
        }

        function test_compactAndWide() {
            compare(field.width, 200);
            verify(!findChild(field, "searchHint").visible);
            root.width = 1440;
            tryCompare(field, "width", 240);
            verify(findChild(field, "searchHint").visible);
        }
    }
}
