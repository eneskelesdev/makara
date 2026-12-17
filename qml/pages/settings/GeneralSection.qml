// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import Makara

// Settings > General (S-08 "Genel"; US-034): interface language. Three radio rows: system language (with the language
// it resolves to on this machine), Türkçe, English. Language names are always in their own language (they come from
// LanguageManager, untranslated); the choice applies at once and is stored by LanguageManager (QSettings). Below it
// "Play the next episode automatically" (US-031).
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

            RadioGroup {
                id: languageGroup

                objectName: "languageGroup"
                width: card.width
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

            // proto.css .d-note (#gen-refresh): the details of the library are fetched in the new language.
            Item {
                objectName: "refreshNote"
                visible: !!Matcher && Matcher.refreshState.running
                width: card.width
                height: noteBox.height + Theme.space2

                Rectangle {
                    id: noteBox

                    y: Theme.space2
                    width: parent.width
                    height: noteRow.implicitHeight + 2 * Theme.space2
                    radius: Theme.radiusSm
                    color: Theme.colorBgSurface2

                    RowLayout {
                        id: noteRow

                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.leftMargin: Theme.space3
                        anchors.rightMargin: Theme.space3
                        spacing: Theme.space2

                        Spinner {}

                        AppText {
                            objectName: "refreshNoteText"
                            Layout.fillWidth: true
                            text: {
                                Fmt.revision;
                                const done = Matcher ? Matcher.refreshState.done : 0;
                                const total = Matcher ? Matcher.refreshState.total : 0;
                                //% "Refreshing movie and show details in the new language: %1 / %2. Old details stay visible meanwhile."
                                return qsTrId("meta_refresh").arg(Fmt.count(done)).arg(Fmt.count(total));
                            }
                            color: Theme.colorTextSecondary
                            font.pixelSize: Theme.typeCaptionSize
                            wrapMode: Text.Wrap
                        }
                    }
                }
            }
        }
    }

    Item {
        width: 1
        height: Theme.space2
    }

    ToggleRow {
        objectName: "autoplayToggle"
        width: section.width
        visible: !!NextEpisode
        //% "Play the next episode automatically"
        text: qsTrId("autoplay_next")
        //% "When an episode ends, the next one starts after a 10-second countdown."
        description: qsTrId("autoplay_next_sub")
        checked: !!NextEpisode && NextEpisode.autoplay
        onClicked: NextEpisode.autoplay = !NextEpisode.autoplay
    }
}
