// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Templates as T

// Base of the clickable controls (AppButton, IconButton, top bar tabs): activation by click, Space, Enter or Return;
// `pressed` for mouse and keyboard; `visualFocus` (keyboard focus only) drives the FocusRing. A disabled control
// (enabled: false) gets neither focus nor clicks; a `loading` one keeps focus but ignores activation.
T.Control {
    id: control

    // Busy: the subclass shows it; clicks and keys do nothing (not dimmed, unlike enabled: false).
    property bool loading: false
    readonly property bool interactive: control.enabled && !control.loading
    readonly property bool pressed: mouseArea.pressed || d.keyHeld
    // Hovered and able to react (hover colors).
    readonly property bool hot: control.hovered && control.interactive

    signal clicked

    function activate() {
        if (control.interactive)
            control.clicked();
    }

    function isActivationKey(key: int): bool {
        return key === Qt.Key_Space || key === Qt.Key_Return || key === Qt.Key_Enter;
    }

    focusPolicy: Qt.TabFocus
    hoverEnabled: true
    Accessible.role: Accessible.Button
    Accessible.focusable: true
    Accessible.onPressAction: control.activate()
    onActiveFocusChanged: {
        if (!control.activeFocus)
            d.keyHeld = false;
    }
    Keys.onPressed: event => {
                        if (control.isActivationKey(event.key)) {
                            if (!event.isAutoRepeat)
                            d.keyHeld = control.interactive;
                            event.accepted = true;
                        }
                    }
    Keys.onReleased: event => {
                         if (control.isActivationKey(event.key) && !event.isAutoRepeat) {
                             const wasHeld = d.keyHeld;
                             d.keyHeld = false;
                             event.accepted = true;
                             if (wasHeld)
                             control.activate();
                         }
                     }

    QtObject {
        id: d

        property bool keyHeld: false
    }

    MouseArea {
        id: mouseArea

        anchors.fill: parent
        enabled: control.interactive
        cursorShape: Qt.PointingHandCursor
        onClicked: control.activate()
    }
}
