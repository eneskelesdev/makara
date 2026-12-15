// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import Makara

// Speed presets above the speed button (proto.css .p-menu, US-011). The head shows the current speed, also one that is
// no preset (1.3x: nothing is checked then). Up / Down move, Enter / Return / Space choose, Esc closes.
T.Popup {
    id: menu

    readonly property var presets: [0.5, 0.75, 1.0, 1.25, 1.5, 2.0]

    function moveFocus(step: int) {
        let row = -1;
        for (let i = 0; i < items.count; ++i) {
            if (items.itemAt(i).activeFocus)
                row = i;
        }
        row = row < 0 ? (step > 0 ? 0 : items.count - 1) : (row + step + items.count) % items.count;
        items.itemAt(row).forceActiveFocus(Qt.TabFocusReason);
    }

    objectName: "speedMenu"
    x: parent ? parent.width - menu.width : 0
    y: -menu.height - Theme.playerMenuGap
    width: Theme.playerMenuWidth
    implicitHeight: menu.contentItem.implicitHeight + menu.topPadding + menu.bottomPadding
    padding: Theme.space2
    focus: true
    closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutsideParent
    onOpened: {
        const current = menu.presets.indexOf(Player.speed);
        items.itemAt(Math.max(0, current)).forceActiveFocus(Qt.PopupFocusReason);
    }

    background: Rectangle {
        radius: Theme.radiusMd
        color: Theme.colorOsdBg
        border.width: Theme.borderWidth
        border.color: Theme.colorPlayerBorder
    }

    contentItem: Column {
        Keys.onUpPressed: menu.moveFocus(-1)
        Keys.onDownPressed: menu.moveFocus(1)
        // The player's own shortcuts are blocked while the menu is open.
        Keys.onPressed: event => {
            event.accepted = true;
            if (event.key === Qt.Key_BracketLeft)
            Player.speedStep(-1);
            else if (event.key === Qt.Key_BracketRight)
            Player.speedStep(1);
            else if (event.key === Qt.Key_Backspace)
            Player.resetSpeed();
            else
            event.accepted = false;
        }

        Item {
            width: parent.width
            height: Theme.menuItemHeight

            AppText {
                anchors.left: parent.left
                anchors.leftMargin: Theme.chipPadding
                anchors.verticalCenter: parent.verticalCenter
                //% "Speed"
                text: qsTrId("speed")
                font.pixelSize: Theme.typeLabelSize
                font.weight: Theme.fontWeightSemibold
            }

            AppText {
                objectName: "speedMenuValue"
                anchors.right: parent.right
                anchors.rightMargin: Theme.chipPadding
                anchors.verticalCenter: parent.verticalCenter
                text: {
                    Fmt.revision;
                    return Fmt.speed(Player.speed);
                }
                color: Theme.colorTextSecondary
                font.pixelSize: Theme.typeCaptionSize
            }
        }

        Repeater {
            id: items

            model: menu.presets

            ControlBase {
                id: entry

                required property int index
                required property real modelData
                readonly property bool current: Player.speed === entry.modelData
                readonly property string speedText: {
                    Fmt.revision;
                    return Fmt.speed(entry.modelData);
                }

                objectName: "speedOption_" + entry.index
                width: parent ? parent.width : 0
                implicitHeight: Theme.menuItemHeight
                Accessible.role: Accessible.RadioButton
                Accessible.name: entry.speedText
                Accessible.checkable: true
                Accessible.checked: entry.current
                onClicked: {
                    Player.setSpeed(entry.modelData);
                    menu.close();
                }

                background: Rectangle {
                    radius: Theme.radiusSm
                    color: entry.hot || entry.activeFocus ? Theme.colorHoverOverlay : "transparent"

                    FocusRing {
                        radius: parent.radius
                        shown: entry.visualFocus
                    }
                }

                contentItem: Item {
                    AppIcon {
                        id: check

                        x: Theme.chipPadding
                        anchors.verticalCenter: parent.verticalCenter
                        name: entry.current ? "check" : ""
                        size: Theme.iconSizeSm
                        color: Theme.colorAccent
                    }

                    AppText {
                        anchors.left: check.right
                        anchors.leftMargin: Theme.chipPadding
                        anchors.verticalCenter: parent.verticalCenter
                        text: entry.speedText
                        color: entry.current ? Theme.colorAccent : Theme.colorTextPrimary
                        font.pixelSize: Theme.typeLabelSize
                    }

                    AppText {
                        anchors.right: parent.right
                        anchors.rightMargin: Theme.chipPadding
                        anchors.verticalCenter: parent.verticalCenter
                        visible: entry.modelData === 1
                        //% "Normal"
                        text: qsTrId("normal")
                        color: Theme.colorTextTertiary
                        font.pixelSize: Theme.typeCaptionSize
                    }
                }
            }
        }

        Item {
            width: parent.width
            height: 2 * Theme.playerControlGap + Theme.borderWidth

            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width
                height: Theme.borderWidth
                color: Theme.colorPlayerBorder
            }
        }

        AppText {
            width: parent.width
            leftPadding: Theme.chipPadding
            rightPadding: Theme.chipPadding
            bottomPadding: Theme.space1
            //% "[ and ] change by 0.1 · Backspace: 1.0x"
            text: qsTrId("speed_keys_hint")
            color: Theme.colorTextSecondary
            font.pixelSize: Theme.typeCaptionSize
            wrapMode: Text.Wrap
        }
    }
}
