// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import Makara

// Settings (S-08): one page with a section navigation on the left (Genel · Kütüphane · TMDB · Altyazılar · Hakkında)
// and the current section on the right. Router.openSettings(section) opens the page on a section; with the page
// already open it only switches the section (Router.settingsSectionChanged), so the page object stays. Sections not
// built yet (Subtitles T-038, About T-035) show a placeholder.
AppPage {
    id: page

    // general | library | tmdb | subtitles | about
    property string section: "general"
    readonly property alias generalSection: generalSection
    readonly property alias librarySection: librarySection
    readonly property alias tmdbSection: tmdbSection
    readonly property alias navigation: navigation

    objectName: "settingsPage"
    //% "Settings"
    title: qsTrId("nav_settings")
    // The heading sits in the section navigation (s08-settings .s-nav h1).
    titleVisible: false
    // A new section starts at its top.
    onSectionChanged: page.flickable.contentY = 0

    Connections {
        function onSettingsSectionChanged(section: string) {
            page.section = section;
        }

        target: Router
    }

    Row {
        width: page.contentColumn.width
        spacing: Theme.space3 + Theme.space6

        // proto.css .s-nav
        Column {
            id: navigation

            objectName: "settingsNavigation"
            width: Theme.settingsNavWidth
            Accessible.role: Accessible.PageTabList
            Accessible.name: page.title

            AppText {
                objectName: "settingsHeading"
                width: navigation.width - Theme.space3
                x: Theme.space3
                bottomPadding: Theme.space4
                text: page.title
                font.pixelSize: Theme.typeH2Size
                font.weight: Theme.fontWeightBold
                lineHeight: Theme.typeH2Line
                lineHeightMode: Text.FixedHeight
            }

            NavItem {
                objectName: "navGeneral"
                key: "general"
                iconName: "globe"
                //% "General"
                text: qsTrId("set_general")
            }

            NavItem {
                objectName: "navLibrary"
                key: "library"
                iconName: "folder"
                //% "Library"
                text: qsTrId("set_library")
            }

            NavItem {
                objectName: "navTmdb"
                key: "tmdb"
                iconName: "key"
                //% "TMDB"
                text: qsTrId("set_tmdb")
            }

            NavItem {
                objectName: "navSubtitles"
                key: "subtitles"
                iconName: "captions"
                //% "Subtitles"
                text: qsTrId("set_subs")
            }

            NavItem {
                objectName: "navAbout"
                key: "about"
                iconName: "info"
                //% "About"
                text: qsTrId("set_about")
            }
        }

        // proto.css .s-main
        Column {
            id: main

            objectName: "settingsMain"
            width: Math.min(page.contentColumn.width - navigation.width - parent.spacing, Theme.settingsContentMaxWidth)

            GeneralSection {
                id: generalSection

                width: main.width
                visible: page.section === "general"
            }

            LibrarySection {
                id: librarySection

                width: main.width
                visible: page.section === "library"
            }

            TmdbSection {
                id: tmdbSection

                width: main.width
                visible: page.section === "tmdb"
            }

            PlaceholderSection {
                objectName: "subtitlesSection"
                key: "subtitles"
                //% "Subtitles"
                title: qsTrId("set_subs")
            }

            PlaceholderSection {
                objectName: "aboutSection"
                key: "about"
                //% "About"
                title: qsTrId("set_about")
            }
        }
    }

    // Section link of the navigation (proto.css .s-nav a): icon + label; the current one has a raised background and
    // an accent bar on the left.
    component NavItem: ControlBase {
        id: item

        required property string key
        property string iconName: ""
        property string text: ""
        readonly property bool current: page.section === item.key

        function focusNeighbour(forward: bool) {
            const next = item.nextItemInFocusChain(forward);
            if (next && next.parent === navigation)
                next.forceActiveFocus(forward ? Qt.TabFocusReason : Qt.BacktabFocusReason);
        }

        width: navigation.width
        implicitHeight: Theme.settingsNavItemHeight
        leftPadding: Theme.space3
        rightPadding: Theme.space3
        Accessible.role: Accessible.PageTab
        Accessible.name: item.text
        Accessible.selected: item.current
        // Up / Down move between the section links (and stop at both ends).
        Keys.onUpPressed: item.focusNeighbour(false)
        Keys.onDownPressed: item.focusNeighbour(true)
        onClicked: Router.openSettings(item.key)

        background: Rectangle {
            radius: Theme.radiusSm
            color: item.current ? Theme.colorBgSurface2 : item.hot ? Theme.colorBgSurface : "transparent"

            Rectangle {
                objectName: "currentIndicator"
                width: Theme.settingsNavIndicatorWidth
                height: parent.height
                color: Theme.colorAccent
                visible: item.current
            }

            FocusRing {
                radius: Theme.radiusSm
                shown: item.visualFocus
            }
        }

        contentItem: Row {
            spacing: Theme.settingsNavIconGap

            AppIcon {
                anchors.verticalCenter: parent.verticalCenter
                name: item.iconName
                size: Theme.iconSizeSm
                color: item.current || item.hot ? Theme.colorTextPrimary : Theme.colorTextSecondary
            }

            AppText {
                anchors.verticalCenter: parent.verticalCenter
                width: Math.min(implicitWidth, item.availableWidth - Theme.iconSizeSm - parent.spacing)
                text: item.text
                color: item.current || item.hot ? Theme.colorTextPrimary : Theme.colorTextSecondary
                font.pixelSize: Theme.typeLabelSize
                font.weight: Theme.fontWeightMedium
            }
        }
    }

    // A section that a later task builds: its title and the "coming soon" empty state.
    component PlaceholderSection: Column {
        id: placeholder

        required property string key
        property string title: ""

        width: main.width
        visible: page.section === placeholder.key
        spacing: Theme.space6
        Accessible.role: Accessible.Grouping
        Accessible.name: placeholder.title

        AppText {
            objectName: "sectionTitle"
            width: placeholder.width
            text: placeholder.title
            font.pixelSize: Theme.typeH1Size
            font.weight: Theme.fontWeightBold
            lineHeight: Theme.typeH1Line
            lineHeightMode: Text.FixedHeight
        }

        EmptyState {
            width: placeholder.width
            iconName: "file-question-mark"
            //% "Coming soon"
            title: qsTrId("placeholder_title")
            //% "This page is not ready yet; a later version of Makara fills it in."
            text: qsTrId("placeholder_text")
        }
    }
}
