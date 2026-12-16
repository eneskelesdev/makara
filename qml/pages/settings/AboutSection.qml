// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import Makara

// Settings > About (S-08 "Hakkında"; US-025, ADR-009): name, version and licence, the attribution TMDB asks for (its
// own logo and its English sentence, in both languages), OpenSubtitles' once the build has it, and the open-source
// components of THIRD_PARTY.md.
Column {
    id: section

    property bool openSubtitles: About.openSubtitles
    readonly property alias licenseButton: licenseButton

    objectName: "aboutSection"
    spacing: Theme.space4
    Accessible.role: Accessible.Grouping
    //% "About"
    Accessible.name: qsTrId("set_about")

    AppText {
        objectName: "sectionTitle"
        width: section.width
        //% "About"
        text: qsTrId("set_about")
        font.pixelSize: Theme.typeH1Size
        font.weight: Theme.fontWeightBold
        lineHeight: Theme.typeH1Line
        lineHeightMode: Text.FixedHeight
    }

    Card {
        RowLayout {
            width: parent.width
            spacing: Theme.space4

            Wordmark {
                markSize: Theme.aboutMarkSize
                textSize: Theme.aboutWordmarkSize
            }

            AppText {
                objectName: "versionText"
                Layout.fillWidth: true
                //% "Version"
                text: [qsTrId("version"), About.version, "·", About.license].join(" ")
                color: Theme.colorTextTertiary
                font.pixelSize: Theme.typeCaptionSize
            }

            AppButton {
                id: licenseButton

                objectName: "licenseButton"
                variant: "ghost"
                size: "sm"
                iconName: "link"
                //% "Licence text"
                text: qsTrId("license_text")
                Accessible.description: About.licenseUrl.toString()
                onClicked: Qt.openUrlExternally(About.licenseUrl)
            }
        }
    }

    Card {
        CardTitle {
            //% "Data sources"
            text: qsTrId("data_sources")
        }

        RowLayout {
            width: parent.width
            spacing: Theme.space4

            Image {
                objectName: "tmdbLogo"
                Layout.preferredHeight: Theme.tmdbLogoHeight
                Layout.preferredWidth: implicitHeight > 0 ? Theme.tmdbLogoHeight * implicitWidth / implicitHeight : 0
                source: "qrc:/about/tmdb-logo.svg"
                sourceSize.height: Theme.tmdbLogoHeight * Screen.devicePixelRatio
                fillMode: Image.PreserveAspectFit
                Accessible.role: Accessible.Graphic
                //% "TMDB"
                Accessible.name: qsTrId("set_tmdb")
            }

            AppText {
                objectName: "tmdbAttribution"
                Layout.fillWidth: true
                text: "This product uses the TMDB API but is not endorsed or certified by TMDB." // i18n-allow: TMDB's own sentence, English in every language (US-025)
                font.pixelSize: Theme.typeLabelSize
                wrapMode: Text.Wrap
            }
        }

        RowLayout {
            objectName: "openSubtitlesAttribution"
            width: parent.width
            visible: section.openSubtitles
            spacing: Theme.space4

            Badge {
                text: "OpenSubtitles.com" // i18n-allow: a name
            }

            AppText {
                Layout.fillWidth: true
                //% "Subtitle search and download provided by OpenSubtitles.com."
                text: qsTrId("os_attr")
                color: Theme.colorTextSecondary
                font.pixelSize: Theme.typeLabelSize
                wrapMode: Text.Wrap
            }
        }
    }

    Card {
        CardTitle {
            //% "Open-source components"
            text: qsTrId("oss")
        }

        Repeater {
            objectName: "componentRepeater"
            model: About.components

            delegate: RowLayout {
                id: componentRow

                required property thirdPartyComponent modelData

                width: parent ? parent.width : 0
                spacing: Theme.space4
                Accessible.role: Accessible.StaticText
                Accessible.name: [componentRow.modelData.name, componentRow.modelData.license].join(", ")

                AppText {
                    objectName: "componentName"
                    Layout.preferredWidth: Theme.settingsDetailLabelWidth
                    Layout.alignment: Qt.AlignTop
                    text: componentRow.modelData.name
                    color: Theme.colorTextTertiary
                    font.pixelSize: Theme.typeLabelSize
                }

                AppText {
                    objectName: "componentLicense"
                    Layout.fillWidth: true
                    text: componentRow.modelData.license
                    font.pixelSize: Theme.typeLabelSize
                    wrapMode: Text.Wrap
                }
            }
        }

        AppText {
            width: parent.width
            topPadding: Theme.space1
            //% "Full licence texts are distributed with the app."
            text: qsTrId("oss_note")
            color: Theme.colorTextTertiary
            font.pixelSize: Theme.typeCaptionSize
            wrapMode: Text.Wrap
        }
    }

    component CardTitle: AppText {
        font.pixelSize: Theme.typeH3Size
        font.weight: Theme.fontWeightBold
    }

    // proto.css .card
    component Card: Rectangle {
        default property alias content: body.data

        width: section.width
        height: body.implicitHeight + 2 * Theme.space5
        radius: Theme.radiusMd
        color: Theme.colorBgSurface
        border.width: Theme.borderWidth
        border.color: Theme.colorBorder

        Column {
            id: body

            x: Theme.space5
            y: Theme.space5
            width: parent.width - 2 * Theme.space5
            spacing: Theme.space3
        }
    }
}
