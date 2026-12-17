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
    // The file's number (Player.open): a library file's id, negative for another one.
    property int fileId: 0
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
    // Any route away from the player ends playback at once, before the transition.
    T.StackView.onDeactivating: {
        player.release();
        DiskLoss.dismiss();
    }
    T.StackView.onRemoved: screen.setFullScreen(false)
    Component.onDestruction: screen.setFullScreen(false)

    Component.onCompleted: d.window = screen.Window.window
    Window.onWindowChanged: {
        if (screen.Window.window)
            d.window = screen.Window.window;
    }

    // The next episode, or another file, in the open player: full screen stays.
    Connections {
        function onPlayerFileChanged(properties: var) {
            screen.filePath = properties.filePath;
            screen.startPosition = properties.startPosition;
            screen.title = properties.title;
            screen.fileId = properties.fileId;
            player.openFile();
        }

        target: Router
    }

    QtObject {
        id: d

        property int visibilityBefore: Window.Windowed
        // Kept so the window can still be restored while the page is being removed (Window.window may be gone).
        property Window window: null
    }

    PlayerPage {
        id: player

        anchors.fill: parent
        focus: true
        filePath: screen.filePath
        startPosition: screen.startPosition
        title: screen.title
        fileId: screen.fileId
        fullScreen: screen.fullScreen
        interrupted: diskLostDialog.wanted
        onCloseRequested: Router.back()
        onSettingsRequested: section => Router.openSettings(section)
        onFullScreenToggleRequested: screen.setFullScreen(!screen.fullScreen)
        onExitFullScreenRequested: screen.setFullScreen(false)
    }

    DiskLostDialog {
        id: diskLostDialog

        objectName: "diskLostDialog"
        onDismissed: Router.back()
    }
}
