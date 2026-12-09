// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Makara

// Movie / TV show grid (S-03) placeholder until T-019; genre grid (T-040) and search results (T-041) reuse it.
AppPage {
    id: page

    // movies | series | genre | search (Router.openBrowse)
    property string mode: "movies"
    // Genre name or search query.
    property string argument: ""

    objectName: "browsePage"
    title: {
        switch (page.mode) {
        case "series":
            //% "TV Shows"
            return qsTrId("nav_series");
        case "search":
            //% "Results for “%1”"
            return qsTrId("search_results_for").arg(page.argument);
        case "genre":
            return page.argument;
        default:
            //% "Movies"
            return qsTrId("nav_movies");
        }
    }

    EmptyState {
        width: page.contentColumn.width
        iconName: page.mode === "series" ? "tv" : "film"
        //% "Coming soon"
        title: qsTrId("placeholder_title")
        //% "This page is not ready yet; a later version of Makara fills it in."
        text: qsTrId("placeholder_text")
    }
}
