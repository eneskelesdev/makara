// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import Makara

// Settings > Subtitles (S-08 "Altyazılar"; US-013, US-026): the order of the subtitle languages (add, remove, move) and
// the OpenSubtitles account (API key, user name, password) with "Save and test". Stored details show as the key's mask,
// the user name and dots; a field left empty keeps its stored value. All state comes from the `SubtitleSettings`
// singleton.
Column {
    id: section

    readonly property alias languageRows: languageRows
    readonly property alias addButton: addButton
    readonly property alias languageMenu: languageMenu
    readonly property alias keyField: keyField
    readonly property alias usernameField: usernameField
    readonly property alias passwordField: passwordField
    readonly property alias saveButton: saveButton
    readonly property alias removeButton: removeButton
    readonly property alias removeDialog: removeDialog
    readonly property alias helpLine: helpLine
    readonly property alias keychainNotice: keychainNotice

    function save() {
        if (saveButton.enabled && !SubtitleSettings.busy)
            SubtitleSettings.saveAndTest(keyField.text, usernameField.text, passwordField.text);
    }

    function clearFields() {
        keyField.clear();
        usernameField.clear();
        passwordField.clear();
    }

    // With the keyboard the focus follows the moved language; at the end of the list to the button that still works.
    function move(index: int, by: int, keyboard: bool) {
        SubtitleSettings.moveLanguage(index, index + by);
        if (!keyboard)
            return;
        const row = languageRows.itemAt(index + by) as LanguageRow;
        const button = by < 0 ? row.upButton : row.downButton;
        const other = by < 0 ? row.downButton : row.upButton;
        (button.enabled ? button : other).forceActiveFocus(Qt.TabFocusReason);
    }

    function remove(index: int, keyboard: bool) {
        SubtitleSettings.removeLanguage(index);
        if (!keyboard)
            return;
        const row = languageRows.itemAt(Math.min(index, languageRows.count - 1)) as LanguageRow;
        (row.removeButton.enabled ? row.removeButton : addButton).forceActiveFocus(Qt.TabFocusReason);
    }

    // A result or a half-typed password of an earlier visit is not shown again; a running test keeps its state.
    function reset() {
        if (SubtitleSettings.busy)
            return;
        section.clearFields();
        SubtitleSettings.resetState();
    }

    objectName: "subtitlesSection"
    spacing: Theme.space2
    Accessible.role: Accessible.Grouping
    //% "Subtitles"
    Accessible.name: qsTrId("set_subs")
    onVisibleChanged: section.reset()
    Component.onCompleted: section.reset()

    Connections {
        function onAccountSaved() {
            section.clearFields();
        }

        target: SubtitleSettings
    }

    AppText {
        objectName: "sectionTitle"
        width: section.width
        //% "Subtitles"
        text: qsTrId("set_subs")
        font.pixelSize: Theme.typeH1Size
        font.weight: Theme.fontWeightBold
        lineHeight: Theme.typeH1Line
        lineHeightMode: Text.FixedHeight
    }

    AppText {
        width: section.width
        bottomPadding: Theme.space4
        //% "Subtitle language preferences and OpenSubtitles account."
        text: qsTrId("subs_lead")
        color: Theme.colorTextSecondary
        wrapMode: Text.Wrap
    }

    AppDialog {
        id: removeDialog

        objectName: "removeAccountDialog"
        iconName: "trash-2"
        tone: "error"
        //% "Remove the saved OpenSubtitles account?"
        title: qsTrId("os_remove_title")
        //% "Remove"
        acceptText: qsTrId("remove")
        acceptVariant: "danger"
        onAccepted: SubtitleSettings.removeAccount()

        AppText {
            Layout.fillWidth: true
            //% "The API key, username and password stored on this computer are deleted. Downloaded subtitles stay."
            text: qsTrId("os_remove_text")
            color: Theme.colorTextSecondary
            wrapMode: Text.Wrap
        }
    }

    Card {
        objectName: "languageCard"
        //% "Subtitle language order"
        title: qsTrId("sub_lang_order")
        //% "Automatic subtitle selection and online search use this order. It is independent of the interface language."
        lead: qsTrId("sub_lang_order_sub")

        Column {
            id: languageList

            objectName: "languageList"
            width: parent.width
            spacing: Theme.fieldGap
            Accessible.role: Accessible.List
            //% "Subtitle language order"
            Accessible.name: qsTrId("sub_lang_order")

            Repeater {
                id: languageRows

                // The number of rows, not the list: moving a language keeps the rows and their focus.
                model: SubtitleSettings.languages.length

                LanguageRow {
                    width: languageList.width
                }
            }
        }

        AppButton {
            id: addButton

            objectName: "addLanguageButton"
            variant: "ghost"
            size: "sm"
            iconName: "plus"
            //% "Add language"
            text: qsTrId("add_language")
            enabled: languageMenu.actions.length > 0
            onClicked: languageMenu.popup(addButton, 0, addButton.height + Theme.space1)

            ContextMenu {
                id: languageMenu

                objectName: "languageMenu"
                height: Math.min(implicitHeight, Theme.langMenuMaxHeight)
                //% "Add language"
                title: qsTrId("add_language")
                actions: {
                    LanguageManager.revision;
                    SubtitleSettings.languages;
                    return SubtitleSettings.addableLanguages().map(entry => ({
                                                                                 id: entry.code,
                                                                                 text: entry.name
                                                                             }));
                }
                onTriggered: actionId => SubtitleSettings.addLanguage(actionId)
            }
        }
    }

    Item {
        width: section.width
        height: Theme.space2
    }

    Card {
        id: accountCard

        objectName: "accountCard"
        title: "OpenSubtitles" // i18n-allow: brand name
        //% "Your own account and API key are used to download subtitles. Details are stored only on this computer."
        lead: qsTrId("os_account_sub")

        Field {
            width: parent.width
            //% "API key"
            label: qsTrId("api_key")

            AccountField {
                id: keyField

                objectName: "keyField"
                width: parent.width
                monospace: true
                error: SubtitleSettings.state === "badKey"
                displayText: SubtitleSettings.maskedKey
                //% "OpenSubtitles API key"
                placeholderText: qsTrId("os_key_ph")
                //% "OpenSubtitles API key"
                Accessible.name: qsTrId("os_key_ph")
            }
        }

        Row {
            id: signIn

            width: parent.width
            spacing: Theme.space3

            Field {
                width: (signIn.width - signIn.spacing) / 2
                //% "Username"
                label: qsTrId("username")

                AccountField {
                    id: usernameField

                    objectName: "usernameField"
                    width: parent.width
                    error: SubtitleSettings.state === "badCredentials"
                    displayText: SubtitleSettings.username
                    //% "Username"
                    Accessible.name: qsTrId("username")
                }
            }

            Field {
                width: (signIn.width - signIn.spacing) / 2
                //% "Password"
                label: qsTrId("password")

                AccountField {
                    id: passwordField

                    objectName: "passwordField"
                    width: parent.width
                    error: SubtitleSettings.state === "badCredentials"
                    echoMode: TextInput.Password
                    inputMethodHints: Qt.ImhSensitiveData | Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase
                    displayText: SubtitleSettings.hasPassword ? "••••••••" : ""
                    //% "Password"
                    Accessible.name: qsTrId("password")
                    Accessible.passwordEdit: true
                }
            }
        }

        // proto.css .help (.ok / .err)
        Row {
            id: helpLine

            readonly property string kind: SubtitleSettings.removeFailed ? "removeFailed" : SubtitleSettings.state
            readonly property bool good: helpLine.kind === "signedIn"
            readonly property bool testing: helpLine.kind === "testing"
            readonly property color tint: helpLine.good ? Theme.colorSuccess : helpLine.testing
                                                          ? Theme.colorTextTertiary : Theme.colorDanger

            objectName: "helpLine"
            width: parent.width
            spacing: Theme.fieldGap
            visible: helpLine.kind !== "idle"
            Accessible.role: Accessible.StaticText
            Accessible.name: helpText.text

            Spinner {
                anchors.verticalCenter: helpText.verticalCenter
                implicitWidth: Theme.iconSizeXs
                color: Theme.colorTextTertiary
                visible: helpLine.testing
            }

            AppIcon {
                anchors.verticalCenter: helpText.verticalCenter
                name: helpLine.good ? "circle-check" : "circle-x"
                size: Theme.iconSizeSm
                color: helpLine.tint
                visible: !helpLine.testing
            }

            CaptionText {
                id: helpText

                objectName: "helpText"
                width: Math.min(implicitWidth, helpLine.width - Theme.iconSizeSm - helpLine.spacing)
                text: {
                    switch (helpLine.kind) {
                        case "testing":
                        //% "Testing…"
                        return qsTrId("testing");
                        case "signedIn":
                        return SubtitleSettings.remainingDownloads >= 0 ?
                            //% "Signed in · Left today: %1"
                            qsTrId("os_login_ok").arg(SubtitleSettings.remainingDownloads) :
                            //% "Signed in"
                            qsTrId("os_signed_in");
                        case "badCredentials":
                        //% "Wrong username or password. Details were not saved."
                        return qsTrId("os_login_err");
                        case "badKey":
                        //% "Invalid API key. Details were not saved."
                        return qsTrId("os_key_err");
                        case "offline":
                        //% "Couldn’t connect to OpenSubtitles. Details were not saved."
                        return qsTrId("os_test_offline");
                        case "serviceError":
                        //% "OpenSubtitles didn’t accept the sign-in right now. Details were not saved; try again later."
                        return qsTrId("os_test_failed");
                        case "failed":
                        //% "Signed in, but the details couldn’t be saved."
                        return qsTrId("os_save_failed");
                        case "removeFailed":
                        //% "Couldn’t remove the saved account."
                        return qsTrId("os_remove_failed");
                        default:
                        return "";
                    }
                }
                color: helpLine.tint
            }
        }

        // ADR-007: the keychain could not be used; the details are in an owner-only file.
        Row {
            id: keychainNotice

            objectName: "keychainNotice"
            width: parent.width
            spacing: Theme.fieldGap
            visible: !SubtitleSettings.keychainAvailable
            Accessible.role: Accessible.StaticText
            Accessible.name: keychainText.text

            AppIcon {
                anchors.verticalCenter: keychainText.verticalCenter
                name: "info"
                size: Theme.iconSizeSm
                color: Theme.colorInfo
            }

            CaptionText {
                id: keychainText

                width: Math.min(implicitWidth, keychainNotice.width - Theme.iconSizeSm - keychainNotice.spacing)
                //% "The keyring is unavailable; credentials are kept in a file only you can read."
                text: qsTrId("keychain_unavailable")
                color: Theme.colorTextSecondary
            }
        }

        Row {
            spacing: Theme.space3

            AppButton {
                id: saveButton

                objectName: "saveButton"
                variant: "primary"
                //% "Save and test"
                text: qsTrId("save_test")
                loading: SubtitleSettings.state === "testing"
                enabled: !SubtitleSettings.removing && (loading || keyField.filled && usernameField.filled
                                                        && passwordField.filled)
                onClicked: section.save()
            }

            AppButton {
                id: removeButton

                objectName: "removeButton"
                visible: SubtitleSettings.hasStoredDetails
                enabled: !SubtitleSettings.busy
                loading: SubtitleSettings.removing
                variant: "danger"
                //% "Remove account"
                text: qsTrId("remove_account")
                onClicked: removeDialog.open()
            }
        }
    }

    // proto.css .card: title, lead, then the contents.
    component Card: Rectangle {
        id: card

        property string title: ""
        property string lead: ""
        default property alias contents: body.data

        width: section.width
        height: body.implicitHeight + 2 * Theme.space5
        radius: Theme.radiusMd
        color: Theme.colorBgSurface
        border.width: Theme.borderWidth
        border.color: Theme.colorBorder

        Column {
            id: body

            x: Theme.space5
            y: Theme.space5
            width: parent.width - 2 * Theme.space5
            spacing: Theme.space3

            Column {
                width: parent.width
                spacing: Theme.space1

                AppText {
                    width: parent.width
                    text: card.title
                    font.pixelSize: Theme.typeH3Size
                    font.weight: Theme.fontWeightSemibold
                    lineHeight: Theme.typeH3Line
                    lineHeightMode: Text.FixedHeight
                }

                CaptionText {
                    width: parent.width
                    text: card.lead
                    color: Theme.colorTextTertiary
                }
            }
        }
    }

    component CaptionText: AppText {
        font.pixelSize: Theme.typeCaptionSize
        lineHeight: Theme.typeCaptionLine
        lineHeightMode: Text.FixedHeight
        wrapMode: Text.Wrap
    }

    // proto.css .field: label above the input.
    component Field: Column {
        id: field

        property string label: ""

        spacing: Theme.fieldGap

        AppText {
            width: field.width
            text: field.label
            font.pixelSize: Theme.typeLabelSize
            font.weight: Theme.fontWeightSemibold
        }
    }

    component AccountField: AppTextField {
        id: input

        // Typed or stored.
        readonly property bool filled: input.text.trim() !== "" || input.displayText !== ""

        readOnly: SubtitleSettings.busy
        Accessible.description: helpText.text
        onTextEdited: SubtitleSettings.resetState()
        onAccepted: section.save()
    }

    // proto.css .lang-order .lo
    component LanguageRow: Rectangle {
        id: row

        required property int index
        readonly property string code: SubtitleSettings.languages[row.index] || ""
        readonly property string name: {
            LanguageManager.revision;
            return SubtitleSettings.languageName(row.code);
        }
        readonly property alias upButton: upButton
        readonly property alias downButton: downButton
        readonly property alias removeButton: removeLanguageButton

        objectName: "languageRow_" + row.index
        height: Theme.langRowHeight
        radius: Theme.radiusSm
        color: Theme.colorBgSurface2
        border.width: Theme.borderWidth
        border.color: Theme.colorBorder
        Accessible.role: Accessible.ListItem
        Accessible.name: [row.index + 1, row.name].join(" ") // i18n-allow: word separator

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: Theme.space3
            anchors.rightMargin: Theme.space2
            spacing: Theme.langRowGap

            AppText {
                Layout.preferredWidth: Theme.langRowNumberWidth
                text: row.index + 1
                color: Theme.colorTextTertiary
            }

            AppText {
                objectName: "languageName"
                Layout.fillWidth: true
                text: row.name
            }

            RowButton {
                id: upButton

                objectName: "upButton"
                language: row.name
                iconName: "chevron-up"
                //% "Move up"
                text: qsTrId("move_up")
                enabled: row.index > 0
                onClicked: section.move(row.index, -1, upButton.visualFocus)
            }

            RowButton {
                id: downButton

                objectName: "downButton"
                language: row.name
                iconName: "chevron-down"
                //% "Move down"
                text: qsTrId("move_down")
                enabled: row.index < languageRows.count - 1
                onClicked: section.move(row.index, 1, downButton.visualFocus)
            }

            RowButton {
                id: removeLanguageButton

                objectName: "removeLanguageButton"
                language: row.name
                iconName: "x"
                //% "Remove"
                text: qsTrId("remove")
                enabled: languageRows.count > 1
                onClicked: section.remove(row.index, removeLanguageButton.visualFocus)
            }
        }
    }

    component RowButton: IconButton {
        id: rowButton

        property string language: ""

        ghost: true
        size: Theme.iconButtonSizeSm
        iconSize: Theme.iconSizeSm
        Accessible.name: [rowButton.language, rowButton.text].join(": ") // i18n-allow: separator
    }
}
