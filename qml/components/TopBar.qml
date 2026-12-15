// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Makara

// Sticky top bar of the browsing screens (docs/03-design.md "Bilgi mimarisi", s02-home): wordmark (-> Home), the
// sections, the search field's place (T-041) and Settings. Transparent over a hero backdrop, solid once the page is
// scrolled (`solid`). Navigation goes through the Router singleton.
FocusScope {
    id: bar

    property bool solid: true
    property bool compact: false
    readonly property int gutter: bar.compact ? Theme.pageGutterSm : Theme.pageGutterLg
    property string activeTab: Router.activeTab
    property int unmatchedCount: 0
    readonly property alias statusPill: statusPill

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

            contentItem: Row {
                spacing: Theme.space2

                Rectangle {
                    anchors.verticalCenter: parent.verticalCenter
                    width: Theme.wordmarkMarkSize
                    height: Theme.wordmarkMarkSize
                    radius: width / 2
                    color: "transparent"
                    border.width: Theme.wordmarkMarkStroke
                    border.color: Theme.colorAccent

                    Rectangle {
                        anchors.fill: parent
                        anchors.margins: Theme.wordmarkMarkInset
                        radius: width / 2
                        color: Theme.colorAccent
                    }
                }

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    //% "Makara"
                    text: qsTrId("app_name")
                    color: Theme.colorTextPrimary
                    font.family: Theme.fontFamilyUi
                    font.pixelSize: Theme.wordmarkSize
                    font.weight: Theme.fontWeightBlack
                    font.letterSpacing: Theme.letterSpacingWordmark
                }
            }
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
                //% "%n unmatched files"
                countDescription: qsTrId("unmatched_count", bar.unmatchedCount)
                onClicked: Router.openUnmatched()
            }
        }

        Item {
            Layout.fillWidth: true
        }

        // Place of the search field; T-041 makes it work (Ctrl+F, results).
        Rectangle {
            id: searchField

            objectName: "searchField"
            Layout.preferredWidth: bar.compact ? Theme.searchWidthSm : Theme.searchWidth
            Layout.preferredHeight: Theme.searchHeight
            radius: height / 2
            color: Theme.colorSearchBg
            border.width: Theme.borderWidth
            border.color: Theme.colorBorder
            Accessible.role: Accessible.EditableText
            //% "Search library"
            Accessible.name: qsTrId("search_label")

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: Theme.space3
                anchors.rightMargin: Theme.space3
                spacing: Theme.space2

                AppIcon {
                    name: "search"
                    size: Theme.iconSizeSm
                    color: Theme.colorTextSecondary
                }

                AppText {
                    Layout.fillWidth: true
                    //% "Search movies or shows"
                    text: qsTrId("search_ph")
                    color: Theme.colorTextTertiary
                    font.pixelSize: Theme.typeLabelSize
                }

                Rectangle {
                    Layout.preferredWidth: shortcutHint.implicitWidth + 2 * Theme.space1
                    Layout.preferredHeight: shortcutHint.implicitHeight
                    radius: Theme.radiusXs
                    color: "transparent"
                    border.width: Theme.borderWidth
                    border.color: Theme.colorBorder
                    visible: !bar.compact

                    Text {
                        id: shortcutHint

                        anchors.centerIn: parent
                        //% "Ctrl F"
                        text: qsTrId("search_shortcut_hint")
                        color: Theme.colorTextTertiary
                        font.family: Theme.fontFamilyUi
                        font.pixelSize: Theme.typeBadgeSize
                    }
                }
            }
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
