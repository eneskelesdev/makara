// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts
import Makara

// Radio option row (proto.css .radio-row; S-10 "radio satırı"): bordered row with a radio circle, a semibold label
// and an optional caption below it. The checked row gets the accent border and accent-subtle background. Clicking or
// Space / Enter emits clicked(); the owner sets `checked` (one choice per
// RadioGroup, whose only Tab stop is the checked row).
ControlBase {
    id: row

    property string text: ""
    property string description: ""
    property bool checked: false

    focusPolicy: row.checked ? Qt.TabFocus : Qt.NoFocus
    implicitHeight: layout.implicitHeight + row.topPadding + row.bottomPadding
    leftPadding: Theme.radioRowPaddingH
    rightPadding: Theme.radioRowPaddingH
    topPadding: Theme.space3
    bottomPadding: Theme.space3
    opacity: row.enabled ? 1 : Theme.opacityDisabled
    Accessible.role: Accessible.RadioButton
    Accessible.name: row.text
    Accessible.description: row.description
    Accessible.checkable: true
    Accessible.checked: row.checked

    background: Rectangle {
        radius: Theme.radiusMd
        color: row.checked ? Theme.colorAccentSubtle : "transparent"
        border.width: Theme.borderWidth
        border.color: row.checked ? Theme.colorAccent : row.hot ? Theme.colorBorderStrong : Theme.colorBorder

        Behavior on border.color {
            ColorAnimation {
                duration: Theme.motionFast
            }
        }

        FocusRing {
            radius: Theme.radiusMd
            shown: row.visualFocus
        }
    }

    contentItem: RowLayout {
        id: layout

        spacing: Theme.space3

        Rectangle {
            objectName: "radioMark"
            Layout.alignment: Qt.AlignVCenter
            implicitWidth: Theme.radioSize
            implicitHeight: Theme.radioSize
            radius: width / 2
            color: "transparent"
            border.width: Theme.radioBorderWidth
            border.color: row.checked ? Theme.colorAccent : Theme.colorBorderStrong

            Rectangle {
                objectName: "radioDot"
                anchors.centerIn: parent
                width: Theme.radioDotSize
                height: Theme.radioDotSize
                radius: width / 2
                color: Theme.colorAccent
                visible: row.checked
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0

            AppText {
                objectName: "radioLabel"
                Layout.fillWidth: true
                text: row.text
                font.weight: Theme.fontWeightSemibold
            }

            AppText {
                objectName: "radioDescription"
                Layout.fillWidth: true
                text: row.description
                visible: row.description !== ""
                color: Theme.colorTextTertiary
                font.pixelSize: Theme.typeCaptionSize
                wrapMode: Text.Wrap
            }
        }
    }
}
