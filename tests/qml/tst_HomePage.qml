// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import Makara
import MakaraTest

// T-016 (US-002 - US-005): Home in the real shell at 1024 x 640 on the fake service graph (TestAppContext). Setup
// screen of an empty library (TMDB step done / not done, "Add library folder" errors as toasts that follow the language),
// "preparing" with the progress card and the top bar pill while the first scan runs, the featured item and "Recently
// added" (newest 20, pending items with a placeholder poster, no unmatched / missing files), poster and Details
// navigation by mouse and keyboard, compact / wide sizes, and no cut-off text in Turkish and English. Library rows come
// from TestEnv (LibraryFixtureBuilder); scans and matching do not start by themselves in QML tests.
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

        ScanProgressCard {
            width: 600
        }
    }

    Component {
        id: pillComponent

        ScanStatusPill {}
    }

    Component {
        id: posterComponent

        Poster {
            width: Theme.posterWidthSm
        }
    }

    TestCase {
        id: testCase

        // Text items that may end in "…" (the full text is in their tool tip): everything else must fit.
        // T-018: the poster caption (hover / keyboard focus) is one elided line, like proto.css .cap .clamp.
        readonly property var elideAllowed: ["heroTitle", "heroOverview", "placeholderTitle", "scanTitle",
            "statusPillText", "captionTitle"]

        function page() {
            tryCompare(shell.stack, "busy", false);
            return shell.stack.currentItem;
        }

        function settle() {
            wait(50);
        }

        function fileUrl(path) {
            return "file://" + path;
        }

        function poster(index) {
            const list = page().recentShelf.list;
            list.positionViewAtIndex(index, ListView.Contain);
            const item = list.itemAtIndex(index);
            verify(item !== null, "no poster " + index);
            page().ensureVisible(item);
            return item;
        }

        function shelfTitles() {
            const list = page().recentShelf.list;
            const titles = [];
            for (let i = 0; i < list.count; ++i)
                titles.push(poster(i).title);
            return titles;
        }

        // A filled library: a series with a backdrop is the newest item.
        function fillLibrary() {
            const folder = TestEnv.addLibraryFolder("lib/Filmler");
            verify(folder > 0);
            TestEnv.writeImage("posters/old.png");
            TestEnv.writeImage("backdrops/show.png");
            verify(TestEnv.addShelfItem(folder, "movie", "Old Movie", 1999, 100, {
                                            "poster": "posters/old.png"
                                        }) > 0);
            verify(TestEnv.addShelfItem(folder, "movie", "No Poster", 2005, 200) > 0);
            verify(TestEnv.addShelfItem(folder, "pendingMovie", "Pending Film", 2020, 300) > 0);
            const show = TestEnv.addShelfItem(folder, "series", "Featured Show", 2019, 400, {
                                                  "backdrop": "backdrops/show.png",
                                                  "overview": "A series about a long night in a small town."
                                              });
            verify(show > 0);
            verify(TestEnv.addShelfItem(folder, "unmatched", "Unmatched Newest", 0, 500) > 0);
            verify(TestEnv.addShelfItem(folder, "missing", "Gone Movie", 2001, 600) > 0);
            verify(TestEnv.addShelfItem(folder, "extra", "Trailer", 2001, 700) > 0);
            TestEnv.refreshLibrary();
            compare(Library.mode, "home");
            settle();
            return show;
        }

        function visibleTexts(item, out) {
            const list = out || [];
            if (!item || !item.visible)
                return list;
            if (item.truncated !== undefined && item.text !== undefined && item.text !== "")
                list.push(item);
            for (let i = 0; i < item.children.length; ++i)
                testCase.visibleTexts(item.children[i], list);
            if (item.contentItem && item.contentItem !== item && item.children.indexOf(item.contentItem) < 0)
                testCase.visibleTexts(item.contentItem, list);
            return list;
        }

        // Every visible text of the page: inside the window horizontally, and cut off only where eliding is allowed.
        function checkTextsFit(tag) {
            settle();
            const texts = testCase.visibleTexts(page());
            verify(texts.length > 0);
            for (const text of texts) {
                const name = text.objectName !== "" ? text.objectName : ("'" + text.text + "'");
                if (text.truncated)
                    verify(testCase.elideAllowed.indexOf(text.objectName) >= 0, tag + ": " + name + " is cut off");
                const p = text.mapToItem(root, 0, 0);
                // Shelf posters may scroll past the window edge; everything else stays inside.
                if (text.objectName !== "placeholderTitle" && text.objectName !== "captionTitle" && text.objectName
                        !== "captionYear")
                    verify(p.x >= 0 && p.x + text.width <= root.width + 0.5, tag + ": " + name + " leaves the window ("
                           + p.x + " + " + text.width + ")");
            }
        }

        name: "HomePage"
        when: windowShown

        function init() {
            LanguageManager.setLanguage("en");
            TestEnv.setTmdbKeys("test-key-0000", "");
            tryCompare(TmdbSettings, "keySource", "settings");
            tryCompare(TmdbSettings, "loaded", true);
            TestEnv.clearLibrary();
            TestEnv.refreshLibrary();
            shell.toast.close();
            root.width = 1024;
            root.height = 640;
            Router.start("");
            compare(page().objectName, "homePage");
            compare(Library.mode, "setup");
            // The shell keeps Home between tests: no focus or scroll position left over from the previous one (the
            // shelf would take the focus back, and scroll the page to it, once it is shown again).
            page().recentShelf.list.focus = false;
            shell.forceActiveFocus();
            page().flickable.contentY = 0;
        }

        function cleanupTestCase() {
            TestEnv.clearLibrary();
            TestEnv.refreshLibrary();
            shell.toast.close();
            LanguageManager.setLanguage("system");
            Router.start("");
        }

        // ------------------------------------------------------------------ setup screen (S-01)
        function test_setupScreenWhenTheLibraryIsEmpty_data() {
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

        function test_setupScreenWhenTheLibraryIsEmpty(data) {
            LanguageManager.setLanguage(data.language);
            const home = page();
            const setup = home.setupView;
            verify(setup.visible);
            verify(!home.hero.visible);
            verify(!home.recentShelf.visible);
            verify(!home.scanCard.visible);
            verify(!home.transparentTopBar);
            compare(findChild(setup, "setupTitle").text, qsTrId("empty_lib_title"));
            compare(findChild(setup, "setupLead").text, qsTrId("empty_lib_text"));
            compare(findChild(setup, "setupHint").text, qsTrId("setup_later_hint"));
            const tmdbStep = findChild(setup, "tmdbStep");
            const folderStep = findChild(setup, "folderStep");
            compare(findChild(tmdbStep, "stepTitle").text, qsTrId("step_tmdb"));
            compare(findChild(folderStep, "stepTitle").text, qsTrId("step_folder"));
            compare(findChild(folderStep, "stepText").text, qsTrId("step_folder_text"));
            compare(setup.addButton.text, qsTrId("add_folder"));
            compare(setup.addButton.Accessible.name, qsTrId("add_folder"));
            // A key is stored: step 1 is done.
            verify(setup.keyDone);
            compare(findChild(tmdbStep, "stepText").text, qsTrId("tmdb_verified"));
            compare(setup.keyButton.text, qsTrId("change"));
            verify(!home.noKeyBanner.visible);
            // Centered, at most 640 px wide.
            settle();
            compare(setup.width, Theme.setupMaxWidth);
            const r = setup.mapToItem(root, 0, 0);
            fuzzyCompare(r.x + setup.width / 2, root.width / 2, 1);
            checkTextsFit(data.tag);

            // No key: "Enter key" and the banner; both lead to Settings > TMDB.
            TestEnv.setTmdbKeys("", "");
            tryCompare(TmdbSettings, "keySource", "none");
            verify(!setup.keyDone);
            compare(findChild(tmdbStep, "stepText").text, qsTrId("step_tmdb_text"));
            compare(setup.keyButton.text, qsTrId("enter_key"));
            verify(home.noKeyBanner.visible);
            checkTextsFit(data.tag + " no key");
            // Tab: the banner's "Go to Settings", then the step's button.
            findChild(shell.topBar, "navSettings").forceActiveFocus(Qt.TabFocusReason);
            keyClick(Qt.Key_Tab);
            keyClick(Qt.Key_Tab);
            verify(setup.keyButton.visualFocus, "Tab did not reach Enter key");
            verify(findChild(setup.keyButton, "focusRing").visible);
            keyClick(Qt.Key_Return);
            const settings = page();
            compare(settings.objectName, "settingsPage");
            compare(settings.section, "tmdb");
        }

        function test_setupKeyboardOrder() {
            const setup = page().setupView;
            findChild(shell.topBar, "navSettings").forceActiveFocus(Qt.TabFocusReason);
            keyClick(Qt.Key_Tab);
            verify(setup.keyButton.activeFocus, "Tab did not reach the TMDB step");
            keyClick(Qt.Key_Tab);
            verify(setup.addButton.activeFocus, "Tab did not reach Add library folder");
            verify(findChild(setup.addButton, "focusRing").visible);
            keyClick(Qt.Key_Tab);
            verify(setup.openFileButton.activeFocus, "Tab did not reach Open file");
        }

        // T-029: folders without anything for the shelves: step 2 is done, "Manage folders" and the unmatched link.
        function test_setupWithFoldersButNoItems_data() {
            return test_setupScreenWhenTheLibraryIsEmpty_data();
        }

        function test_setupWithFoldersButNoItems(data) {
            LanguageManager.setLanguage(data.language);
            const setup = page().setupView;
            const step = findChild(setup, "folderStep");
            verify(!step.done);
            verify(!setup.unmatchedLink.visible);
            const folder = TestEnv.addLibraryFolder("bos/Filmler");
            TestEnv.refreshLibrary();
            compare(Library.mode, "setup");
            verify(step.done);
            compare(findChild(step, "stepTitle").text, qsTrId("step_folder_done"));
            compare(findChild(step, "stepText").text, qsTrId("setup_folders_no_items"));
            compare(findChild(setup, "setupLead").text, qsTrId("setup_folders_no_items"));
            compare(findChild(setup, "setupTitle").text, qsTrId("empty_lib_title"));
            compare(setup.addButton.text, qsTrId("manage_folders"));
            verify(!setup.unmatchedLink.visible, "no link without unmatched files");
            checkTextsFit(data.tag + " no videos");

            verify(TestEnv.addShelfItem(folder, "unmatched", "Nope", 0, 10) > 0);
            TestEnv.refreshLibrary();
            verify(setup.unmatchedLink.visible);
            compare(setup.unmatchedLink.text, qsTrId("unmatched_count", 1));
            verify(TestEnv.addShelfItem(folder, "unmatched", "Nope", 0, 20) > 0);
            TestEnv.refreshLibrary();
            compare(setup.unmatchedLink.Accessible.name, qsTrId("unmatched_count", 2));
            checkTextsFit(data.tag + " unmatched files");

            setup.keyButton.forceActiveFocus(Qt.TabFocusReason);
            keyClick(Qt.Key_Tab);
            verify(setup.addButton.activeFocus);
            keyClick(Qt.Key_Tab);
            verify(setup.unmatchedLink.activeFocus, "Tab did not reach the unmatched link");
            keyClick(Qt.Key_Return);
            compare(page().objectName, "unmatchedPage");
            Router.back();
            page().ensureVisible(setup.addButton);
            mouseClick(setup.addButton);
            compare(page().objectName, "settingsPage");
            compare(page().section, "library");
        }

        // T-050: the setup screen asks before it adds a folder from a location that does not last.
        function test_temporaryLocationAsksFirst() {
            const setup = page().setupView;
            const dir = TestEnv.makeDir("gecici/Filmler");
            TestEnv.setTemporaryPath(TestEnv.path("gecici"));
            setup.addFolderUrl(fileUrl(dir));
            tryCompare(setup.temporaryDialog, "opened", true);
            mouseClick(setup.temporaryDialog.rejectButton);
            tryCompare(setup.temporaryDialog, "visible", false);
            compare(Folders.model.count, 0);
            setup.addFolderUrl(fileUrl(dir));
            tryCompare(setup.temporaryDialog, "opened", true);
            mouseClick(setup.temporaryDialog.acceptButton);
            tryCompare(setup.temporaryDialog, "visible", false);
            compare(Folders.model.count, 1);
            verify(!shell.toast.open);
            TestEnv.setTemporaryPath("");
        }

        // Errors of "Add library folder" are toasts (err_folder_read, err_folder_dup) with the path, and an open toast
        // follows a language change (US-034).
        function test_addFolderErrorsAreToasts() {
            const setup = page().setupView;
            const missing = TestEnv.path("yok/Filmler");
            setup.addFolderUrl(fileUrl(missing));
            verify(shell.toast.open);
            compare(shell.toast.kind, "error");
            compare(shell.toast.messageId, "err_folder_read");
            compare(shell.toast.text, qsTrId("err_folder_read"));
            compare(shell.toast.detail, missing);
            compare(findChild(shell.toast, "toastDetail").text, missing);
            compare(shell.toast.Accessible.name, qsTrId("err_folder_read"));
            LanguageManager.setLanguage("tr");
            tryCompare(shell.toast, "text", qsTrId("err_folder_read"));
            verify(shell.toast.text !== "Folder can’t be read");
            shell.toast.close();

            const dir = TestEnv.makeDir("arsiv/Filmler");
            setup.addFolderUrl(fileUrl(dir));
            verify(!shell.toast.open, "a successful add shows no error");
            compare(Folders.model.count, 1);
            setup.addFolderUrl(fileUrl(dir));
            verify(shell.toast.open);
            compare(shell.toast.messageId, "err_folder_dup");
            compare(shell.toast.text, qsTrId("err_folder_dup"));
            compare(shell.toast.detail, dir);
            // Nothing scanned yet (QML tests do not scan by themselves): still the setup screen.
            TestEnv.refreshLibrary();
            compare(Library.mode, "setup");
            shell.toast.close();
        }

        // ------------------------------------------------------------------ first scan (S-01 #scanning)
        function test_preparingWhileTheFirstScanRuns() {
            const home = page();
            const folder = TestEnv.addLibraryFolder("ilk/Filmler");
            TestEnv.makeFile("ilk/Filmler/Inception (2010)/Inception (2010).mkv");
            TestEnv.makeFile("ilk/Filmler/Breaking.Bad.S01E01.720p.mkv");
            TestEnv.makeFile("ilk/Filmler/Breaking.Bad.S01E02.720p.mkv");
            const pill = shell.topBar.statusPill;
            verify(!pill.active, "no pill while idle");
            Scanner.scanFolder(folder);
            // The scan starts at once: the setup screen turns into the progress card and the pill appears.
            compare(Library.mode, "preparing");
            verify(Library.scanning);
            verify(!home.setupView.visible);
            verify(home.scanCard.visible);
            const title = findChild(home, "preparingTitle");
            verify(title.visible);
            compare(title.text, qsTrId("lib_preparing"));
            compare(home.scanCard.titleText.text, qsTrId("scanning_folder").arg("Filmler"));
            verify(pill.active);
            verify(pill.visible);
            // When it ends the pill goes away and Home shows the items, still pending (placeholder posters).
            tryCompare(pill, "active", false, 10000);
            tryCompare(Library, "mode", "home", 5000);
            settle();
            verify(!home.scanCard.visible);
            verify(home.hero.visible);
            verify(home.recentShelf.visible);
            const titles = shelfTitles().sort();
            compare(titles, ["Breaking Bad", "Inception"]);
            for (let i = 0; i < 2; ++i) {
                const p = poster(i);
                verify(p.placeholderShown);
                verify(findChild(p, "posterPlaceholder").visible);
                compare(findChild(p, "placeholderTitle").text, p.title);
            }
            // A pending item has no detail page: no Details button.
            verify(Library.homeHero.pending);
            verify(!home.hero.detailsButton.visible);
            verify(home.hero.playButton.visible);
        }

        // ------------------------------------------------------------------ Home (S-02)
        function test_heroAndRecentlyAdded() {
            fillLibrary();
            const home = page();
            verify(!home.setupView.visible);
            verify(home.hero.visible);
            verify(home.recentShelf.visible);
            // Hero: the newest item (a series counts by its newest episode), under the transparent top bar.
            verify(home.transparentTopBar);
            verify(!shell.topBar.solid);
            compare(home.hero.mapToItem(root, 0, 0).y, 0);
            compare(home.hero.height, Math.round(root.height * Theme.heroHeightRatioSm));
            compare(home.hero.titleText.text, "Featured Show");
            compare(home.hero.titleText.font.pixelSize, Theme.typeHeroSizeSm);
            compare(home.hero.titleText.font.weight, Theme.fontWeightBlack);
            compare(findChild(home.hero, "heroYear").text, "2019");
            compare(home.hero.overviewText.text, "A series about a long night in a small town.");
            compare(home.hero.overviewText.maximumLineCount, 3);
            compare(home.hero.playButton.text, qsTrId("play"));
            compare(home.hero.detailsButton.text, qsTrId("details"));
            verify(home.hero.detailsButton.visible);
            tryCompare(home.hero.backdrop, "status", Image.Ready);
            verify(home.hero.backdrop.visible);
            verify(!findChild(home.hero, "heroFallback").visible);
            verify(findChild(home.hero, "scrimLeft").visible);
            verify(findChild(home.hero, "scrimBottom").visible);
            // Shelf: newest first, pending included, no unmatched / missing / extra files.
            compare(home.recentShelf.title, qsTrId("recently_added"));
            compare(shelfTitles(), ["Featured Show", "Pending Film", "No Poster", "Old Movie"]);
            // Poster v1: the image (asynchronous, cached, decoded at poster size) or the placeholder.
            const withImage = poster(3);
            tryCompare(withImage.image, "status", Image.Ready);
            verify(!withImage.placeholderShown);
            verify(withImage.image.asynchronous);
            verify(withImage.image.cache);
            compare(withImage.width, Theme.posterWidthSm);
            compare(withImage.height, Theme.posterWidthSm * Theme.posterRatio);
            compare(withImage.image.sourceSize.width, Theme.posterWidthSm);
            compare(withImage.image.sourceSize.height, Theme.posterWidthSm * Theme.posterRatio);
            verify(String(withImage.image.source).endsWith("/images/posters/old.png"));
            compare(withImage.Accessible.name, "Old Movie");
            const noImage = poster(2);
            compare(noImage.posterUrl, "");
            verify(noImage.placeholderShown);
            compare(findChild(noImage, "placeholderTitle").text, "No Poster");
            const series = poster(0);
            compare(series.kind, "series");
            verify(series.placeholderShown);
        }

        function test_heroWithoutBackdropUsesTheGradient() {
            const folder = TestEnv.addLibraryFolder("lib2/Filmler");
            verify(TestEnv.addShelfItem(folder, "movie", "Plain", 2010, 10) > 0);
            TestEnv.refreshLibrary();
            const hero = page().hero;
            verify(hero.visible);
            compare(Library.homeHero.backdropUrl, "");
            verify(!hero.backdrop.visible);
            verify(findChild(hero, "heroFallback").visible);
            verify(!findChild(hero, "heroOverview").visible, "no overview, no empty block");
        }

        function test_noKeyBannerSitsAboveTheHero() {
            fillLibrary();
            const home = page();
            TestEnv.setTmdbKeys("", "");
            tryVerify(() => home.noKeyBanner.visible);
            settle();
            verify(!home.transparentTopBar, "the bar is solid above a banner");
            verify(shell.topBar.solid);
            const bannerTop = home.noKeyBanner.mapToItem(root, 0, 0).y;
            compare(bannerTop, Theme.topbarHeight);
            compare(home.hero.mapToItem(root, 0, 0).y, bannerTop + home.noKeyBanner.height);
        }

        function test_shelfShowsTheTwentyNewest() {
            const folder = TestEnv.addLibraryFolder("many/Filmler");
            for (let i = 0; i < 25; ++i)
                verify(TestEnv.addShelfItem(folder, "movie", "Movie " + i, 2000, 1000 + i) > 0);
            TestEnv.refreshLibrary();
            const list = page().recentShelf.list;
            compare(list.count, 20);
            compare(Library.itemCount, 25);
            compare(poster(0).title, "Movie 24");
            compare(poster(19).title, "Movie 5");
            compare(page().hero.titleText.text, "Movie 24");
        }

        function test_postersAndDetailsOpenDetailPages() {
            const show = fillLibrary();
            const home = page();
            // Mouse: a movie poster.
            const movie = poster(2);
            mouseClick(movie);
            let detail = page();
            compare(detail.objectName, "moviePage");
            verify(detail.itemId > 0);
            verify(Router.back());
            // A pending poster has no detail page.
            mouseClick(poster(1));
            compare(page().objectName, "homePage");
            // Keyboard: the shelf is one Tab stop, arrows move, Return opens.
            const list = page().recentShelf.list;
            list.currentIndex = 0;
            list.forceActiveFocus(Qt.TabFocusReason);
            verify(poster(0).showFocus);
            verify(findChild(poster(0), "focusRing").visible);
            keyClick(Qt.Key_Right);
            compare(list.currentIndex, 1);
            verify(poster(1).showFocus);
            verify(!poster(0).showFocus);
            verify(poster(1).Accessible.focused);
            verify(!poster(0).Accessible.focused);
            keyClick(Qt.Key_Left);
            keyClick(Qt.Key_Return);
            detail = page();
            compare(detail.objectName, "seriesPage");
            compare(detail.itemId, show);
            verify(Router.back());
            // Hero "Details".
            mouseClick(page().hero.detailsButton);
            compare(page().objectName, "seriesPage");
            compare(page().itemId, show);
            verify(Router.back());
            compare(page().objectName, "homePage");
        }

        function test_heroButtonsAreReachedByTab() {
            fillLibrary();
            const home = page();
            findChild(shell.topBar, "navSettings").forceActiveFocus(Qt.TabFocusReason);
            keyClick(Qt.Key_Tab);
            verify(home.hero.playButton.activeFocus, "Tab did not reach Play");
            verify(findChild(home.hero.playButton, "focusRing").visible);
            keyClick(Qt.Key_Tab);
            verify(home.hero.detailsButton.activeFocus, "Tab did not reach Details");
            keyClick(Qt.Key_Tab);
            verify(home.recentShelf.list.activeFocus, "Tab did not reach the shelf");
            compare(home.recentShelf.list.Accessible.name, qsTrId("recently_added"));
            // T-018: Right moves inside the shelf, Shift+Tab goes back through the regions.
            keyClick(Qt.Key_Right);
            compare(home.recentShelf.list.currentIndex, 1);
            verify(home.recentShelf.list.activeFocus);
            keyClick(Qt.Key_Backtab);
            verify(home.hero.detailsButton.activeFocus, "Shift+Tab did not go back to Details");
            keyClick(Qt.Key_Backtab);
            verify(home.hero.playButton.activeFocus, "Shift+Tab did not go back to Play");
            keyClick(Qt.Key_Backtab);
            verify(findChild(shell.topBar, "navSettings").activeFocus, "Shift+Tab did not go back to the top bar");
        }

        function test_compactAndWideSizes() {
            fillLibrary();
            const home = page();
            compare(poster(0).width, Theme.posterWidthSm);
            compare(home.hero.titleText.font.pixelSize, Theme.typeHeroSizeSm);
            compare(findChild(home.recentShelf, "shelfTitle").x, Theme.pageGutterSm);
            root.width = 1440;
            root.height = 900;
            tryCompare(home, "compact", false);
            settle();
            compare(poster(0).width, Theme.posterWidthLg);
            compare(poster(0).height, Theme.posterWidthLg * Theme.posterRatio);
            compare(home.hero.titleText.font.pixelSize, Theme.typeHeroSize);
            compare(home.hero.titleText.lineHeight, Theme.typeHeroLine);
            compare(home.hero.height, Math.round(900 * Theme.heroHeightRatio));
            compare(findChild(home.hero, "heroBody").width, Theme.heroBodyMaxWidth);
            compare(findChild(home.recentShelf, "shelfTitle").x, Theme.pageGutterLg);
            root.width = 1024;
            root.height = 640;
            tryCompare(home, "compact", true);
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
            checkTextsFit(data.tag + " setup");
            const folder = TestEnv.addLibraryFolder("fit/Filmler");
            const longTitle = "The Extraordinarily Long and Winding Title of a Film That Never Seems to End at All";
            const longText = "An overview that goes on and on. ".repeat(12);
            verify(TestEnv.addShelfItem(folder, "movie", "Short", 2001, 10) > 0);
            verify(TestEnv.addShelfItem(folder, "pendingMovie", longTitle, 2002, 20) > 0);
            verify(TestEnv.addShelfItem(folder, "movie", longTitle, 2003, 30, {
                                            "overview": longText
                                        }) > 0);
            TestEnv.refreshLibrary();
            compare(Library.mode, "home");
            const home = page();
            settle();
            // The long title and overview are elided (with a tool tip), never pushed out of the hero.
            verify(home.hero.titleText.truncated);
            verify(home.hero.overviewText.truncated);
            verify(home.hero.titleText.lineCount <= Theme.heroTitleMaxLines);
            const body = findChild(home.hero, "heroBody");
            verify(body.mapToItem(root, 0, 0).y >= Theme.topbarHeight, data.tag + ": hero text under the top bar");
            verify(home.hero.playButton.width >= home.hero.playButton.implicitWidth);
            verify(home.hero.detailsButton.width >= home.hero.detailsButton.implicitWidth);
            checkTextsFit(data.tag + " home");
        }

        // The top bar keeps room for the scan pill at its widest next to every other item (TR / EN, 1024 px).
        function test_topBarHasRoomForTheScanPill_data() {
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

        function test_topBarHasRoomForTheScanPill(data) {
            LanguageManager.setLanguage(data.language);
            const loader = shell.topBar.statusPill;
            for (const count of [0, 1234]) {
                shell.topBar.unmatchedCount = count;
                settle();
                // The pill's room: between the tabs and the search field, with the bar's spacing on both sides.
                const unmatched = findChild(shell.topBar, "navUnmatched");
                const search = findChild(shell.topBar, "searchField");
                const gap = search.mapToItem(shell.topBar, 0, 0).x - (unmatched.mapToItem(shell.topBar, 0, 0).x
                                                                      + unmatched.width);
                fuzzyCompare(loader.availableWidth, gap - 2 * Theme.space6, 1);
                const pill = createTemporaryObject(pillComponent, root, {
                                                       "availableWidth": loader.availableWidth
                                                   });
                pill.scanState.running = true;
                pill.scanState.done = 412;
                pill.scanState.total = 1380;
                settle();
                verify(pill.width <= loader.availableWidth, data.tag + " " + count + ": the pill does not fit");
                // Usual counts fit in full at 1024 px; a four-digit unmatched badge may cost the track (and "…").
                if (count === 0)
                    verify(!pill.label.truncated, data.tag + ": pill text cut off");
            }
            shell.topBar.unmatchedCount = 0;
        }

        // ------------------------------------------------------------------ components
        function test_scanProgressCardTexts() {
            const card = createTemporaryObject(cardComponent, root);
            card.scanState.folderName = "Filmler";
            card.scanState.running = true;
            card.itemCount = 6;
            // Still listing: no counts yet, a spinner instead of the line.
            compare(card.titleText.text, "Scanning Filmler");
            compare(card.progressText.text, "6 items added so far");
            verify(!card.progressLine.visible);
            card.scanState.done = 412;
            card.scanState.total = 1380;
            compare(card.progressText.text, "412 / 1,380 files · 6 items added so far");
            verify(card.progressLine.visible);
            fuzzyCompare(card.progressLine.value, 412 / 1380, 0.0001);
            card.itemCount = 1;
            compare(card.progressText.text, "412 / 1,380 files · 1 item added so far");
            LanguageManager.setLanguage("tr");
            tryCompare(card.progressText, "text", "412 / 1.380 dosya · şu ana kadar 1 öğe eklendi");
            compare(card.titleText.text, "Filmler taranıyor");
            verify(card.Accessible.name !== "");
        }

        function test_scanStatusPill() {
            const pill = createTemporaryObject(pillComponent, root);
            pill.scanState.folderName = "Diziler";
            pill.scanState.running = true;
            compare(pill.label.text, "Scanning Diziler");
            verify(!findChild(pill, "statusPillBar").visible);
            pill.scanState.done = 412;
            pill.scanState.total = 1380;
            compare(pill.label.text, "412 / 1,380 files");
            verify(findChild(pill, "statusPillBar").visible);
            compare(pill.height, Theme.statusPillHeight);
            verify(pill.width <= Theme.statusPillMaxWidth);
            compare(pill.Accessible.name, pill.label.text);
            LanguageManager.setLanguage("tr");
            tryCompare(pill.label, "text", "412 / 1.380 dosya");
        }

        function test_posterPlaceholderAndImage() {
            const p = createTemporaryObject(posterComponent, root, {
                                                "title": "Kuzey Işığı",
                                                "kind": "series"
                                            });
            verify(p.placeholderShown);
            compare(p.height, Theme.posterWidthSm * Theme.posterRatio);
            compare(findChild(p, "placeholderTitle").text, "Kuzey Işığı");
            compare(p.Accessible.name, "Kuzey Işığı");
            const clicked = signalSpy.createObject(root, {
                                                       "target": p,
                                                       "signalName": "activated"
                                                   });
            mouseClick(p);
            compare(clicked.count, 1);
            // An image that cannot be read falls back to the placeholder.
            p.posterUrl = fileUrl(TestEnv.path("images/none.png"));
            tryCompare(p.image, "status", Image.Error);
            verify(p.placeholderShown);
            p.posterUrl = TestEnv.writeImage("posters/kuzey.png");
            tryCompare(p.image, "status", Image.Ready);
            verify(!p.placeholderShown);
            verify(!findChild(p, "posterPlaceholder").visible);
        }

        Component {
            id: signalSpy

            SignalSpy {}
        }
    }
}
