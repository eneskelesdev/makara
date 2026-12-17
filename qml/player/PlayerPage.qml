// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Dialogs
import Makara

// The player (S-06, US-009 - US-014): video, controls that hide while it plays, side panel, messages, keys and the
// "can't be played" view. The rules live in the Player singleton; the page owns the engine (VideoSurface) and hands it
// to Player. It never leaves by itself: closeRequested asks its host (PlayerScreen: Router.back()).
FocusScope {
    id: page

    // Video file to play (absolute path), read when the page is created and by openFile().
    property string filePath: ""
    // Start position in seconds ("Resume").
    property real startPosition: 0
    // Title line; empty: the file name.
    property string title: ""
    // The file's number (Player.open), 0 = nothing about it is kept (added subtitles neither).
    property int fileId: 0
    // false: no VideoSurface (QML tests set `engine` to a FakePlayerEngine instead).
    property bool useVideoSurface: true
    property PlayerEngine engine: surfaceLoader.item ? (surfaceLoader.item as VideoSurface).engine : null
    property bool fullScreen: false
    property bool diagnosticsVisible: false
    // Warning strip above the title with one action; shown and hidden with the controls (T-052). Empty: none.
    property string notice: ""
    property string noticeAction: ""
    // The host shows something that belongs to the controls (a dialog): they stay.
    property bool controlsPinned: false
    // The host's dialog says why playback ended (its disk is gone): no controls, no keys.
    property bool interrupted: false
    // Pointer rest after which the controls hide (tests shorten it).
    property int hideDelay: Theme.playerHideDelay
    readonly property SpeedMenu speedMenu: bottomBar.speedMenu
    readonly property bool menuOpen: page.speedMenu.visible
    readonly property bool panelOpen: trackPanel.open || onlineLoader.active
    // Subtitles from OpenSubtitles are kept with the file, so only for one that is remembered (US-027).
    readonly property bool onlineSearchAvailable: Player.persistent && page.fileId !== 0
    readonly property bool controlsVisible: !Player.failed && !d.ended && (d.recentlyMoved || d.pinned)

    signal closeRequested
    signal fullScreenToggleRequested
    signal exitFullScreenRequested
    signal noticeActionTriggered
    // Leave the player for this settings section.
    signal settingsRequested(string section)

    // Shows the controls and starts the countdown again.
    function poke() {
        d.recentlyMoved = true;
        hideTimer.restart();
    }

    // Plays `filePath` from `startPosition` (the host has changed them).
    function openFile() {
        if (page.panelOpen)
            page.closePanel();
        Player.open(page.filePath, page.startPosition, page.fileId);
        page.poke();
    }

    // The host removes the page: playback ends at once (not when the transition is over).
    function release() {
        Player.detachEngine(page.engine);
    }

    function closePanel() {
        trackPanel.open = false;
        onlineLoader.active = false;
        page.forceActiveFocus();
    }

    focus: true
    Accessible.role: Accessible.Pane
    //% "Video player"
    Accessible.name: qsTrId("player_label")

    Component.onCompleted: {
        // C++ observers (--diag-run) first; Player loads the file from the event loop.
        Launch.attachPlayer(page.engine);
        Player.attachEngine(page.engine);
        Player.open(page.filePath, page.startPosition, page.fileId);
        d.applySubtitleInsets();
        page.poke();
    }
    Component.onDestruction: page.release()

    QtObject {
        id: d

        property bool recentlyMoved: true
        // Something else covers the finished picture: the host's dialog or the "Up next" card.
        readonly property bool ended: page.interrupted || nextCard.wanted
        property point lastPointer: Qt.point(-1, -1)
        readonly property bool hovered: noticeHover.hovered || topBar.hovered || bottomBar.hovered || bottomBar.dragging
        // Reasons to stay whatever the pointer does.
        readonly property bool pinned: Player.paused || page.menuOpen || page.panelOpen || page.controlsPinned
        readonly property real subtitleLift: page.controlsVisible ? Theme.subtitleLift : 0
        readonly property real subtitleSide: page.panelOpen ? trackPanel.width : 0

        function applySubtitleInsets() {
            if (page.height > 0)
                Player.setSubtitleInsets(d.subtitleLift / page.height, d.subtitleSide / page.height);
        }

        // The countdown starts over when the reason to stay is gone.
        onPinnedChanged: page.poke()
        onSubtitleLiftChanged: d.applySubtitleInsets()
        onSubtitleSideChanged: d.applySubtitleInsets()
    }

    Timer {
        id: hideTimer

        interval: page.hideDelay
        onTriggered: {
            if (d.hovered)
            hideTimer.restart();
            else
            d.recentlyMoved = false;
        }
    }

    Connections {
        function onFinished() {
            if (!Player.persistent)
                page.closeRequested();
        }

        function onOsdRequested(text: string, kind: string) {
            osd.show(text, kind);
        }

        function onSubtitleLoadFailed(fileName: string) {
            //% "Couldn’t load subtitles"
            toast.showMessage(QT_TRID_NOOP("sub_load_failed"), "error", [], fileName);
        }

        function onLoadedChanged() {
            page.poke();
        }

        target: Player
    }

    // After the end of a file: the next episode, or nothing (US-031).
    Connections {
        function onCloseRequested() {
            page.closeRequested();
        }

        function onWaitingChanged() {
            if (nextCard.wanted) {
                trackPanel.open = false;
                onlineLoader.active = false;
            } else {
                page.forceActiveFocus();
            }
        }

        target: Player.persistent ? NextEpisode : null
    }

    // Pointer movement anywhere on the page. Items that appear or move under a resting pointer cause hover events too:
    // only a changed position counts.
    HoverHandler {
        onPointChanged: {
            const now = point.position;
            if (now.x === d.lastPointer.x && now.y === d.lastPointer.y)
            return;
            d.lastPointer = Qt.point(now.x, now.y);
            page.poke();
        }
    }

    Rectangle {
        anchors.fill: parent
        color: Theme.colorBgPlayer
    }

    Loader {
        id: surfaceLoader

        anchors.fill: parent
        active: page.useVideoSurface
        sourceComponent: Component {
            VideoSurface {}
        }
    }

    MouseArea {
        objectName: "videoArea"
        anchors.fill: parent
        cursorShape: page.controlsVisible || Player.failed || d.ended ? Qt.ArrowCursor : Qt.BlankCursor
        onDoubleClicked: page.fullScreenToggleRequested()
    }

    // ---------------------------------------------------------------- controls
    Item {
        id: chrome

        objectName: "playerControls"
        anchors.fill: parent
        anchors.rightMargin: page.panelOpen ? trackPanel.width : 0
        opacity: page.controlsVisible ? 1 : 0
        visible: chrome.opacity > 0
        // Tab reached a control.
        onActiveFocusChanged: page.poke()

        Behavior on opacity {
            NumberAnimation {
                duration: page.controlsVisible ? Theme.motionBase : Theme.motionSlow
                easing.type: Theme.easeOut
            }
        }

        Banner {
            id: noticeStrip

            objectName: "playerNotice"
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            height: noticeStrip.visible ? noticeStrip.implicitHeight : 0
            visible: page.notice !== ""
            kind: "warning"
            text: page.notice
            actionText: page.noticeAction
            onActionTriggered: page.noticeActionTriggered()

            HoverHandler {
                id: noticeHover
            }
        }

        PlayerTopBar {
            id: topBar

            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: noticeStrip.bottom
            title: page.title !== "" ? page.title : page.filePath.slice(page.filePath.lastIndexOf("/") + 1)
            onBackRequested: page.closeRequested()
        }

        PlayerBottomBar {
            id: bottomBar

            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            tracksOpen: page.panelOpen
            onTracksToggled: {
                if (page.panelOpen)
                page.closePanel();
                else
                trackPanel.open = true;
            }
            onFullScreenToggleRequested: page.fullScreenToggleRequested()
        }
    }

    StatusChips {
        objectName: "statusChips"
        anchors.right: parent.right
        anchors.rightMargin: Theme.playerSidePadding + d.subtitleSide
        anchors.top: parent.top
        anchors.topMargin: page.controlsVisible ? noticeStrip.height + Theme.chipsTopBelowBar : Theme.chipsTop
        visible: !Player.failed
    }

    DiagnosticsPanel {
        objectName: "diagnosticsPanel"
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.margins: Theme.playerSidePadding
        anchors.topMargin: noticeStrip.height + Theme.chipsTopBelowBar
        visible: page.diagnosticsVisible
        diagnostics: Player.diagnostics
        platform: Player.platform
    }

    TrackPanel {
        id: trackPanel

        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.right: parent.right
        onCloseRequested: page.closePanel()
        onLoadFromFileRequested: subtitleDialog.open()
        onlineSearchAvailable: page.onlineSearchAvailable
        onSearchOnlineRequested: {
            trackPanel.open = false;
            onlineLoader.active = true;
        }
    }

    // Takes the track panel's place; searches while it exists.
    Loader {
        id: onlineLoader

        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.right: parent.right
        active: false
        sourceComponent: OnlineSubtitlePanel {
            mediaTitle: topBar.title
            onBackRequested: {
                trackPanel.tab = "subs";
                trackPanel.open = true;
                onlineLoader.active = false;
            }
            onCloseRequested: page.closePanel()
            onLoadFromFileRequested: subtitleDialog.open()
            onSettingsRequested: page.settingsRequested("subtitles")
        }
    }

    // The downloaded subtitle is shown: out of its way.
    Connections {
        function onDownloaded() {
            if (onlineLoader.active)
                page.closePanel();
        }

        enabled: page.onlineSearchAvailable
        target: page.onlineSearchAvailable ? SubtitleSearch : null
    }

    Osd {
        id: osd

        anchors.centerIn: parent
    }

    Toast {
        id: toast

        objectName: "playerToast"
    }

    SubtitleDropOverlay {
        anchors.fill: parent
        enabled: !Player.failed && !d.ended
        onFileDropped: file => Player.loadSubtitle(file)
    }

    // System file chooser, starting next to the video.
    FileDialog {
        id: subtitleDialog

        //% "Choose a subtitle file"
        title: qsTrId("open_subtitle_title")
        currentFolder: Launch.folderUrl(page.filePath)
        //% "Subtitle files (*.srt *.ass *.ssa *.vtt)"
        nameFilters: [qsTrId("subtitle_files_filter")]
        onAccepted: Player.loadSubtitle(subtitleDialog.selectedFile)
    }

    NextEpisodeCard {
        id: nextCard

        objectName: "nextEpisodeCard"
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.rightMargin: Theme.nextCardSide
        anchors.bottomMargin: Theme.nextCardBottom
    }

    PlaybackErrorView {
        anchors.fill: parent
        visible: Player.failed
        filePath: page.filePath
        onBackRequested: page.closeRequested()
    }

    PlayerShortcuts {
        enabled: !Player.failed && !d.ended
        typing: trackPanel.typing
        onFullScreenToggleRequested: page.fullScreenToggleRequested()
        onEscapePressed: {
            if (nextCard.wanted)
            NextEpisode.cancel();
            else if (page.panelOpen && !Player.failed)
            page.closePanel();
            else if (page.fullScreen)
            page.exitFullScreenRequested();
            else
            page.closeRequested();
        }
        onBackRequested: page.closeRequested()
        onDiagnosticsToggled: page.diagnosticsVisible = !page.diagnosticsVisible
    }
}
