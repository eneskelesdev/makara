// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Templates as T
import Makara

// The player as a page of the shell (Router.play): covers the whole window (no top bar), back returns to the
// page it was opened from. Full screen is the window's state; leaving the player by any route (Esc, Back button,
// Alt+Left, mouse back, any Router navigation) leaves full screen: the page restores the window when the StackView
// removes it (or, as a fallback, when it is destroyed).
FocusScope {
    id: screen

    // Absolute path of the video (Router.play).
    property string filePath: ""
    // Start position in seconds (Router.play; 0 = from the beginning).
    property real startPosition: 0
    // Title line; empty: the file name.
    property string title: ""
    readonly property bool fullScreen: screen.Window.window !== null && screen.Window.window.visibility
                                       === Window.FullScreen

    function setFullScreen(on: bool) {
        // While the page is being removed Window.window may already be gone: use the last known window.
        const window = screen.Window.window ?? d.window;
        if (!window || on === (window.visibility === Window.FullScreen))
            return;
        if (on) {
            d.visibilityBefore = window.visibility;
            window.visibility = Window.FullScreen;
        } else {
            window.visibility = d.visibilityBefore === Window.Maximized ? Window.Maximized : Window.Windowed;
        }
    }

    objectName: "playerScreen"
    focus: true
    T.StackView.onRemoved: screen.setFullScreen(false)
    Component.onDestruction: screen.setFullScreen(false)

    Component.onCompleted: d.window = screen.Window.window
    Window.onWindowChanged: {
        if (screen.Window.window)
            d.window = screen.Window.window;
    }

    QtObject {
        id: d

        property int visibilityBefore: Window.Windowed
        // Kept so the window can still be restored while the page is being removed (Window.window may be gone).
        property Window window: null
    }

    PlayerPage {
        anchors.fill: parent
        focus: true
        filePath: screen.filePath
        startPosition: screen.startPosition
        fullScreen: screen.fullScreen
        onBackRequested: Router.back()
        onFullScreenToggleRequested: screen.setFullScreen(!screen.fullScreen)
        onExitFullScreenRequested: screen.setFullScreen(false)
    }
}
