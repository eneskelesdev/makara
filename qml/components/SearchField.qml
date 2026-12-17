// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Templates as T
import Makara

// Library search field of the top bar (US-029; proto.css .search): pill with the search icon, accent border with focus,
// "Ctrl F" hint in wide windows. Its text lives in `Browse.searchText`: typing searches at once (Browse.search), and
// the field empties when the results are left. Esc empties it and returns to the page before the results; Down / Enter
// go to the results.
T.TextField {
    id: field

    property bool compact: false
    // True while a typed change is handled: the pages that open and close by it leave the focus here.
    property bool editing: false

    // The keyboard goes on in the page.
    signal leaveRequested

    implicitWidth: field.compact ? Theme.searchWidthSm : Theme.searchWidth
    implicitHeight: Theme.searchHeight
    leftPadding: Theme.space3 + Theme.iconSizeSm + Theme.space2
    rightPadding: Theme.space3 + (hint.visible ? hint.width + Theme.space2 : 0)
    verticalAlignment: TextInput.AlignVCenter
    color: Theme.colorTextPrimary
    selectionColor: Theme.colorAccent
    selectedTextColor: Theme.colorTextOnAccent
    font.family: Theme.fontFamilyUi
    font.pixelSize: Theme.typeLabelSize
    hoverEnabled: true
    selectByMouse: true
    //% "Search movies or shows"
    placeholderText: qsTrId("search_ph")
    Accessible.role: Accessible.EditableText
    //% "Search library"
    Accessible.name: qsTrId("search_label")
    Component.onCompleted: {
        if (Browse)
            field.text = Browse.searchText;
    }
    onTextEdited: {
        field.editing = true;
        Browse.search(field.text);
        field.editing = false;
    }
    Keys.onPressed: event => {
                        if (event.key === Qt.Key_Escape) {
                            Browse.closeSearch();
                        } else if (event.key !== Qt.Key_Down && event.key !== Qt.Key_Return && event.key
                                   !== Qt.Key_Enter) {
                            return;
                        }
                        field.leaveRequested();
                        event.accepted = true;
                    }

    Connections {
        function onSearchTextChanged() {
            if (field.text !== Browse.searchText)
                field.text = Browse.searchText;
        }

        target: Browse
    }

    AppIcon {
        x: Theme.space3
        anchors.verticalCenter: parent.verticalCenter
        name: "search"
        size: Theme.iconSizeSm
        color: Theme.colorTextSecondary
    }

    AppText {
        objectName: "searchPlaceholder"
        x: field.leftPadding
        width: field.width - field.leftPadding - field.rightPadding
        anchors.verticalCenter: parent.verticalCenter
        text: field.placeholderText
        color: Theme.colorTextTertiary
        font.pixelSize: Theme.typeLabelSize
        visible: field.length === 0 && !field.preeditText
    }

    Rectangle {
        id: hint

        objectName: "searchHint"
        anchors.right: parent.right
        anchors.rightMargin: Theme.space3
        anchors.verticalCenter: parent.verticalCenter
        width: hintText.implicitWidth + 2 * Theme.space1
        height: hintText.implicitHeight
        radius: Theme.radiusXs
        color: "transparent"
        border.width: Theme.borderWidth
        border.color: Theme.colorBorder
        visible: !field.compact

        Text {
            id: hintText

            anchors.centerIn: parent
            //% "Ctrl F"
            text: qsTrId("search_shortcut_hint")
            color: Theme.colorTextTertiary
            font.family: Theme.fontFamilyUi
            font.pixelSize: Theme.typeBadgeSize
        }
    }

    background: Rectangle {
        radius: height / 2
        color: Theme.colorSearchBg
        border.width: field.activeFocus ? 2 * Theme.borderWidth : Theme.borderWidth
        border.color: field.activeFocus ? Theme.colorAccent : field.hovered ? Theme.colorBorderStrong :
                                                                              Theme.colorBorder

    }
}
