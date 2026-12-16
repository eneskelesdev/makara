// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import Makara
import MakaraTest

// T-035 (US-025): Settings > About in the shell, in Turkish and English: TMDB's logo and English sentence, version and
// licence, the components of THIRD_PARTY.md, the OpenSubtitles attribution only if the build has it, keyboard, fit at
// 1024 x 640.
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

        function section() {
            tryCompare(shell.stack, "busy", false);
            return part(shell.stack.currentItem, "aboutSection");
        }

        function part(parent, name) {
            const item = findChild(parent, name);
            verify(item !== null, name + " not found");
            return item;
        }

        name: "AboutSection"
        when: windowShown

        function init() {
            Router.start("");
            Router.openSettings("about");
        }

        function test_content_data() {
            return [
                        {
                            tag: "tr",
                            version: "Sürüm",
                            license: "Lisans metni"
                        },
                        {
                            tag: "en",
                            version: "Version",
                            license: "Licence text"
                        }
                    ];
        }

        function test_content(data) {
            LanguageManager.setLanguage(data.tag);
            const about = section();
            verify(about.visible);
            compare(part(about, "tmdbAttribution").text,
                    "This product uses the TMDB API but is not endorsed or certified by TMDB.");
            const logo = part(about, "tmdbLogo");
            tryCompare(logo, "status", Image.Ready);
            compare(logo.height, Theme.tmdbLogoHeight);
            fuzzyCompare(logo.width / logo.height, 190.24 / 81.52, 0.05); // TMDB: never distorted
            compare(part(about, "versionText").text, data.version + " " + About.version + " · GPL-3.0-or-later");
            verify(/^\d+\.\d+\.\d+$/.test(About.version));
            compare(about.licenseButton.text, data.license);
            compare(About.licenseUrl.toString(), "https://www.gnu.org/licenses/gpl-3.0.html");

            const rows = part(about, "componentRepeater");
            compare(rows.count, About.components.length);
            verify(rows.count >= 8);
            for (let i = 0; i < rows.count; ++i) {
                const row = rows.itemAt(i);
                for (const name of ["componentName", "componentLicense"]) {
                    const text = part(row, name);
                    verify(text.text !== "");
                    verify(!text.truncated, text.text);
                    verify(text.mapToItem(about, text.width, 0).x <= about.width);
                }
            }
            verify(!part(about, "versionText").truncated);
        }

        function test_openSubtitlesAttribution() {
            const about = section();
            const block = part(about, "openSubtitlesAttribution");
            compare(About.openSubtitles, false); // until batch 9
            verify(!block.visible);
            about.openSubtitles = true;
            verify(block.visible);
            about.openSubtitles = Qt.binding(() => About.openSubtitles);
        }

        function test_keyboard() {
            const about = section();
            part(shell.stack.currentItem, "navAbout").forceActiveFocus(Qt.TabFocusReason);
            keyClick(Qt.Key_Tab);
            verify(about.licenseButton.activeFocus);
            verify(about.licenseButton.visualFocus);
        }
    }
}
