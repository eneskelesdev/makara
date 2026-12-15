// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import Makara

// Modal dialog (docs/03-design.md "Diyalog", proto.css .dialog): 480 px, centered over a flat scrim, optional tone
// icon, title, free content (default property) and two actions. Esc = the reject action ("İptal"): `rejected` is
// emitted whenever the dialog closes without accept() (Esc, reject button, close()). On open the focus goes to the
// safest action (reject if shown), Tab stays inside the dialog, and on close the focus returns to where it was.
T.Popup {
    id: dialog

    property string title: ""
    property string iconName: ""
    // info | warning | error: icon colors.
    property string tone: "info"
    // Error dialogs are announced as alerts (Accessible.AlertDialog).
    property bool alert: false
    property string acceptText: ""
    // primary or danger (destructive confirmation; focus still starts on reject).
    property string acceptVariant: "primary"
    property bool acceptEnabled: true
    property bool acceptLoading: false
    property string acceptIconName: ""
    // false: the owner closes the dialog once `accepted` has been carried out ("Apply" with a wait).
    property bool acceptCloses: true
    // true: the focus starts on accept (a harmless default, "Resume") instead of reject.
    property bool acceptFocused: false
    // Optional third button between reject and accept ("Start over"); closes the dialog with `alternative`.
    property string alternativeText: ""
    property string alternativeIconName: ""
    //% "Cancel"
    property string rejectText: qsTrId("cancel")
    property bool rejectVisible: true
    default property alias content: body.data
    readonly property alias acceptButton: acceptButton
    readonly property alias rejectButton: rejectButton
    readonly property alias alternativeButton: alternativeButton

    signal accepted
    signal alternative
    signal rejected

    function accept() {
        if (!dialog.acceptCloses) {
            dialog.accepted();
            return;
        }
        d.resolved = true;
        dialog.accepted();
        dialog.close();
    }

    function chooseAlternative() {
        d.resolved = true;
        dialog.alternative();
        dialog.close();
    }

    function reject() {
        d.resolved = true;
        dialog.rejected();
        dialog.close();
    }

    parent: T.Overlay.overlay
    anchors.centerIn: parent
    implicitHeight: dialog.implicitContentHeight + dialog.topPadding + dialog.bottomPadding
    width: Math.min(Theme.dialogWidth, (dialog.parent ? dialog.parent.width : Theme.dialogWidth) - 2 * Theme.space6)
    padding: Theme.space6
    modal: true
    focus: true
    closePolicy: T.Popup.CloseOnEscape

    onAboutToShow: {
        d.resolved = false;
        const window = dialog.parent ? dialog.parent.Window.window : null;
        d.returnFocus = window ? window.activeFocusItem : null;
    }
    onOpened: (dialog.rejectVisible && !dialog.acceptFocused ? rejectButton : acceptButton).forceActiveFocus(
                  Qt.ActiveWindowFocusReason)
    onClosed: {
        if (!d.resolved) {
            d.resolved = true;
            dialog.rejected();
        }
        if (d.returnFocus)
        d.returnFocus.forceActiveFocus(Qt.ActiveWindowFocusReason);
        d.returnFocus = null;
    }

    T.Overlay.modal: Rectangle {
        color: Theme.colorScrimModal
    }

    QtObject {
        id: d

        property bool resolved: false
        property Item returnFocus: null
    }

    background: Item {
        ElevationShadow {
            anchors.fill: panel
            source: panel
        }

        Rectangle {
            id: panel

            anchors.fill: parent
            color: Theme.colorBgSurface2
            radius: Theme.radiusLg
            border.width: Theme.borderWidth
            border.color: Theme.colorBorder
        }
    }

    contentItem: ColumnLayout {
        spacing: 0
        Accessible.role: dialog.alert ? Accessible.AlertMessage : Accessible.Dialog
        Accessible.name: dialog.title

        Rectangle {
            Layout.preferredWidth: Theme.dialogIconSize
            Layout.preferredHeight: Theme.dialogIconSize
            Layout.bottomMargin: Theme.space4
            radius: width / 2
            visible: dialog.iconName !== ""
            color: {
                switch (dialog.tone) {
                    case "warning":
                    return Theme.colorAccentSubtle;
                    case "error":
                    return Theme.colorDangerSubtle;
                    default:
                    return Theme.colorBgSurface3;
                }
            }

            AppIcon {
                anchors.centerIn: parent
                name: dialog.iconName
                size: Theme.iconSizeLg
                color: {
                    switch (dialog.tone) {
                        case "warning":
                        return Theme.colorAccent;
                        case "error":
                        return Theme.colorDanger;
                        default:
                        return Theme.colorTextSecondary;
                    }
                }
            }
        }

        AppText {
            objectName: "dialogTitle"
            Layout.fillWidth: true
            Layout.bottomMargin: Theme.space2
            text: dialog.title
            font.pixelSize: Theme.typeH2Size
            font.weight: Theme.fontWeightBold
            lineHeight: Theme.typeH2Line
            lineHeightMode: Text.FixedHeight
            wrapMode: Text.Wrap
        }

        ColumnLayout {
            id: body

            Layout.fillWidth: true
            spacing: Theme.space3
        }

        RowLayout {
            Layout.alignment: Qt.AlignRight
            Layout.topMargin: Theme.space6
            spacing: Theme.space3

            AppButton {
                id: rejectButton

                objectName: "rejectButton"
                text: dialog.rejectText
                variant: "ghost"
                visible: dialog.rejectVisible
                onClicked: dialog.reject()
            }

            AppButton {
                id: alternativeButton

                objectName: "alternativeButton"
                text: dialog.alternativeText
                iconName: dialog.alternativeIconName
                variant: "secondary"
                visible: dialog.alternativeText !== ""
                onClicked: dialog.chooseAlternative()
            }

            AppButton {
                id: acceptButton

                objectName: "acceptButton"
                text: dialog.acceptText
                iconName: dialog.acceptIconName
                variant: dialog.acceptVariant
                enabled: dialog.acceptEnabled
                loading: dialog.acceptLoading
                visible: dialog.acceptText !== ""
                onClicked: dialog.accept()
            }
        }
    }
}
