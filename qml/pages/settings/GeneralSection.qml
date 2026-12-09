// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import Makara

// Settings > General (S-08 "Genel"; US-034): interface language. Three radio rows: system language (with the language
// it resolves to on this machine), Türkçe, English. Language names are always in their own language (they come from
// LanguageManager, untranslated); the choice applies at once and is stored by LanguageManager (QSettings).
Column {
    id: section

    readonly property alias languageGroup: languageGroup

    objectName: "generalSection"
    spacing: Theme.space2
    Accessible.role: Accessible.Grouping
    //% "General"
    Accessible.name: qsTrId("set_general")

    AppText {
        objectName: "sectionTitle"
        width: section.width
        //% "General"
        text: qsTrId("set_general")
        font.pixelSize: Theme.typeH1Size
        font.weight: Theme.fontWeightBold
        lineHeight: Theme.typeH1Line
        lineHeightMode: Text.FixedHeight
    }

    AppText {
        width: section.width
        bottomPadding: Theme.space4
        //% "General app preferences."
        text: qsTrId("gen_lead")
        color: Theme.colorTextSecondary
        wrapMode: Text.Wrap
    }

    // proto.css .card
    Rectangle {
        objectName: "languageCard"
        width: section.width
        height: card.implicitHeight + 2 * Theme.space5
        radius: Theme.radiusMd
        color: Theme.colorBgSurface
        border.width: Theme.borderWidth
        border.color: Theme.colorBorder

        Column {
            id: card

            x: Theme.space5
            y: Theme.space5
            width: parent.width - 2 * Theme.space5
            spacing: Theme.space1

            AppText {
                width: card.width
                //% "Interface language"
                text: qsTrId("ui_language")
                font.pixelSize: Theme.typeH3Size
                font.weight: Theme.fontWeightSemibold
                lineHeight: Theme.typeH3Line
                lineHeightMode: Text.FixedHeight
            }

            AppText {
                width: card.width
                bottomPadding: Theme.space3
                //% "Changes apply immediately, no restart needed. Movie and show details are fetched in this language too."
                text: qsTrId("ui_language_sub")
                color: Theme.colorTextTertiary
                font.pixelSize: Theme.typeCaptionSize
                wrapMode: Text.Wrap
            }

            Column {
                id: languageGroup

                objectName: "languageGroup"
                width: card.width
                spacing: Theme.space2
                Accessible.role: Accessible.Grouping
                //% "Interface language"
                Accessible.name: qsTrId("ui_language")

                RadioRow {
                    objectName: "languageSystem"
                    width: languageGroup.width
                    //% "System language"
                    text: qsTrId("system_language")
                    //% "Currently: %1"
                    description: qsTrId("system_language_sub").arg(LanguageManager.nativeLanguageName(
                                                                       LanguageManager.systemLanguage))
                    checked: LanguageManager.language === "system"
                    onClicked: LanguageManager.setLanguage("system")
                }

                RadioRow {
                    objectName: "languageTr"
                    width: languageGroup.width
                    text: LanguageManager.nativeLanguageName("tr")
                    checked: LanguageManager.language === "tr"
                    onClicked: LanguageManager.setLanguage("tr")
                }

                RadioRow {
                    objectName: "languageEn"
                    width: languageGroup.width
                    text: LanguageManager.nativeLanguageName("en")
                    checked: LanguageManager.language === "en"
                    onClicked: LanguageManager.setLanguage("en")
                }
            }
        }
    }
}
