// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import Makara

// Application shell (architecture: Main.qml + TopBar + StackView): the Router's page stack mirrored in a StackView,
// the top bar above the pages (hidden while the player covers the shell), back navigation by Esc, Alt+Left and the
// mouse back button, Ctrl+F for the search field, Ctrl+O and dropped files for a video from anywhere (US-032), and the
// toast host. Main.qml calls Router.start() once the window exists.
FocusScope {
    id: shell

    readonly property alias stack: stack
    readonly property alias topBar: topBar
    readonly property alias toast: toast
    readonly property alias fixMatchDialog: fixMatchDialog
    readonly property alias insertDiskDialog: insertDiskDialog
    readonly property alias fileNotFoundDialog: fileNotFoundDialog
    readonly property alias openVideoDialog: openVideoDialog
    readonly property AppPage currentPage: stack.currentItem as AppPage
    readonly property bool compact: shell.width < Theme.compactBreakpoint

    Keys.onEscapePressed: event => {
        event.accepted = Router.back();
    }
    // The current page takes the keyboard; the search results start on a poster.
    function focusPage() {
        const results = stack.currentItem as BrowsePage;
        if (results && results.mode === "search" && results.count > 0)
            results.grid.forceActiveFocus(Qt.TabFocusReason);
        else if (stack.currentItem)
            stack.currentItem.forceActiveFocus();
    }

    Keys.onPressed: event => {
        if (event.matches(StandardKey.Find) && Router.topBarVisible) {
            topBar.searchField.forceActiveFocus(Qt.ShortcutFocusReason);
            topBar.searchField.selectAll();
            event.accepted = true;
        } else if (event.matches(StandardKey.Open)) {
            openVideoDialog.open();
            event.accepted = true;
        } else if (event.key === Qt.Key_Back || (event.key === Qt.Key_Left && (event.modifiers & Qt.AltModifier)))
        event.accepted = Router.back();
    }

    Connections {
        function onPopRequested(depth: int) {
            if (depth <= 0)
                stack.clear(T.StackView.Immediate);
            else
                stack.popToIndex(depth - 1);
        }

        function onPushRequested(url: url, properties: var) {
            stack.push(url, properties, stack.depth === 0 ? T.StackView.Immediate : T.StackView.PushTransition);
        }

        target: Router
    }

    // Toasts asked for by the current page (AppPage.toastRequested).
    Connections {
        function onToastRequested(messageId: string, kind: string, args: list<string>, detail: string) {
            toast.showMessage(messageId, kind, args, detail);
        }

        target: shell.currentPage
        ignoreUnknownSignals: true
    }

    // "Match" on the Unmatched page, "Fix match" in the menus of the detail pages.
    Connections {
        function onFixMatchRequested(itemId: real) {
            FixMatch.openItem(itemId, Router.currentPage === Router.Series);
        }

        function onMatchRequested(fileId: real) {
            FixMatch.openFile(fileId);
        }

        target: stack.currentItem
        ignoreUnknownSignals: true
    }

    // Mouse "back" button anywhere in the window (below everything else; other buttons pass through).
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.BackButton
        onClicked: Router.back()
    }

    // Declared before the stack: first in the Tab chain (top bar -> page, docs/03-design.md), drawn above it by z.
    TopBar {
        id: topBar

        z: 1
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        visible: Router.topBarVisible
        compact: shell.compact
        unmatchedCount: Library ? Library.unmatchedCount : 0
        onSearchLeft: shell.focusPage()
        solid: !shell.currentPage || !shell.currentPage.transparentTopBar || shell.currentPage.scrolled
    }

    T.StackView {
        id: stack

        objectName: "pageStack"
        anchors.fill: parent
        focus: true
        onCurrentItemChanged: {
            // Typing in the search field opens and closes the results; the field keeps the keyboard then.
            if (stack.currentItem && !topBar.searchField.editing)
            stack.currentItem.forceActiveFocus();
        }

        pushEnter: Transition {
            NumberAnimation {
                property: "opacity"
                from: 0
                to: 1
                duration: Theme.motionSlow
                easing.type: Theme.easeOut
            }
        }
        pushExit: null
        popEnter: Transition {
            NumberAnimation {
                property: "opacity"
                from: 0
                to: 1
                duration: Theme.motionSlow
                easing.type: Theme.easeOut
            }
        }
        popExit: null
        replaceEnter: null
        replaceExit: null
    }

    // Above the pages; a subtitle goes to the player's own area.
    FileDropArea {
        function accepts(file: url): bool {
            return FileOpener.isVideo(file);
        }

        objectName: "videoDrop"
        anchors.fill: parent
        enabled: !!FileOpener
        //% "Drop to play"
        text: qsTrId("drop_video")
        hint: ".mkv · .mp4 · .avi · .mov · .webm" // i18n-allow: file suffixes
        onFileDropped: file => FileOpener.open(file)
    }

    OpenVideoDialog {
        id: openVideoDialog
    }

    FixMatchDialog {
        id: fixMatchDialog

        objectName: "fixMatchDialog"
    }

    // A file that cannot be played now (PlayGate): these two open and close by themselves.
    InsertDiskDialog {
        id: insertDiskDialog

        objectName: "insertDiskDialog"
    }

    FileNotFoundDialog {
        id: fileNotFoundDialog

        objectName: "fileNotFoundDialog"
    }

    Toast {
        id: toast

        objectName: "toast"
    }
}
