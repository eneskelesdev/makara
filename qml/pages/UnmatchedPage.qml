// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Makara

// Unmatched files (S-07) placeholder until T-029.
AppPage {
    id: page

    objectName: "unmatchedPage"
    //% "Unmatched"
    title: qsTrId("nav_unmatched")

    EmptyState {
        width: page.contentColumn.width
        iconName: "file-question-mark"
        //% "Coming soon"
        title: qsTrId("placeholder_title")
        //% "This page is not ready yet; a later version of Makara fills it in."
        text: qsTrId("placeholder_text")
    }
}
