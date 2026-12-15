// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Makara

// What stays visible without the controls (proto.css .persist): a speed other than 1.0 and the A-B points.
Row {
    id: chips

    spacing: Theme.space2

    Chip {
        objectName: "speedChip"
        visible: Player.speedChipVisible
        iconName: "gauge"
        foreground: Theme.colorAccent
        borderColor: Theme.colorChipAccentBorder
        text: {
            Fmt.revision;
            return Fmt.speed(Player.speed);
        }
    }

    Chip {
        objectName: "abChip"
        visible: Player.abChipText !== ""
        iconName: "repeat"
        foreground: Theme.colorInfo
        borderColor: Theme.colorChipInfoBorder
        text: {
            //% "A: %1"
            const onlyA = qsTrId("ab_a_set");
            //% "%1 – %2"
            const range = qsTrId("ab_range");
            return Player.abB >= 0 ? range.arg(Fmt.clock(Player.abA)).arg(Fmt.clock(Player.abB)) : onlyA.arg(Fmt.clock(
                                                                                                                 Player.abA));
        }
    }

    component Chip: Rectangle {
        id: chip

        property string iconName: ""
        property string text: ""
        property color foreground: Theme.colorTextPrimary
        property color borderColor: Theme.colorPlayerBorder

        width: row.implicitWidth + 2 * Theme.chipPadding
        height: Theme.chipHeight
        radius: height / 2
        color: Theme.colorPlayerChrome
        border.width: Theme.borderWidth
        border.color: chip.borderColor
        Accessible.role: Accessible.StaticText
        Accessible.name: chip.text

        Row {
            id: row

            anchors.centerIn: parent
            spacing: Theme.playerControlGap

            AppIcon {
                anchors.verticalCenter: parent.verticalCenter
                name: chip.iconName
                size: Theme.iconSizeSm
                color: chip.foreground
            }

            AppText {
                anchors.verticalCenter: parent.verticalCenter
                text: chip.text
                color: chip.foreground
                font.pixelSize: Theme.typeCaptionSize
                font.weight: Theme.fontWeightSemibold
                font.features: {
                    "tnum": 1
                }
            }
        }
    }
}
