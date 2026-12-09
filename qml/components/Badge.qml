// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Makara

// Status badge (proto.css .badge, .count): 20 px high, 11 px bold text, optional 12 px icon. Never upper-cased
// (Turkish İ/ı, docs/03-design.md). Variants: offline, watched, info, accent, danger, neutral, count (accent pill).
Rectangle {
    id: badge

    property string text: ""
    property string iconName: ""
    property string variant: "neutral"
    readonly property bool isCount: badge.variant === "count"
    readonly property color foreground: {
        switch (badge.variant) {
        case "offline":
            return Theme.colorOffline;
        case "watched":
            return Theme.colorSuccess;
        case "info":
            return Theme.colorInfo;
        case "accent":
            return Theme.colorAccent;
        case "danger":
            return Theme.colorDanger;
        case "count":
            return Theme.colorTextOnAccent;
        default:
            return Theme.colorTextSecondary;
        }
    }

    implicitHeight: Theme.badgeHeight
    implicitWidth: badge.isCount ? Math.max(Theme.badgeHeight, row.implicitWidth + 2 * Theme.countBadgePadding) :
                                   row.implicitWidth + 2 * Theme.space2
    radius: badge.isCount ? badge.height / 2 : Theme.radiusXs
    color: {
        switch (badge.variant) {
        case "offline":
            return Theme.colorOfflineBg;
        case "watched":
            return Theme.colorSuccessSubtle;
        case "info":
            return Theme.colorInfoSubtle;
        case "accent":
            return Theme.colorAccentSubtle;
        case "danger":
            return Theme.colorDangerSubtle;
        case "count":
            return Theme.colorAccent;
        default:
            return Theme.colorBgSurface3;
        }
    }
    Accessible.role: Accessible.StaticText
    Accessible.name: badge.text

    Row {
        id: row

        anchors.centerIn: parent
        spacing: Theme.space1

        AppIcon {
            anchors.verticalCenter: parent.verticalCenter
            name: badge.iconName
            size: Theme.iconSizeXs
            color: badge.foreground
            visible: badge.iconName !== ""
        }

        Text {
            objectName: "badgeText"
            anchors.verticalCenter: parent.verticalCenter
            text: badge.text
            color: badge.foreground
            font.family: Theme.fontFamilyUi
            font.pixelSize: Theme.typeBadgeSize
            font.weight: Theme.fontWeightBold
            lineHeight: Theme.typeBadgeLine
            lineHeightMode: Text.FixedHeight
        }
    }
}
