// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import Makara

// T-003: switching the language retranslates qsTrId bindings and Fmt bindings in place (no reload), within 1 s.
Item {
    id: root

    width: 400
    height: 200

    Text {
        id: homeLabel

        property string marker: ""

        //% "Home"
        text: qsTrId("nav_home")
    }

    Text {
        id: countLabel

        //% "%Ln episodes"
        text: qsTrId("ep_count", 3)
    }

    Text {
        id: speedLabel

        // Fmt functions are re-evaluated through the revision dependency (pattern documented in Fmt.h).
        text: {
            Fmt.revision;
            return Fmt.speed(1.3);
        }
    }

    Text {
        id: durationLabel

        text: {
            LanguageManager.revision;
            return Fmt.durationMinutes(124);
        }
    }

    Text {
        id: unboundLabel

        // Counter-example: without the revision dependency the binding is not re-evaluated.
        text: Fmt.speed(1.3)
    }

    TestCase {
        name: "Retranslate"
        when: windowShown

        function init() {
            LanguageManager.setLanguage("tr");
            compare(LanguageManager.effectiveLanguage, "tr");
        }

        function test_textSwitchesWithoutReload() {
            compare(homeLabel.text, "Ana sayfa");
            homeLabel.marker = "same object"; // lost if the page were reloaded
            const label = homeLabel;

            let started = Date.now();
            LanguageManager.setLanguage("en");
            tryCompare(homeLabel, "text", "Home", 1000);
            verify(Date.now() - started <= 1000, "took " + (Date.now() - started) + " ms");

            started = Date.now();
            LanguageManager.setLanguage("tr");
            tryCompare(homeLabel, "text", "Ana sayfa", 1000);
            verify(Date.now() - started <= 1000, "took " + (Date.now() - started) + " ms");

            verify(homeLabel === label);
            compare(homeLabel.marker, "same object");
        }

        function test_pluralSwitches() {
            compare(countLabel.text, "3 bölüm");
            LanguageManager.setLanguage("en");
            tryCompare(countLabel, "text", "3 episodes", 1000);
        }

        function test_fmtBindingsFollowLanguage() {
            compare(speedLabel.text, "1,3x");
            compare(durationLabel.text, "2 sa 4 dk");
            LanguageManager.setLanguage("en");
            tryCompare(speedLabel, "text", "1.3x", 1000);
            tryCompare(durationLabel, "text", "2 h 4 min", 1000);
            LanguageManager.setLanguage("tr");
            tryCompare(speedLabel, "text", "1,3x", 1000);
        }

        function test_revisionDependencyIsWhatMakesItWork() {
            unboundLabel.text = Qt.binding(() => Fmt.speed(1.3));
            compare(unboundLabel.text, "1,3x");
            LanguageManager.setLanguage("en");
            wait(50);
            compare(unboundLabel.text, "1,3x");
            compare(speedLabel.text, "1.3x");
        }

        function test_properties() {
            compare(LanguageManager.language, "tr");
            const revision = LanguageManager.revision;
            LanguageManager.setLanguage("en");
            compare(LanguageManager.language, "en");
            compare(LanguageManager.effectiveLanguage, "en");
            verify(LanguageManager.revision > revision);
            compare(Fmt.count(1380), "1,380");
            LanguageManager.setLanguage("system");
            compare(LanguageManager.language, "system");
        }
    }
}
