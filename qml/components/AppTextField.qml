// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Templates as T
import Makara

// Single-line text input (docs/03-design.md "Input", proto.css .input): 40 px, 6 px corners, base background, border
// that strengthens on hover and turns accent (2 px) with focus, danger with `error`; disabled or read-only (busy) at
// 40 % opacity.
// `displayText` (e.g. a masked stored value) is shown in place of the placeholder while the field is empty.
// Esc leaves the field (docs/03-design.md: the focus goes back to the page, a second Esc navigates back).
T.TextField {
    id: control

    property bool error: false
    property bool monospace: false
    // Shown like a value while the field is empty and unfocused; never part of `text`.
    property string displayText: ""

    implicitWidth: Math.max(control.implicitBackgroundWidth + control.leftInset + control.rightInset,
                            placeholder.implicitWidth + control.leftPadding + control.rightPadding)
    implicitHeight: Theme.controlHeight
    leftPadding: Theme.space3
    rightPadding: Theme.space3
    verticalAlignment: TextInput.AlignVCenter
    color: Theme.colorTextPrimary
    selectionColor: Theme.colorAccent
    selectedTextColor: Theme.colorTextOnAccent
    placeholderTextColor: Theme.colorTextTertiary
    font.family: control.monospace ? Theme.fontFamilyMono : Theme.fontFamilyUi
    font.pixelSize: Theme.typeLabelSize
    opacity: control.enabled && !control.readOnly ? 1 : Theme.opacityDisabled
    hoverEnabled: true
    selectByMouse: true
    Accessible.role: Accessible.EditableText
    Accessible.name: control.placeholderText
    Keys.onEscapePressed: event => {
                              control.focus = false;
                              event.accepted = true;
                          }

    AppText {
        id: placeholder

        objectName: "placeholder"
        x: control.leftPadding
        width: control.width - control.leftPadding - control.rightPadding
        height: control.height
        verticalAlignment: Text.AlignVCenter
        text: control.displayText !== "" && !control.activeFocus ? control.displayText : control.placeholderText
        color: control.displayText !== "" && !control.activeFocus ? Theme.colorTextPrimary :
                                                                    control.placeholderTextColor
        font: control.font
        visible: control.length === 0 && !control.preeditText
    }

    background: Rectangle {
        implicitWidth: Theme.searchWidth
        radius: Theme.radiusSm
        color: Theme.colorBgBase
        border.width: control.activeFocus ? 2 * Theme.borderWidth : Theme.borderWidth
        border.color: control.error ? Theme.colorDanger : control.activeFocus ? Theme.colorAccent : control.hovered
                                                                                ? Theme.colorBorderStrong :
                                                                                  Theme.colorBorder
    }
}
