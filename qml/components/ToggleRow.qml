// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts
import Makara

// Setting that is on or off (proto.css .toggle; S-10): label and caption with the switch on the right. Clicking
// anywhere on the row or Space / Enter emits clicked(); the owner changes `checked`.
ControlBase {
    id: row

    property string text: ""
    property string description: ""
    property bool checked: false

    implicitHeight: layout.implicitHeight + row.topPadding + row.bottomPadding
    padding: Theme.space5
    opacity: row.enabled ? 1 : Theme.opacityDisabled
    Accessible.role: Accessible.CheckBox
    Accessible.name: row.text
    Accessible.description: row.description
    Accessible.checkable: true
    Accessible.checked: row.checked

    background: Rectangle {
        radius: Theme.radiusMd
        color: Theme.colorBgSurface
        border.width: Theme.borderWidth
        border.color: row.hot ? Theme.colorBorderStrong : Theme.colorBorder

        FocusRing {
            radius: Theme.radiusMd
            shown: row.visualFocus
        }
    }

    contentItem: RowLayout {
        id: layout

        spacing: Theme.space4

        ColumnLayout {
            Layout.fillWidth: true
            spacing: Theme.space1

            AppText {
                objectName: "toggleLabel"
                Layout.fillWidth: true
                text: row.text
                font.weight: Theme.fontWeightSemibold
                wrapMode: Text.Wrap
            }

            AppText {
                objectName: "toggleDescription"
                Layout.fillWidth: true
                text: row.description
                visible: row.description !== ""
                color: Theme.colorTextTertiary
                font.pixelSize: Theme.typeCaptionSize
                wrapMode: Text.Wrap
            }
        }

        Rectangle {
            objectName: "toggleTrack"
            Layout.alignment: Qt.AlignVCenter
            implicitWidth: Theme.toggleWidth
            implicitHeight: Theme.toggleHeight
            radius: height / 2
            color: row.checked ? Theme.colorAccent : Theme.colorBgSurface3

            Rectangle {
                objectName: "toggleKnob"
                x: row.checked ? parent.width - width - Theme.toggleInset : Theme.toggleInset
                anchors.verticalCenter: parent.verticalCenter
                width: Theme.toggleKnobSize
                height: Theme.toggleKnobSize
                radius: width / 2
                color: row.checked ? Theme.colorTextOnAccent : Theme.colorTextSecondary

                Behavior on x {
                    NumberAnimation {
                        duration: Theme.motionFast
                    }
                }
            }
        }
    }
}
