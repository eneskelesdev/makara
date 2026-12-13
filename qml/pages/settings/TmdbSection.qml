// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import Makara

// Settings > TMDB (S-08 "TMDB"; US-001, ADR-007): the API key field (the stored key only as its mask "••••abcd"),
// "Save and test", and one help line for the state: stored-only-here hint, testing, verified, invalid (not saved),
// no network (saved anyway), store failure, or "read from environment variable". When the keychain is unavailable a
// notice says the key lives in an owner-only file. All state comes from the `TmdbSettings` singleton.
Column {
    id: section

    readonly property alias keyField: keyField
    readonly property alias removeButton: removeButton
    readonly property alias removeDialog: removeDialog
    readonly property alias saveButton: saveButton
    readonly property alias helpLine: helpLine
    readonly property alias keychainNotice: keychainNotice

    function save() {
        if (saveButton.enabled && !TmdbSettings.busy)
            TmdbSettings.saveAndTest(keyField.text);
    }

    objectName: "tmdbSection"
    spacing: Theme.space2
    Accessible.role: Accessible.Grouping
    //% "TMDB"
    Accessible.name: qsTrId("set_tmdb")

    // A result of an earlier visit (e.g. "invalid") is not shown again; a test still running keeps its state.
    onVisibleChanged: {
        if (visible)
        TmdbSettings.resetState();
    }
    Component.onCompleted: {
        if (visible)
        TmdbSettings.resetState();
    }

    Connections {
        function onKeySaved() {
            keyField.clear();
        }

        target: TmdbSettings
    }

    AppText {
        objectName: "sectionTitle"
        width: section.width
        //% "TMDB"
        text: qsTrId("set_tmdb")
        font.pixelSize: Theme.typeH1Size
        font.weight: Theme.fontWeightBold
        lineHeight: Theme.typeH1Line
        lineHeightMode: Text.FixedHeight
    }

    AppText {
        width: section.width
        bottomPadding: Theme.space4
        //% "Posters, overviews and genres come from The Movie Database (TMDB) using your own API key."
        text: qsTrId("tmdb_lead")
        color: Theme.colorTextSecondary
        wrapMode: Text.Wrap
    }

    AppDialog {
        id: removeDialog

        iconName: "trash-2"
        tone: "error"
        //% "Remove the saved TMDB API key?"
        title: qsTrId("tmdb_remove_title")
        //% "Remove"
        acceptText: qsTrId("remove")
        acceptVariant: "danger"
        onAccepted: TmdbSettings.removeStoredKey()
    }

    // proto.css .card
    Rectangle {
        objectName: "tmdbCard"
        width: section.width
        height: card.implicitHeight + 2 * Theme.space5
        radius: Theme.radiusMd
        color: Theme.colorBgSurface
        border.width: Theme.borderWidth
        border.color: Theme.colorBorder

        Column {
            id: card

            x: Theme.space5
            y: Theme.space5
            width: parent.width - 2 * Theme.space5
            spacing: Theme.fieldGap

            AppText {
                width: card.width
                //% "API key"
                text: qsTrId("api_key")
                font.pixelSize: Theme.typeLabelSize
                font.weight: Theme.fontWeightSemibold
            }

            // proto.css .input-row
            Item {
                width: card.width
                height: Math.max(keyField.implicitHeight, saveButton.implicitHeight)

                AppTextField {
                    id: keyField

                    objectName: "keyField"
                    width: parent.width - saveButton.width - Theme.space3
                    anchors.verticalCenter: parent.verticalCenter
                    monospace: true
                    error: TmdbSettings.state === "invalid"
                    readOnly: TmdbSettings.busy
                    displayText: TmdbSettings.maskedKey
                    placeholderText: TmdbSettings.keySource === "env" ?
                                         //% "Empty: environment variable in use"
                                         qsTrId("tmdb_env_ph") :
                                         //% "Paste your TMDB API key"
                                         qsTrId("tmdb_ph")
                    //% "API key"
                    Accessible.name: qsTrId("api_key")
                    Accessible.description: helpText.text
                    onTextEdited: TmdbSettings.resetState()
                    onAccepted: section.save()
                }

                AppButton {
                    id: saveButton

                    objectName: "saveButton"
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    variant: "primary"
                    //% "Save and test"
                    text: qsTrId("save_test")
                    loading: TmdbSettings.state === "testing"
                    enabled: !TmdbSettings.removing && (keyField.text.trim() !== "" || loading)
                    onClicked: section.save()
                }
            }

            // proto.css .field .help (.ok / .err / .warn)
            Row {
                id: helpLine

                // hint | testing | verified | invalid | offline | failed | env
                readonly property string kind: {
                    if (TmdbSettings.removeFailed)
                    return "removeFailed";
                    switch (TmdbSettings.state) {
                        case "testing":
                        case "verified":
                        case "invalid":
                        case "offline":
                        case "failed":
                        return TmdbSettings.state;
                        default:
                        return TmdbSettings.keySource === "env" ? "env" : "hint";
                    }
                }
                readonly property color tint: {
                    switch (helpLine.kind) {
                        case "verified":
                        case "env":
                        return Theme.colorSuccess;
                        case "invalid":
                        case "removeFailed":
                        case "failed":
                        return Theme.colorDanger;
                        case "offline":
                        return Theme.colorAccent;
                        default:
                        return Theme.colorTextTertiary;
                    }
                }

                objectName: "helpLine"
                width: card.width
                bottomPadding: Theme.space4 - Theme.fieldGap
                spacing: Theme.fieldGap
                Accessible.role: Accessible.StaticText
                Accessible.name: helpText.text

                Spinner {
                    anchors.verticalCenter: helpText.verticalCenter
                    implicitWidth: Theme.iconSizeXs
                    color: Theme.colorTextTertiary
                    visible: helpLine.kind === "testing"
                }

                AppIcon {
                    objectName: "helpIcon"
                    anchors.verticalCenter: helpText.verticalCenter
                    name: {
                        switch (helpLine.kind) {
                            case "verified":
                            case "env":
                            return "circle-check";
                            case "invalid":
                            case "removeFailed":
                            case "failed":
                            return "circle-x";
                            case "offline":
                            return "triangle-alert";
                            default:
                            return "";
                        }
                    }
                    size: Theme.iconSizeSm
                    color: helpLine.tint
                    visible: name !== ""
                }

                AppText {
                    id: helpText

                    objectName: "helpText"
                    width: Math.min(implicitWidth, card.width - Theme.iconSizeSm - helpLine.spacing)
                    text: {
                        switch (helpLine.kind) {
                            case "testing":
                            //% "Testing…"
                            return qsTrId("testing");
                            case "verified":
                            //% "Verified"
                            return qsTrId("tmdb_verified");
                            case "invalid":
                            //% "Invalid key. Not saved."
                            return qsTrId("tmdb_invalid");
                            case "offline":
                            //% "Couldn’t verify, no network. The key was saved anyway."
                            return qsTrId("tmdb_offline");
                            case "removeFailed":
                            //% "Couldn’t remove the saved key."
                            return qsTrId("tmdb_remove_failed");
                            case "failed":
                            //% "Couldn’t save the key."
                            return qsTrId("tmdb_save_failed");
                            case "env":
                            //% "Read from environment variable (%1)"
                            return qsTrId("tmdb_env").arg(TmdbSettings.environmentVariable);
                            default:
                            //% "The key is stored only on this computer."
                            return qsTrId("tmdb_help");
                        }
                    }
                    color: helpLine.tint
                    font.pixelSize: Theme.typeCaptionSize
                    lineHeight: Theme.typeCaptionLine
                    lineHeightMode: Text.FixedHeight
                    wrapMode: Text.Wrap
                }
            }

            // ADR-007: the keychain could not be used; the key is in an owner-only file.
            Row {
                id: keychainNotice

                objectName: "keychainNotice"
                width: card.width
                bottomPadding: Theme.space4 - Theme.fieldGap
                spacing: Theme.fieldGap
                visible: !TmdbSettings.keychainAvailable
                Accessible.role: Accessible.StaticText
                Accessible.name: keychainText.text

                AppIcon {
                    anchors.verticalCenter: keychainText.verticalCenter
                    name: "info"
                    size: Theme.iconSizeSm
                    color: Theme.colorInfo
                }

                AppText {
                    id: keychainText

                    width: Math.min(implicitWidth, card.width - Theme.iconSizeSm - keychainNotice.spacing)
                    //% "The keyring is unavailable; credentials are kept in a file only you can read."
                    text: qsTrId("keychain_unavailable")
                    color: Theme.colorTextSecondary
                    font.pixelSize: Theme.typeCaptionSize
                    lineHeight: Theme.typeCaptionLine
                    lineHeightMode: Text.FixedHeight
                    wrapMode: Text.Wrap
                }
            }

            AppText {
                width: card.width
                //% "You can get a key from Settings > API in your themoviedb.org account."
                text: qsTrId("tmdb_get_key")
                color: Theme.colorTextTertiary
                font.pixelSize: Theme.typeCaptionSize
                lineHeight: Theme.typeCaptionLine
                lineHeightMode: Text.FixedHeight
                wrapMode: Text.Wrap
            }

            AppButton {
                id: removeButton

                visible: TmdbSettings.keySource === "settings"
                enabled: !TmdbSettings.busy
                loading: TmdbSettings.removing
                variant: "danger"
                size: "sm"
                iconName: "trash-2"
                //% "Remove key"
                text: qsTrId("tmdb_remove")
                onClicked: removeDialog.open()
            }
        }
    }
}
