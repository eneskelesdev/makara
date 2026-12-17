// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import Makara

// Side panel "Subtitles & audio" (proto.css .side-panel, US-013, US-014): 400 px on the right, over the picture (the
// video keeps its size). Tabs: subtitles ("Off", every track, load from a file, delay) and audio.
FocusScope {
    id: panel

    property bool open: false
    // "subs" | "audio"
    property string tab: "subs"
    // "Search online" (OnlineSubtitlePanel) is offered.
    property bool onlineSearchAvailable: false
    readonly property bool typing: delay.typing

    signal closeRequested
    signal loadFromFileRequested
    signal searchOnlineRequested

    objectName: "trackPanel"
    width: Theme.sidePanelWidth
    visible: panel.open
    Accessible.role: Accessible.Pane
    Accessible.name: title.text
    onOpenChanged: {
        if (panel.open)
        (panel.tab === "subs" ? subsTab : audioTab).forceActiveFocus(Qt.PopupFocusReason);
    }

    Rectangle {
        anchors.fill: parent
        color: Theme.colorPlayerPanel

        Rectangle {
            width: Theme.borderWidth
            height: parent.height
            color: Theme.colorPlayerBorder
        }
    }

    // Nothing behind the panel reacts to the mouse.
    MouseArea {
        anchors.fill: parent
        hoverEnabled: true
    }

    AppText {
        id: title

        anchors.left: parent.left
        anchors.leftMargin: Theme.space5
        anchors.right: closeButton.left
        anchors.verticalCenter: closeButton.verticalCenter
        //% "Subtitles & audio"
        text: qsTrId("subs_audio")
        font.pixelSize: Theme.typeH3Size
        font.weight: Theme.fontWeightSemibold
    }

    IconButton {
        id: closeButton

        objectName: "panelClose"
        anchors.right: parent.right
        anchors.rightMargin: Theme.space4
        anchors.top: parent.top
        anchors.topMargin: Theme.space4
        iconName: "x"
        //% "Close"
        text: qsTrId("close")
        ghost: true
        size: Theme.playerIconButtonSize
        onClicked: panel.closeRequested()
    }

    Row {
        id: tabs

        anchors.left: parent.left
        anchors.leftMargin: Theme.space4
        anchors.top: closeButton.bottom
        anchors.topMargin: Theme.space3
        spacing: Theme.space1

        PanelTab {
            id: subsTab

            objectName: "tabSubs"
            //% "Subtitles"
            readonly property string name: qsTrId("subtitles")
            //% "%1 (%2)"
            label: qsTrId("with_shortcut").arg(subsTab.name).arg("S")
            current: panel.tab === "subs"
            onClicked: panel.tab = "subs"
        }

        PanelTab {
            id: audioTab

            objectName: "tabAudio"
            //% "Audio"
            readonly property string name: qsTrId("audio")
            label: qsTrId("with_shortcut").arg(audioTab.name).arg("A")
            current: panel.tab === "audio"
            onClicked: panel.tab = "audio"
        }
    }

    Rectangle {
        id: separator

        anchors.top: tabs.bottom
        width: parent.width
        height: Theme.borderWidth
        color: Theme.colorPlayerBorder
    }

    Flickable {
        id: flickable

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: separator.bottom
        anchors.bottom: parent.bottom
        contentHeight: body.height + Theme.space3 + Theme.space4
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        Column {
            id: body

            x: Theme.space4
            y: Theme.space3
            width: flickable.width - 2 * Theme.space4
            spacing: Theme.panelSectionGap

            Column {
                objectName: "subtitleList"
                width: parent.width
                visible: panel.tab === "subs"

                Repeater {
                    model: TrackListModel {
                        player: Player
                        type: TrackListModel.Subtitle
                    }

                    delegate: TrackItem {
                        objectName: "subtitle_" + trackId
                        onClicked: Player.selectSubtitle(trackId)
                    }
                }
            }

            Column {
                objectName: "audioList"
                width: parent.width
                visible: panel.tab === "audio"

                Repeater {
                    model: TrackListModel {
                        player: Player
                        type: TrackListModel.Audio
                    }

                    delegate: TrackItem {
                        objectName: "audio_" + trackId
                        onClicked: Player.selectAudio(trackId)
                    }
                }
            }

            Row {
                id: sources

                readonly property real buttonWidth: searchButton.visible ? (width - spacing) / 2 : width

                width: parent.width
                spacing: Theme.space2
                visible: panel.tab === "subs"

                AppButton {
                    objectName: "loadFromFile"
                    width: sources.buttonWidth
                    size: "sm"
                    iconName: "file-up"
                    //% "Load from file"
                    text: qsTrId("load_from_file")
                    onClicked: panel.loadFromFileRequested()
                }

                AppButton {
                    id: searchButton

                    objectName: "searchOnline"
                    width: sources.buttonWidth
                    size: "sm"
                    iconName: "globe"
                    visible: panel.onlineSearchAvailable
                    //% "Search online"
                    text: qsTrId("search_online")
                    onClicked: panel.searchOnlineRequested()
                }
            }

            SubDelayControl {
                id: delay

                width: parent.width
                visible: panel.tab === "subs"
            }
        }
    }

    component PanelTab: ControlBase {
        id: tabButton

        property string label: ""
        property bool current: false

        implicitHeight: Theme.panelTabHeight
        implicitWidth: tabText.implicitWidth + 2 * Theme.space3
        Accessible.role: Accessible.PageTab
        Accessible.name: tabButton.label
        Accessible.checked: tabButton.current

        background: Item {
            Rectangle {
                anchors.bottom: parent.bottom
                width: parent.width
                height: Theme.focusRingWidth
                color: Theme.colorAccent
                visible: tabButton.current
            }

            FocusRing {
                radius: Theme.radiusSm
                shown: tabButton.visualFocus
            }
        }

        contentItem: Item {
            AppText {
                id: tabText

                anchors.centerIn: parent
                text: tabButton.label
                color: tabButton.current ? Theme.colorTextPrimary : Theme.colorTextSecondary
                font.pixelSize: Theme.typeLabelSize
                font.weight: Theme.fontWeightSemibold
            }
        }
    }

    component TrackItem: ControlBase {
        id: item

        required property int trackId
        required property string name
        required property string detail
        required property bool current

        width: parent ? parent.width : 0
        implicitHeight: Math.max(Theme.trackItemHeight, texts.implicitHeight + 2 * Theme.playerControlGap)
        Accessible.role: Accessible.RadioButton
        Accessible.name: item.name
        Accessible.description: item.detail
        Accessible.checkable: true
        Accessible.checked: item.current

        background: Rectangle {
            radius: Theme.radiusSm
            color: item.current ? Theme.colorAccentSubtle : item.hot ? Theme.colorHoverOverlay : "transparent"

            FocusRing {
                radius: parent.radius
                shown: item.visualFocus
            }
        }

        contentItem: Item {
            AppIcon {
                id: check

                x: Theme.trackItemPadding
                anchors.verticalCenter: parent.verticalCenter
                name: item.current ? "check" : ""
                size: Theme.iconSizeSm
                color: Theme.colorAccent
            }

            Column {
                id: texts

                anchors.left: check.right
                anchors.leftMargin: Theme.trackItemPadding
                anchors.right: parent.right
                anchors.rightMargin: Theme.trackItemPadding
                anchors.verticalCenter: parent.verticalCenter

                AppText {
                    objectName: "trackName"
                    width: parent.width
                    text: item.name
                    color: item.current ? Theme.colorAccent : Theme.colorTextPrimary
                    font.pixelSize: Theme.typeLabelSize
                }

                AppText {
                    objectName: "trackDetail"
                    width: parent.width
                    visible: text !== ""
                    text: item.detail
                    color: Theme.colorTextTertiary
                    font.pixelSize: Theme.typeCaptionSize
                }
            }
        }
    }
}
