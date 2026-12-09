// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Makara

// Pill button (docs/03-design.md "Buton", proto.css .btn). Variants: primary (at most one per surface), secondary,
// outline, ghost, danger; sizes sm 32 / md 40 / lg 48. States: hover, pressed (scale 0.97), keyboard focus ring,
// disabled (enabled: false, 40 % opacity, no clicks), loading (spinner in place of the icon, no clicks, not dimmed).
ControlBase {
    id: control

    property string text: ""
    // Lucide icon shown before the text (assets/icons).
    property string iconName: ""
    property string variant: "secondary"
    property string size: "md"

    readonly property color foreground: {
        switch (control.variant) {
        case "primary":
            return Theme.colorTextOnAccent;
        case "danger":
            return Theme.colorDanger;
        default:
            return Theme.colorTextPrimary;
        }
    }

    implicitHeight: {
        switch (control.size) {
        case "sm":
            return Theme.controlHeightSm;
        case "lg":
            return Theme.controlHeightLg;
        default:
            return Theme.controlHeight;
        }
    }
    implicitWidth: control.implicitContentWidth + control.leftPadding + control.rightPadding
    horizontalPadding: {
        switch (control.size) {
        case "sm":
            return Theme.buttonPaddingSm;
        case "lg":
            return Theme.buttonPaddingLg;
        default:
            return Theme.buttonPaddingMd;
        }
    }
    opacity: control.enabled ? 1 : Theme.opacityDisabled
    scale: control.pressed && control.interactive ? Theme.pressScale : 1
    Accessible.name: control.text

    Behavior on scale {
        NumberAnimation {
            duration: Theme.motionFast
            easing.type: Theme.easeOut
        }
    }

    background: Rectangle {
        radius: height / 2
        color: {
            switch (control.variant) {
            case "primary":
                return control.pressed && control.interactive ? Theme.colorAccentPressed : control.hot
                                                                ? Theme.colorAccentHover : Theme.colorAccent;
            case "outline":
                return "transparent";
            case "ghost":
                return control.hot ? Theme.colorHoverOverlay : "transparent";
            case "danger":
                return control.hot ? Theme.colorDangerHover : Theme.colorDangerSubtle;
            default:
                return control.hot ? Theme.colorControlSecondaryHover : Theme.colorControlSecondary;
            }
        }
        border.width: control.variant === "outline" || control.variant === "danger" ? Theme.borderWidth : 0
        border.color: control.variant === "danger" ? Theme.colorDangerBorder : control.hot ? Theme.colorTextSecondary :
                                                                                             Theme.colorBorderStrong

        Behavior on color {
            ColorAnimation {
                duration: Theme.motionFast
            }
        }

        FocusRing {
            radius: parent.height / 2
            shown: control.visualFocus
        }
    }

    contentItem: Item {
        // From the label's natural width (not row.implicitWidth, which follows the elided label width).
        implicitWidth: label.leadingWidth + (label.visible ? label.implicitWidth : 0)
        implicitHeight: row.implicitHeight

        Row {
            id: row

            anchors.centerIn: parent
            spacing: Theme.space2

            Spinner {
                objectName: "buttonSpinner"
                anchors.verticalCenter: parent.verticalCenter
                color: control.foreground
                visible: control.loading
            }

            AppIcon {
                id: leadingIcon

                anchors.verticalCenter: parent.verticalCenter
                name: control.iconName
                size: Theme.iconSizeSm
                color: control.foreground
                visible: control.iconName !== "" && !control.loading
            }

            AppText {
                id: label

                // Spinner or icon (both 16 px) and the gap before the text.
                readonly property bool hasLeading: control.loading || leadingIcon.visible
                readonly property real leadingWidth: label.hasLeading ? Theme.iconSizeSm + (label.visible ? row.spacing :
                                                                                                            0) : 0

                anchors.verticalCenter: parent.verticalCenter
                width: Math.min(label.implicitWidth, control.availableWidth - label.leadingWidth)
                text: control.text
                color: control.foreground
                font.pixelSize: {
                    switch (control.size) {
                    case "sm":
                        return Theme.typeCaptionSize;
                    case "lg":
                        return Theme.typeButtonLgSize;
                    default:
                        return Theme.typeLabelSize;
                    }
                }
                font.weight: Theme.fontWeightSemibold
                visible: control.text !== ""
            }
        }
    }
}
