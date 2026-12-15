// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import Makara
import MakaraTest

// QA for T-016 (US-002 - US-005, NFR-11, NFR-13) in the real shell at 1024 x 640: the "preparing" screen (first scan)
// fits in both languages (the developer's fit test covers setup and home only), a rescan of a filled library keeps
// Home and shows only the top bar pill, pending posters do nothing by mouse or keyboard, every interactive item of
// Home has an accessible name, an open add-folder toast follows a language change both ways and keeps its path line.
Item {
    id: root

    width: 1024
    height: 640

    AppShell {
        id: shell

        anchors.fill: parent
        focus: true
    }

    Component {
        id: cardComponent

        ScanProgressCard {}
    }

    TestCase {
        id: testCase

        readonly property var elideAllowed: ["heroTitle", "heroOverview", "placeholderTitle", "scanTitle",
            "statusPillText"]

        function page() {
            tryCompare(shell.stack, "busy", false);
            return shell.stack.currentItem;
        }

        function visibleTexts(item, out) {
            const list = out || [];
            if (!item || !item.visible)
                return list;
            if (item.truncated !== undefined && item.text !== undefined && item.text !== "")
                list.push(item);
            for (let i = 0; i < item.children.length; ++i)
                testCase.visibleTexts(item.children[i], list);
            return list;
        }

        function checkTextsFit(container, tag) {
            const texts = testCase.visibleTexts(container);
            verify(texts.length > 0, tag + ": no texts");
            for (const text of texts) {
                const name = text.objectName !== "" ? text.objectName : ("'" + text.text + "'");
                if (text.truncated)
                    verify(testCase.elideAllowed.indexOf(text.objectName) >= 0, tag + ": " + name + " is cut off");
                const p = text.mapToItem(root, 0, 0);
                if (text.objectName !== "placeholderTitle")
                    verify(p.x >= 0 && p.x + text.width <= root.width + 0.5, tag + ": " + name + " leaves the window");
            }
        }

        function fillLibrary() {
            const folder = TestEnv.addLibraryFolder("qa/Filmler");
            verify(folder > 0);
            verify(TestEnv.addShelfItem(folder, "movie", "Matched Movie", 2001, 100) > 0);
            verify(TestEnv.addShelfItem(folder, "pendingSeries", "Pending Show", 0, 200) > 0);
            verify(TestEnv.addShelfItem(folder, "pendingMovie", "Pending Film", 2020, 300) > 0);
            TestEnv.refreshLibrary();
            compare(Library.mode, "home");
            wait(50);
            return folder;
        }

        name: "HomeQa"
        when: windowShown

        function init() {
            LanguageManager.setLanguage("en");
            TestEnv.setTmdbKeys("test-key-0000", "");
            tryCompare(TmdbSettings, "loaded", true);
            tryCompare(TmdbSettings, "keySource", "settings");
            TestEnv.clearLibrary();
            TestEnv.refreshLibrary();
            shell.toast.close();
            root.width = 1024;
            root.height = 640;
            Router.start("");
            compare(page().objectName, "homePage");
            shell.forceActiveFocus();
            page().flickable.contentY = 0;
        }

        function cleanup() {
            tryVerify(() => !Library.scanning, 15000);
        }

        function cleanupTestCase() {
            TestEnv.clearLibrary();
            TestEnv.refreshLibrary();
            shell.toast.close();
            LanguageManager.setLanguage("system");
            Router.start("");
        }

        // ------------------------------------------------------------------ T-018 round 2: Recently added edges
        // The focused / hovered poster of Home's shelf is not cut off at the top, bottom or sides (first, middle and
        // last poster), at 1024 x 640 and 1440 x 900 (up to 1.5 px of the ring allowed at the top when wide: 276 * 0.025 + 4 px ring > 10 px padding, as in proto.css).
        function test_recentShelfNothingClipped_data() {
            return [
                        {
                            tag: "1024",
                            w: 1024,
                            h: 640,
                            slack: 0
                        },
                        {
                            tag: "1440",
                            w: 1440,
                            h: 900,
                            slack: 1.5
                        }
                    ];
        }

        function test_recentShelfNothingClipped(data) {
            const folder = TestEnv.addLibraryFolder("clip/Filmler");
            for (let i = 0; i < 20; ++i)
                verify(TestEnv.addShelfItem(folder, "movie", "Clip Movie " + i, 2000 + i, 10 + i) > 0);
            TestEnv.refreshLibrary();
            compare(Library.mode, "home");
            root.width = data.w;
            root.height = data.h;
            const home = page();
            wait(Theme.motionBase * 2);
            const shelf = home.recentShelf;
            const list = shelf.list;
            list.currentIndex = 0;
            list.forceActiveFocus(Qt.TabFocusReason);
            const check = what => {
                const it = list.currentItem;
                tryCompare(findChild(it, "posterFrame"), "scale", Theme.posterHoverScale);
                tryVerify(() => !list.moving);
                wait(Theme.motionBase * 2);
                compare(it.mapToItem(list, 0, 0).y, Theme.shelfPaddingTop, what + ": poster top");
                const ring = findChild(it, "focusRing");
                verify(ring.visible, what + ": ring");
                const tl = ring.mapToItem(list, 0, 0);
                const br = ring.mapToItem(list, ring.width, ring.height);
                verify(tl.y >= -data.slack, data.tag + " " + what + ": top cut (" + tl.y + ")");
                verify(br.y <= list.height, data.tag + " " + what + ": bottom cut (" + br.y + ")");
                verify(tl.x >= 0, data.tag + " " + what + ": left cut (" + tl.x + ")");
                verify(br.x <= list.width, data.tag + " " + what + ": right cut (" + br.x + ")");
                // Horizontally inside the window.
                verify(ring.mapToItem(root, ring.width, 0).x <= root.width, what + ": leaves the window");
            };
            check("first");
            for (let i = 0; i < 5; ++i)
                keyClick(Qt.Key_Right);
            check("middle");
            keyClick(Qt.Key_End);
            check("last");
            list.focus = false;
            root.width = 1024;
            root.height = 640;
        }

        // ------------------------------------------------------------------ preparing (first scan), TR / EN
        function test_preparingCardFitsAtMinimumSize_data() {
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

        // The card at the page's content width with large counts and many items: nothing but the folder title is cut.
        function test_preparingCardFitsAtMinimumSize(data) {
            LanguageManager.setLanguage(data.language);
            const home = page();
            const card = createTemporaryObject(cardComponent, home.contentColumn, {
                                                   "width": home.contentColumn.width
                                               });
            card.scanState.folderName = "ARSIV › Filmler";
            card.scanState.running = true;
            card.scanState.done = 123456;
            card.scanState.total = 987654;
            card.itemCount = 12345;
            wait(20);
            verify(!card.progressText.truncated, data.tag + ": " + card.progressText.text);
            verify(!card.titleText.truncated);
            compare(card.progressText.text.indexOf(Fmt.count(987654)) >= 0, true);
            verify(card.Accessible.name !== "");
            verify(card.Accessible.description !== "");
            checkTextsFit(card, data.tag + " card");
        }

        function test_preparingPageFits_data() {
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

        // A real first scan of an empty library (many files, a long folder name): the preparing page while it runs.
        function test_preparingPageFits(data) {
            LanguageManager.setLanguage(data.language);
            const relative = "uzun/Çok Uzun Adlı Türkçe Film Arşivi Klasörü Yedek Disk İkinci Kopya " + data.tag;
            const folder = TestEnv.addLibraryFolder(relative);
            for (let i = 0; i < 400; ++i)
                TestEnv.makeFile(relative + "/Film Numarası " + i + " (" + (1950 + i % 70) + ").mkv");
            Scanner.scanFolder(folder);
            compare(Library.mode, "preparing");
            const home = page();
            verify(home.scanCard.visible);
            verify(shell.topBar.statusPill.active);
            verify(!home.transparentTopBar, "the bar is solid on the preparing page");
            checkTextsFit(home, data.tag + " preparing");
            const pill = shell.topBar.statusPill.item;
            verify(pill !== null);
            verify(pill.Accessible.name !== "");
            // The pill stays between the tabs and the search field.
            const search = findChild(shell.topBar, "searchField");
            const unmatched = findChild(shell.topBar, "navUnmatched");
            const px = shell.topBar.statusPill.mapToItem(shell.topBar, 0, 0).x;
            verify(px >= unmatched.mapToItem(shell.topBar, 0, 0).x + unmatched.width, data.tag
                   + ": pill over the tabs");
            verify(px + pill.width <= search.mapToItem(shell.topBar, 0, 0).x, data.tag + ": pill over the search");
            tryVerify(() => !Library.scanning, 15000);
            tryCompare(shell.topBar.statusPill, "active", false);
            tryCompare(Library, "mode", "home", 5000);
            verify(Library.itemCount > 300, "items: " + Library.itemCount);
        }

        // ------------------------------------------------------------------ rescan of a filled library
        function test_rescanKeepsHomeAndShowsOnlyThePill() {
            const folder = fillLibrary();
            const home = page();
            for (let i = 0; i < 50; ++i)
                TestEnv.makeFile("qa/Filmler/Yeni Film " + i + " (2000).mkv");
            Scanner.scanFolder(folder);
            verify(Library.scanning);
            compare(Library.mode, "home");
            verify(shell.topBar.statusPill.active);
            verify(home.hero.visible);
            verify(!home.scanCard.visible, "no progress card on a filled library");
            verify(!home.setupView.visible);
            tryCompare(shell.topBar.statusPill, "active", false, 15000);
            compare(Library.mode, "home");
            tryVerify(() => Library.itemCount > 3);
        }

        // ------------------------------------------------------------------ pending posters
        function test_pendingPostersDoNothing() {
            fillLibrary();
            const home = page();
            const list = home.recentShelf.list;
            compare(list.count, 3);
            // Row 0: Pending Film, row 1: Pending Show.
            for (let row = 0; row < 2; ++row) {
                list.positionViewAtIndex(row, ListView.Contain);
                const p = list.itemAtIndex(row);
                verify(p.placeholderShown);
                mouseClick(p);
                compare(page().objectName, "homePage", "pending poster " + row + " navigated (mouse)");
                list.currentIndex = row;
                list.forceActiveFocus(Qt.TabFocusReason);
                keyClick(Qt.Key_Return);
                compare(page().objectName, "homePage", "pending poster " + row + " navigated (Return)");
                keyClick(Qt.Key_Space);
                compare(page().objectName, "homePage", "pending poster " + row + " navigated (Space)");
            }
            // The matched one still opens.
            list.currentIndex = 2;
            list.forceActiveFocus(Qt.TabFocusReason);
            keyClick(Qt.Key_Enter);
            compare(page().objectName, "moviePage");
            verify(Router.back());
        }

        // ------------------------------------------------------------------ accessibility (NFR-11)
        function test_homeItemsHaveAccessibleNames() {
            fillLibrary();
            const home = page();
            compare(home.hero.playButton.Accessible.name, qsTrId("play"));
            compare(home.hero.Accessible.name, "Pending Film");
            verify(!home.hero.detailsButton.visible, "pending hero has no Details");
            const list = home.recentShelf.list;
            compare(list.Accessible.name, qsTrId("recently_added"));
            for (let i = 0; i < list.count; ++i) {
                list.positionViewAtIndex(i, ListView.Contain);
                const p = list.itemAtIndex(i);
                verify(p.Accessible.name !== "", "poster " + i + " has no name");
                compare(p.Accessible.role, Accessible.Button);
            }
            // Language change: the names follow.
            LanguageManager.setLanguage("tr");
            tryCompare(home.hero.playButton.Accessible, "name", qsTrId("play"));
            compare(list.Accessible.name, qsTrId("recently_added"));
            verify(qsTrId("recently_added") !== "Recently added");
        }

        // ------------------------------------------------------------------ toast follows the language (US-034)
        function test_openToastFollowsLanguageBothWays() {
            const setup = page().setupView;
            const dir = TestEnv.makeDir("toast/Filmler");
            setup.addFolderUrl("file://" + dir);
            setup.addFolderUrl("file://" + dir);
            verify(shell.toast.open);
            const en = shell.toast.text;
            compare(en, "This folder is already in the library");
            LanguageManager.setLanguage("tr");
            tryVerify(() => shell.toast.text !== en);
            compare(shell.toast.text, qsTrId("err_folder_dup"));
            compare(findChild(shell.toast, "toastText").text, shell.toast.text);
            compare(shell.toast.Accessible.name, shell.toast.text);
            compare(shell.toast.detail, dir, "the path line is not translated");
            LanguageManager.setLanguage("en");
            tryCompare(shell.toast, "text", en);
            shell.toast.close();
        }
    }
}
