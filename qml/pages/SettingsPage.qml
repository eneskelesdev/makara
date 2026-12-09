// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Makara

// Settings (S-08) placeholder until T-010. Router.openSettings(section) sets section.
AppPage {
    id: page

    // general | library | tmdb | subtitles | about
    property string section: "general"

    objectName: "settingsPage"
    //% "Settings"
    title: qsTrId("nav_settings")

    EmptyState {
        width: page.contentColumn.width
        iconName: "settings-2"
        //% "Coming soon"
        title: qsTrId("placeholder_title")
        //% "This page is not ready yet; a later version of Makara fills it in."
        text: qsTrId("placeholder_text")
    }
}
