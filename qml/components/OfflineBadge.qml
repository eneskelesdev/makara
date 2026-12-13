// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Makara

// "Not connected" badge of an item whose folders are all offline (US-021; proto.css .badge-offline with the disk-off
// icon): drawn over the offline veil of posters, cards and episode rows.
Badge {
    objectName: "offlineBadge"
    variant: "offline"
    iconName: "unplug"
    //% "Not connected"
    text: qsTrId("not_connected")
}
