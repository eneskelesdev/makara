// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Makara

// TV show details (S-05) placeholder until T-021. Router.openSeries(id) sets itemId.
AppPage {
    id: page

    // Library id of the show (Router.openSeries).
    property real itemId: 0

    objectName: "seriesPage"
    //% "TV show"
    title: qsTrId("series")

    EmptyState {
        width: page.contentColumn.width
        iconName: "tv"
        //% "Coming soon"
        title: qsTrId("placeholder_title")
        //% "This page is not ready yet; a later version of Makara fills it in."
        text: qsTrId("placeholder_text")
    }
}
