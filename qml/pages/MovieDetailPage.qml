// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Makara

// Movie details (S-04) placeholder until T-020. Router.openMovie(id) sets itemId.
AppPage {
    id: page

    // Library id of the movie (Router.openMovie).
    property real itemId: 0

    objectName: "moviePage"
    //% "Movie"
    title: qsTrId("movie")

    EmptyState {
        width: page.contentColumn.width
        iconName: "film"
        //% "Coming soon"
        title: qsTrId("placeholder_title")
        //% "This page is not ready yet; a later version of Makara fills it in."
        text: qsTrId("placeholder_text")
    }
}
