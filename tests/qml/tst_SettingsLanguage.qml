// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import Makara
import MakaraTest

// T-010 (S-08, US-034): the settings page with its section navigation (General, Library, TMDB, Subtitles, About;
// placeholders for the sections not built yet; Router.openSettings(section)) and Settings > General > interface
// language: three radio rows, default "System language", language names in their own language, instant switch of
// every visible text (top bar, settings, open dialog) without reloading the page or losing the scroll position.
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
        id: dialogComponent

        AppDialog {
            //% "Remove"
            title: qsTrId("remove")
            //% "OK"
            acceptText: qsTrId("ok")
        }
    }

    Component {
        id: spacerComponent

        Item {
            width: 10
            height: 3000
        }
    }

    SignalSpy {
        id: languageSpy

        target: LanguageManager
        signalName: "languageChanged"
    }

    TestCase {
        id: testCase

        readonly property var sections: [
            {
                key: "general",
                nav: "navGeneral",
                content: "generalSection",
                title: "set_general"
            },
            {
                key: "library",
                nav: "navLibrary",
                content: "librarySection",
                title: "set_library"
            },
            {
                key: "tmdb",
                nav: "navTmdb",
                content: "tmdbSection",
                title: "set_tmdb"
            },
            {
                key: "subtitles",
                nav: "navSubtitles",
                content: "subtitlesSection",
                title: "set_subs"
            },
            {
                key: "about",
                nav: "navAbout",
                content: "aboutSection",
                title: "set_about"
            }
        ]

        function page() {
            tryCompare(shell.stack, "busy", false);
            return shell.stack.currentItem;
        }

        function part(name) {
            const item = findChild(page(), name);
            verify(item !== null, name + " not found");
            return item;
        }

        function nativeName(language) {
            return LanguageManager.nativeLanguageName(language);
        }

        name: "SettingsLanguage"
        when: windowShown

        // Runs before any test changes the language: a fresh profile starts on "System language".
        function initTestCase() {
            compare(LanguageManager.language, "system");
            Router.openSettings("");
            const settings = page();
            compare(settings.objectName, "settingsPage");
            compare(settings.section, "general");
            verify(part("languageSystem").checked);
            verify(!part("languageTr").checked);
            verify(!part("languageEn").checked);
        }

        function init() {
            LanguageManager.setLanguage("en");
            Router.openSettings("general");
            page().flickable.contentY = 0;
            languageSpy.clear();
        }

        function cleanupTestCase() {
            LanguageManager.setLanguage("system");
        }

        // T-031: while the library's details are fetched in another language, the note and the top bar pill say so.
        function test_detailsAreRefreshed() {
            TestEnv.clearLibrary();
            const folder = TestEnv.addLibraryFolder("Filmler");
            verify(TestEnv.addShelfItem(folder, "movie", "Film", 2010, 1000) > 0);
            verify(TestEnv.sql("UPDATE movies SET meta_language = 'tr-TR'"));
            const note = part("refreshNote");
            const pill = shell.topBar.statusPill;
            verify(!note.visible);
            verify(!pill.active);
            TestEnv.setTmdbServerMode("slow");
            Matcher.retryPending();
            tryVerify(() => note.visible && pill.active);
            compare(findChild(note, "refreshNoteText").text,
                    "Refreshing movie and show details in the new language: 0 / 1. Old details stay visible meanwhile.");
            compare(pill.item.text, "Refreshing details 0 / 1");
            verify(pill.item.label.text.endsWith("0 / 1"));
            verify(pill.item.width <= pill.availableWidth);
            wait(50); // the (slow) request is on its way; a change of language before it would end the run at once
            verify(!pill.item.label.truncated);
            LanguageManager.setLanguage("tr");
            tryCompare(pill.item, "text", "Bilgiler yenileniyor 0 / 1");
            compare(pill.item.Accessible.name, pill.item.text);
            tryVerify(() => !pill.item.label.truncated);
            TestEnv.setTmdbServerMode("");
            tryVerify(() => !note.visible && !pill.active, 20000);
            TestEnv.clearLibrary();
        }

        // ------------------------------------------------------------------ Page skeleton
        function test_navigationListsTheFiveSections() {
            const nav = part("settingsNavigation");
            compare(nav.Accessible.role, Accessible.PageTabList);
            compare(part("settingsHeading").text, qsTrId("nav_settings"));
            for (const s of testCase.sections) {
                const item = part(s.nav);
                compare(item.text, qsTrId(s.title));
                compare(item.Accessible.name, item.text);
                compare(item.Accessible.role, Accessible.PageTab);
                verify(item.height > 0 && item.visible);
            }
            // The page h1 is not drawn twice: the heading lives in the navigation.
            verify(!part("pageTitle").visible);
            compare(page().Accessible.name, qsTrId("nav_settings"));
        }

        function test_clickingASectionSwitchesInPlace() {
            const settings = page();
            for (const s of testCase.sections) {
                mouseClick(part(s.nav));
                compare(page(), settings, s.key + ": the page was replaced");
                compare(settings.section, s.key);
                compare(Router.activeTab, "settings");
                verify(part(s.nav).current);
                verify(part(s.nav).Accessible.selected);
                for (const other of testCase.sections)
                    compare(part(other.content).visible, other.key === s.key, s.key + " shows " + other.key);
            }
        }

        function test_placeholdersForUnbuiltSections() {
            for (const key of ["subtitles"]) {
                Router.openSettings(key);
                const section = part(key + "Section");
                verify(section.visible);
                compare(findChild(section, "sectionTitle").text, section.Accessible.name);
                compare(findChild(section, "emptyTitle").text, qsTrId("placeholder_title"));
            }
        }

        function test_routerOpensTheRequestedSection() {
            Router.goHome();
            compare(page().objectName, "homePage");
            Router.openSettings("subtitles");
            const settings = page();
            compare(settings.objectName, "settingsPage");
            compare(settings.section, "subtitles");
            verify(part("subtitlesSection").visible);
            // Already open: same page, new section.
            Router.openSettings("library");
            compare(page(), settings);
            compare(settings.section, "library");
            verify(settings.librarySection.visible);
            Router.openSettings("bogus");
            compare(settings.section, "general");
        }

        function test_newSectionStartsAtTheTop() {
            const settings = page();
            const spacer = spacerComponent.createObject(settings.contentColumn);
            tryVerify(() => settings.flickable.contentHeight > 3000);
            settings.flickable.contentY = 500;
            Router.openSettings("about");
            compare(settings.flickable.contentY, 0);
            spacer.destroy();
        }

        function test_navigationByKeyboard() {
            const general = part("navGeneral");
            general.forceActiveFocus(Qt.TabFocusReason);
            verify(general.visualFocus);
            verify(findChild(general, "focusRing").visible);
            keyClick(Qt.Key_Down);
            verify(part("navLibrary").activeFocus);
            keyClick(Qt.Key_Space);
            compare(page().section, "library");
            keyClick(Qt.Key_Up);
            verify(general.activeFocus);
            keyClick(Qt.Key_Up); // first link: stays
            verify(general.activeFocus);
            keyClick(Qt.Key_Return);
            compare(page().section, "general");
            const about = part("navAbout");
            about.forceActiveFocus(Qt.TabFocusReason);
            keyClick(Qt.Key_Down); // last link: stays
            verify(about.activeFocus);
        }

        // ------------------------------------------------------------------ General > language
        function test_threeLanguageRows() {
            const system = part("languageSystem");
            const tr = part("languageTr");
            const en = part("languageEn");
            compare(system.text, "System language");
            compare(tr.text, "Türkçe");
            compare(en.text, "English");
            compare(system.description, "Currently: " + nativeName(LanguageManager.systemLanguage));
            compare(tr.description, "");
            for (const row of [system, tr, en]) {
                compare(row.Accessible.role, Accessible.RadioButton);
                compare(row.Accessible.name, row.text);
                verify(row.Accessible.checkable);
            }
            verify(en.checked && !tr.checked && !system.checked);
            compare(part("languageGroup").Accessible.name, qsTrId("ui_language"));
        }

        // Radio group (T-036): one Tab stop, the checked row; the arrows move the choice, around the ends.
        function test_arrowsMoveTheChoice() {
            const en = part("languageEn");
            for (const name of ["languageSystem", "languageTr", "languageEn"])
                compare(part(name).focusPolicy, part(name).checked ? Qt.TabFocus : Qt.NoFocus);
            en.forceActiveFocus(Qt.TabFocusReason);
            keyClick(Qt.Key_Up);
            compare(LanguageManager.language, "tr");
            verify(part("languageTr").activeFocus && part("languageTr").visualFocus);
            keyClick(Qt.Key_Down);
            compare(LanguageManager.language, "en");
            keyClick(Qt.Key_Down);
            compare(LanguageManager.language, "system");
            verify(part("languageSystem").activeFocus);
            compare(en.focusPolicy, Qt.NoFocus);
        }

        function test_languageNamesStayInTheirOwnLanguage() {
            LanguageManager.setLanguage("tr");
            tryCompare(part("languageSystem"), "text", "Sistem dili", 1000);
            compare(part("languageSystem").description, "Şu an: " + nativeName(LanguageManager.systemLanguage));
            compare(part("languageTr").text, "Türkçe");
            compare(part("languageEn").text, "English");
        }

        function test_clickSelectsAndPersistsTheChoice() {
            mouseClick(part("languageTr"));
            compare(LanguageManager.language, "tr");
            verify(part("languageTr").checked);
            verify(!part("languageEn").checked);
            compare(languageSpy.count, 1);
            mouseClick(part("languageSystem"));
            compare(LanguageManager.language, "system");
            compare(LanguageManager.effectiveLanguage, LanguageManager.systemLanguage);
            verify(part("languageSystem").checked);
            compare(languageSpy.count, 2);
            mouseClick(part("languageSystem")); // already selected: no new signal
            compare(languageSpy.count, 2);
        }

        // Acceptance: within 1 s every visible text switches; same page object, same scroll position.
        function test_switchRetranslatesWithoutReload() {
            const settings = page();
            const navHome = findChild(shell.topBar, "navHome");
            compare(navHome.text, "Home");
            compare(part("settingsHeading").text, "Settings");
            compare(findChild(settings.generalSection, "sectionTitle").text, "General");

            // Scrollable content, scrolled down, with the Turkish row focused by keyboard.
            const spacer = spacerComponent.createObject(settings.contentColumn);
            tryVerify(() => settings.flickable.contentHeight > 3000);
            const tr = part("languageTr");
            tr.forceActiveFocus(Qt.TabFocusReason);
            settings.flickable.contentY = 400;
            const scrolled = settings.flickable.contentY;
            verify(scrolled > 0);

            const started = Date.now();
            keyClick(Qt.Key_Space);
            tryCompare(navHome, "text", "Ana sayfa", 1000);
            verify(Date.now() - started <= 1000, "took " + (Date.now() - started) + " ms");
            compare(part("settingsHeading").text, "Ayarlar");
            compare(findChild(settings.generalSection, "sectionTitle").text, "Genel");
            compare(part("navLibrary").text, "Kütüphane");
            compare(page(), settings);
            compare(settings.flickable.contentY, scrolled);
            verify(tr.activeFocus, "focus lost on language change");
            compare(languageSpy.count, 1);
            spacer.destroy();
        }

        function test_openDialogIsRetranslated() {
            const dialog = createTemporaryObject(dialogComponent, shell);
            dialog.open();
            tryCompare(dialog, "opened", true);
            compare(dialog.title, "Remove");
            compare(dialog.rejectText, "Cancel");
            LanguageManager.setLanguage("tr");
            tryCompare(dialog, "title", "Kaldır", 1000);
            compare(dialog.rejectText, "İptal");
            verify(dialog.opened);
            dialog.close();
            tryCompare(dialog, "visible", false);
        }
    }
}
