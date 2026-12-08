// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Makara

// Text button of the spike player page (T-005). T-008 / T-023 replace it with the icon buttons of the design.
// Activated by click, Enter or Return (Space stays play/pause, US-009).
Rectangle {
    id: control

    property string text: ""

    signal clicked

    implicitHeight: Theme.playerIconButtonSize
    implicitWidth: Math.max(implicitHeight, label.implicitWidth + 2 * Theme.space4)
    radius: Theme.radiusSm
    color: mouseArea.pressed ? Theme.colorBgSurface3 : (mouseArea.containsMouse ? Theme.colorBgSurface2 :
                                                                                  Theme.colorPlayerChrome)

    border.width: control.activeFocus ? Theme.focusRingWidth : 0
    border.color: Theme.focusRingColor
    activeFocusOnTab: true

    Accessible.role: Accessible.Button
    Accessible.name: control.text
    Accessible.onPressAction: control.clicked()
    Keys.onReturnPressed: control.clicked()
    Keys.onEnterPressed: control.clicked()

    Text {
        id: label

        anchors.centerIn: parent
        text: control.text
        color: Theme.colorTextPrimary
        font.family: Theme.fontFamilyUi
        font.pixelSize: Theme.typeLabelSize
        font.weight: Theme.fontWeightMedium
    }

    MouseArea {
        id: mouseArea

        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: control.clicked()
    }
}
