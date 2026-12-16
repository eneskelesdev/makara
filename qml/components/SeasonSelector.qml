// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import Makara

// Season select of the series page (s05-series .season-bar .select): a pill with the shown season, opening the list of
// the seasons on disk with their episode counts; season 0 is "Specials", last. Keyboard like SortMenu: Enter / Return /
// Space open, Up / Down move, Enter chooses, Esc closes.
ControlBase {
    id: control

    // SeriesDetailModel.seasons: [{ season, episodeCount, watchedCount, specials }]
    property var seasons: []
    property int currentSeason: -1
    readonly property alias menu: menu
    readonly property string currentText: control.seasonName(control.currentSeason)

    signal seasonSelected(int season)

    function seasonName(season: int): string {
        Fmt.revision;
        if (season === 0) {
            //% "Specials"
            return qsTrId("specials");
        }
        //% "Season %1"
        return season > 0 ? qsTrId("season_n").arg(Fmt.count(season)) : "";
    }

    implicitWidth: control.leftPadding + row.implicitWidth + control.rightPadding
    implicitHeight: Theme.controlHeight
    leftPadding: Theme.selectPaddingLeft
    rightPadding: Theme.selectPaddingRight
    Accessible.role: Accessible.ComboBox
    Accessible.name: control.currentText
    onClicked: {
        menu.openedByKeyboard = control.visualFocus;
        menu.popup(control, 0, control.height + Theme.space2);
        menu.currentIndex = control.seasons.findIndex(entry => entry.season === control.currentSeason);
    }

    background: Rectangle {
        radius: height / 2
        color: Theme.colorBgSurface
        border.width: Theme.borderWidth
        border.color: control.hot || menu.visible ? Theme.colorBorderStrong : Theme.colorBorder

        FocusRing {
            radius: parent.height / 2
            shown: control.visualFocus
        }
    }

    contentItem: Item {
        Row {
            id: row

            anchors.verticalCenter: parent.verticalCenter
            spacing: Theme.selectGap

            AppText {
                objectName: "seasonText"
                anchors.verticalCenter: parent.verticalCenter
                text: control.currentText
                font.pixelSize: Theme.typeLabelSize
                font.weight: Theme.fontWeightSemibold
            }

            AppIcon {
                anchors.verticalCenter: parent.verticalCenter
                name: "chevron-down"
                size: Theme.iconSizeSm
                color: Theme.colorTextSecondary
            }
        }
    }

    ContextMenu {
        id: menu

        property bool openedByKeyboard: false

        objectName: "seasonMenu"
        // A show with many seasons: the list stays in the window and scrolls.
        margins: Theme.space2
        actions: control.seasons.map(entry => ({
                                                   "id": String(entry.season),
                                                   "text": control.seasonName(entry.season),
                                                   "current": entry.season === control.currentSeason,
                                                   //% "%Ln episodes"
                                                   "hint": qsTrId("ep_count", entry.episodeCount)
                                               }))
        // Later: the choice changes `actions`, which rebuilds the items, this one included.
        onTriggered: actionId => Qt.callLater(control.seasonSelected, Number(actionId))
        onClosed: {
            if (menu.openedByKeyboard && control.activeFocus)
            control.focusReason = Qt.TabFocusReason;
        }
    }
}
