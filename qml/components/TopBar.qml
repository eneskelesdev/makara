// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Makara

// Sticky top bar of the browsing screens (docs/03-design.md "Bilgi mimarisi", s02-home): wordmark (-> Home), the
// sections, the library search and Settings. Transparent over a hero backdrop, solid once the page is
// scrolled (`solid`). Navigation goes through the Router singleton.
FocusScope {
    id: bar

    property bool solid: true
    property bool compact: false
    readonly property int gutter: bar.compact ? Theme.pageGutterSm : Theme.pageGutterLg
    property string activeTab: Router.activeTab
    property int unmatchedCount: 0
    readonly property alias statusPill: statusPill
    readonly property alias searchField: searchField

    // Esc, Down or Enter in the search field: the keyboard goes on in the page.
    signal searchLeft

    implicitHeight: Theme.topbarHeight
    Accessible.role: Accessible.ToolBar
    //% "Main navigation"
    Accessible.name: qsTrId("nav_label")

    Rectangle {
        anchors.fill: parent
        gradient: Theme.topbarFade
        visible: !bar.solid
    }

    Rectangle {
        objectName: "solidBackground"
        anchors.fill: parent
        color: Theme.colorTopbarSolid
        opacity: bar.solid ? 1 : 0

        Behavior on opacity {
            NumberAnimation {
                duration: Theme.motionBase
                easing.type: Theme.easeOut
            }
        }

        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: Theme.borderWidth
            color: Theme.colorBorder
        }
    }

    RowLayout {
        id: row

        anchors.fill: parent
        anchors.leftMargin: bar.gutter
        anchors.rightMargin: bar.gutter
        spacing: Theme.space6

        ControlBase {
            id: wordmark

            objectName: "wordmark"
            implicitWidth: wordmark.implicitContentWidth
            implicitHeight: wordmark.implicitContentHeight
            //% "Makara"
            Accessible.name: qsTrId("app_name")
            onClicked: Router.goHome()

            background: Item {
                FocusRing {
                    radius: Theme.radiusSm
                    shown: wordmark.visualFocus
                }
            }

            contentItem: Wordmark {}
        }

        Row {
            id: navRow

            spacing: Theme.space1

            NavTab {
                objectName: "navHome"
                //% "Home"
                text: qsTrId("nav_home")
                current: bar.activeTab === "home"
                onClicked: Router.goHome()
            }

            NavTab {
                objectName: "navMovies"
                //% "Movies"
                text: qsTrId("nav_movies")
                current: bar.activeTab === "movies"
                onClicked: Router.openBrowse("movies")
            }

            NavTab {
                objectName: "navSeries"
                //% "TV Shows"
                text: qsTrId("nav_series")
                current: bar.activeTab === "series"
                onClicked: Router.openBrowse("series")
            }

            NavTab {
                objectName: "navUnmatched"
                //% "Unmatched"
                text: qsTrId("nav_unmatched")
                current: bar.activeTab === "unmatched"
                count: bar.unmatchedCount
                //% "%Ln unmatched files"
                countDescription: qsTrId("unmatched_count", bar.unmatchedCount)
                onClicked: Router.openUnmatched()
            }
        }

        Item {
            Layout.fillWidth: true
        }

        SearchField {
            id: searchField

            objectName: "searchField"
            compact: bar.compact
            onLeaveRequested: bar.searchLeft()
        }

        IconButton {
            objectName: "navSettings"
            iconName: "settings-2"
            //% "Settings"
            text: qsTrId("nav_settings")
            ghost: true
            highlighted: bar.activeTab === "settings"
            onClicked: Router.openSettings()
        }
    }

    // Status pill while the library is scanned (US-003) or its details are fetched in another language (US-034), right before the search field in the free space after the
    // tabs (outside the RowLayout: it never squeezes the tabs; when the room is short it drops its bar, then elides).
    // Gone when the work ends; a scan goes first. There is no Library without an AppContext (tools, QML loaded on its own).
    Loader {
        id: statusPill

        readonly property real availableWidth: Math.max(0, searchField.x - (navRow.x + navRow.width) - 2 * Theme.space6)
        readonly property bool scanning: !!Library && Library.scanning

        objectName: "scanStatusPill"
        x: row.x + searchField.x - Theme.space6 - statusPill.width
        anchors.verticalCenter: parent.verticalCenter
        active: statusPill.scanning || (!!Matcher && Matcher.refreshState.running)
        visible: statusPill.active
        sourceComponent: statusPill.scanning ? scanPill : refreshPill

        Component {
            id: scanPill

            ScanStatusPill {
                scanState: Library.scanState
                availableWidth: statusPill.availableWidth
            }
        }

        Component {
            id: refreshPill

            StatusPill {
                objectName: "refreshPill"
                availableWidth: statusPill.availableWidth
                done: Matcher.refreshState.done
                total: Matcher.refreshState.total
                shortText: {
                    Fmt.revision;
                    return [Fmt.count(done), Fmt.count(total)].join(" / "); // i18n-allow: numbers only
                }
                text: {
                    Fmt.revision;
                    //% "Refreshing details %1 / %2"
                    return qsTrId("meta_refresh_pill").arg(Fmt.count(done)).arg(Fmt.count(total));
                }
            }
        }
    }
}
