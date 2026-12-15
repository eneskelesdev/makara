// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Makara

// The player's keys (US-009 table). `enabled`: a file can be played (no error view); while a text field has the focus
// (`typing`) none of them fires. An open speed menu or dialog blocks all of them (Qt: popups that close on Esc); the
// menu handles the speed keys itself.
Item {
    id: keys

    property bool typing: false
    readonly property bool active: keys.enabled && !keys.typing

    signal fullScreenToggleRequested
    // Esc, by priority of the page: panel, full screen, player.
    signal escapePressed
    signal backRequested
    signal diagnosticsToggled

    Shortcut {
        sequence: "Space"
        enabled: keys.active
        autoRepeat: false
        onActivated: Player.togglePause()
    }
    Shortcut {
        sequence: "Left"
        enabled: keys.active
        onActivated: Player.seekBy(-5)
    }
    Shortcut {
        sequence: "Right"
        enabled: keys.active
        onActivated: Player.seekBy(5)
    }
    Shortcut {
        sequence: "Shift+Left"
        enabled: keys.active
        onActivated: Player.seekBy(-30)
    }
    Shortcut {
        sequence: "Shift+Right"
        enabled: keys.active
        onActivated: Player.seekBy(30)
    }
    Shortcut {
        sequence: "Up"
        enabled: keys.active
        onActivated: Player.volumeStep(5)
    }
    Shortcut {
        sequence: "Down"
        enabled: keys.active
        onActivated: Player.volumeStep(-5)
    }
    Shortcut {
        sequence: "M"
        enabled: keys.active
        autoRepeat: false
        onActivated: Player.toggleMute()
    }
    Shortcut {
        sequence: "L"
        enabled: keys.active
        autoRepeat: false
        onActivated: Player.abPress()
    }
    Shortcut {
        sequence: "A"
        enabled: keys.active
        autoRepeat: false
        onActivated: Player.cycleAudio()
    }
    Shortcut {
        sequence: "S"
        enabled: keys.active
        autoRepeat: false
        onActivated: Player.cycleSubtitle()
    }
    Shortcut {
        sequence: "Z"
        enabled: keys.active
        onActivated: Player.subDelayStep(-1)
    }
    Shortcut {
        sequence: "X"
        enabled: keys.active
        onActivated: Player.subDelayStep(1)
    }
    Shortcut {
        sequence: "Shift+Z"
        enabled: keys.active
        onActivated: Player.resetSubDelay()
    }
    Shortcut {
        sequence: "["
        enabled: keys.active
        onActivated: Player.speedStep(-1)
    }
    Shortcut {
        sequence: "]"
        enabled: keys.active
        onActivated: Player.speedStep(1)
    }
    Shortcut {
        sequence: "Backspace"
        enabled: keys.active
        onActivated: Player.resetSpeed()
    }

    // Window keys: also in the error view; Esc also while typing.
    Shortcut {
        sequence: "F"
        enabled: !keys.typing
        autoRepeat: false
        onActivated: keys.fullScreenToggleRequested()
    }
    Shortcut {
        sequence: "Esc"
        autoRepeat: false
        onActivated: keys.escapePressed()
    }
    Shortcut {
        sequences: ["Alt+Left", "Back"]
        autoRepeat: false
        onActivated: keys.backRequested()
    }
    Shortcut {
        sequence: "Ctrl+Shift+D"
        onActivated: keys.diagnosticsToggled()
    }
}
