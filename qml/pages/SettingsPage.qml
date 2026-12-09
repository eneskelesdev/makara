// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Makara

// Settings (S-08). Until T-010 builds the page with its section navigation, the Library section (T-009) is the
// page's only content, whatever `section` asks for. Router.openSettings(section) sets section.
AppPage {
    id: page

    // general | library | tmdb | subtitles | about
    property string section: "general"
    readonly property alias librarySection: librarySection

    objectName: "settingsPage"
    //% "Settings"
    title: qsTrId("nav_settings")

    LibrarySection {
        id: librarySection

        width: Math.min(page.contentColumn.width, Theme.settingsContentMaxWidth)
    }
}
