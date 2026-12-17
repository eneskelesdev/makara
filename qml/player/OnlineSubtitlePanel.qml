// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import Makara

// Side panel "Search subtitles online" (s06-player osPanel, US-027): takes the place of the track panel. It searches as
// soon as it is created and stops when it is destroyed; state and results come from the `SubtitleSearch` singleton.
// Playback goes on in every state.
FocusScope {
    id: panel

    // What is playing, above the results.
    property string mediaTitle: ""
    readonly property alias filterMenu: filterMenu

    signal backRequested
    signal closeRequested
    signal loadFromFileRequested
    signal settingsRequested

    function filterName(filter: string): string {
        if (filter === "all")
            //% "All languages"
            return qsTrId("all_languages");
        if (filter !== "")
            return SubtitleSearch.languageName(filter);
        return SubtitleSearch.preferredLanguages.map(code => SubtitleSearch.languageName(code)).join(", ");
    }

    objectName: "onlinePanel"
    width: Theme.sidePanelWidth
    Accessible.role: Accessible.Pane
    Accessible.name: title.text
    Component.onCompleted: {
        SubtitleSearch.begin();
        backButton.forceActiveFocus(Qt.PopupFocusReason);
    }
    Component.onDestruction: SubtitleSearch.end()

    Rectangle {
        anchors.fill: parent
        color: Theme.colorPlayerPanel

        Rectangle {
            width: Theme.borderWidth
            height: parent.height
            color: Theme.colorPlayerBorder
        }
    }

    // Nothing behind the panel reacts to the mouse.
    MouseArea {
        anchors.fill: parent
        hoverEnabled: true
    }

    IconButton {
        id: backButton

        objectName: "onlineBack"
        anchors.left: parent.left
        anchors.leftMargin: Theme.space3
        anchors.top: parent.top
        anchors.topMargin: Theme.space4
        iconName: "arrow-left"
        //% "Back"
        text: qsTrId("back")
        ghost: true
        size: Theme.playerIconButtonSize
        onClicked: panel.backRequested()
    }

    AppText {
        id: title

        anchors.left: backButton.right
        anchors.leftMargin: Theme.space2
        anchors.right: closeButton.left
        anchors.verticalCenter: backButton.verticalCenter
        //% "Search subtitles online"
        text: qsTrId("search_online_title")
        font.pixelSize: Theme.typeH3Size
        font.weight: Theme.fontWeightSemibold
    }

    IconButton {
        id: closeButton

        objectName: "onlineClose"
        anchors.right: parent.right
        anchors.rightMargin: Theme.space4
        anchors.top: backButton.top
        iconName: "x"
        //% "Close"
        text: qsTrId("close")
        ghost: true
        size: Theme.playerIconButtonSize
        onClicked: panel.closeRequested()
    }

    AppText {
        anchors.left: parent.left
        anchors.leftMargin: Theme.space5
        anchors.right: filterButton.left
        anchors.rightMargin: Theme.space2
        anchors.verticalCenter: filterButton.verticalCenter
        text: panel.mediaTitle
        color: Theme.colorTextTertiary
        font.pixelSize: Theme.typeCaptionSize
    }

    AppButton {
        id: filterButton

        objectName: "languageFilter"
        anchors.right: parent.right
        anchors.rightMargin: Theme.space4
        anchors.top: backButton.bottom
        anchors.topMargin: Theme.space3
        width: Math.min(filterButton.implicitWidth, panel.width / 2)
        size: "sm"
        iconName: "globe"
        enabled: SubtitleSearch.state !== "noAccount" && SubtitleSearch.state !== "auth"
        text: {
            LanguageManager.revision;
            return panel.filterName(SubtitleSearch.filter);
        }
        Accessible.name: [
            //% "Language filter"
            qsTrId("lang_filter"), filterButton.text].join(": ")
        Accessible.role: Accessible.ButtonDropDown
        onClicked: filterMenu.popup(filterButton, 0, filterButton.height + Theme.space1)

        ContextMenu {
            id: filterMenu

            objectName: "languageFilterMenu"
            //% "Language filter"
            title: qsTrId("lang_filter")
            actions: {
                LanguageManager.revision;
                const languages = SubtitleSearch.preferredLanguages;
                const single = languages.length > 1 ? languages : [];
                return ["", ...single, "all"].map(filter => ({
                                                                 id: filter,
                                                                 text: panel.filterName(filter),
                                                                 current: SubtitleSearch.filter === filter
                                                             }));
            }
            onTriggered: actionId => SubtitleSearch.filter = actionId
        }
    }

    Rectangle {
        id: separator

        anchors.top: filterButton.bottom
        anchors.topMargin: Theme.space3
        width: parent.width
        height: Theme.borderWidth
        color: Theme.colorPlayerBorder
    }

    Flickable {
        id: flickable

        // Keeps the button the keyboard reached in view.
        function reveal(item: Item) {
            const y = item.mapToItem(body, 0, 0).y;
            if (y < flickable.contentY)
                flickable.contentY = y;
            else if (y + item.height > flickable.contentY + flickable.height)
                flickable.contentY = y + item.height - flickable.height;
        }

        objectName: "onlineBody"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: separator.bottom
        anchors.bottom: footer.top
        contentHeight: body.implicitHeight
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        Column {
            id: body

            width: flickable.width
            padding: Theme.space4
            topPadding: Theme.space3
            spacing: Theme.space2

            readonly property real room: body.width - 2 * body.padding

            Note {
                objectName: "quotaNote"
                visible: SubtitleSearch.quotaFull && SubtitleSearch.state === "results"
                text: {
                    Fmt.revision;
                    if (SubtitleSearch.quotaResetAt === 0)
                    //% "Daily download limit reached. Playback is not affected."
                    return qsTrId("quota_full_no_time");
                    //% "Daily download limit reached. Resets at %1. Playback is not affected."
                    return qsTrId("quota_full").arg(Fmt.timeOfDay(SubtitleSearch.quotaResetAt));
                }
            }

            Note {
                objectName: "downloadFailedNote"
                visible: SubtitleSearch.downloadFailed && SubtitleSearch.state === "results"
                //% "The subtitles couldn’t be downloaded. Playback is not affected."
                text: qsTrId("os_download_failed")
                //% "Try again"
                actionText: qsTrId("retry")
                onActionTriggered: SubtitleSearch.retryDownload()
            }

            // ---------------------------------------------------------------- searching
            Row {
                visible: SubtitleSearch.state === "searching"
                spacing: Theme.space2
                bottomPadding: Theme.space2

                Spinner {
                    anchors.verticalCenter: parent.verticalCenter
                }

                AppText {
                    objectName: "searchingText"
                    anchors.verticalCenter: parent.verticalCenter
                    //% "Searching…"
                    text: qsTrId("searching")
                    color: Theme.colorTextSecondary
                    font.pixelSize: Theme.typeCaptionSize
                    Accessible.role: Accessible.StatusBar
                }
            }

            Repeater {
                model: SubtitleSearch.state === "searching" ? 4 : 0

                ResultFrame {
                    width: body.room
                    height: Theme.space16

                    Skeleton {
                        x: Theme.trackItemPadding
                        y: Theme.trackItemPadding
                        width: parent.width - Theme.space12
                        height: Theme.space4
                    }

                    Skeleton {
                        x: Theme.trackItemPadding
                        anchors.bottom: parent.bottom
                        anchors.bottomMargin: Theme.trackItemPadding
                        width: parent.width / 2
                        height: Theme.space3
                    }
                }
            }

            // ---------------------------------------------------------------- results
            Repeater {
                id: results

                model: SubtitleSearch

                ResultRow {
                    width: body.room
                }
            }

            // ---------------------------------------------------------------- nothing to show
            Message {
                objectName: "noAccountMessage"
                visible: SubtitleSearch.state === "noAccount"
                iconName: "user"
                //% "No OpenSubtitles account set up"
                title: qsTrId("os_noaccount")
                //% "Enter your account details in Settings > Subtitles to search for subtitles."
                text: qsTrId("os_noaccount_text")

                SettingsButton {}
                FileButton {}
            }

            Message {
                objectName: "authMessage"
                visible: SubtitleSearch.state === "auth"
                iconName: "circle-x"
                failure: true
                //% "Sign-in failed"
                title: qsTrId("os_autherr")
                //% "Username, password or API key is invalid."
                text: qsTrId("os_autherr_text")

                SettingsButton {}
            }

            Message {
                objectName: "errorMessage"
                visible: SubtitleSearch.state === "error"
                iconName: "circle-x"
                failure: true
                //% "Couldn’t connect"
                title: qsTrId("os_neterr")
                //% "OpenSubtitles couldn’t be reached. Playback was not affected."
                text: qsTrId("os_neterr_text")

                AppButton {
                    objectName: "retrySearch"
                    variant: "primary"
                    size: "sm"
                    iconName: "rotate-ccw"
                    //% "Try again"
                    text: qsTrId("retry")
                    onClicked: SubtitleSearch.search()
                }
            }

            Message {
                objectName: "emptyMessage"
                visible: SubtitleSearch.state === "empty"
                iconName: "search"
                //% "No subtitles found"
                title: qsTrId("os_none")
                //% "Change the language filter or load a file from your computer."
                text: qsTrId("os_none_text")

                FileButton {}
            }
        }
    }

    Item {
        id: footer

        anchors.bottom: parent.bottom
        width: parent.width
        height: source.implicitHeight + 2 * Theme.space3

        Rectangle {
            width: parent.width
            height: Theme.borderWidth
            color: Theme.colorPlayerBorder
        }

        AppText {
            objectName: "quotaLeft"
            anchors.left: parent.left
            anchors.leftMargin: Theme.space4
            anchors.right: source.left
            anchors.rightMargin: Theme.space2
            anchors.verticalCenter: parent.verticalCenter
            visible: SubtitleSearch.remainingDownloads >= 0 && SubtitleSearch.allowedDownloads > 0
                     && SubtitleSearch.state !== "noAccount" && SubtitleSearch.state !== "auth"
            //% "Left today: %1 / %2"
            text: qsTrId("quota_left").arg(SubtitleSearch.remainingDownloads).arg(SubtitleSearch.allowedDownloads)
            color: Theme.colorTextTertiary
            font.pixelSize: Theme.typeCaptionSize
        }

        AppText {
            id: source

            anchors.right: parent.right
            anchors.rightMargin: Theme.space4
            anchors.verticalCenter: parent.verticalCenter
            text: "opensubtitles.com" // i18n-allow: address of the service
            color: Theme.colorTextTertiary
            font.pixelSize: Theme.typeCaptionSize
        }
    }

    component SettingsButton: AppButton {
        objectName: "goToSettings"
        variant: "primary"
        size: "sm"
        //% "Go to Settings"
        text: qsTrId("go_settings")
        onClicked: panel.settingsRequested()
    }

    component FileButton: AppButton {
        objectName: "onlineLoadFromFile"
        size: "sm"
        iconName: "file-up"
        //% "Load from file"
        text: qsTrId("load_from_file")
        onClicked: panel.loadFromFileRequested()
    }

    component ResultFrame: Rectangle {
        radius: Theme.radiusSm
        color: "transparent"
        border.width: Theme.borderWidth
        border.color: Theme.colorPlayerBorder
    }

    component ResultRow: ResultFrame {
        id: row

        required property int index
        required property string name
        required property string language
        required property int downloads
        required property bool hashMatch
        required property bool downloaded
        required property bool busy

        objectName: "result_" + row.index
        implicitHeight: Math.max(texts.implicitHeight, downloadButton.implicitHeight) + 2 * Theme.trackItemPadding
        color: rowHover.hovered ? Theme.colorHoverOverlay : "transparent"
        Accessible.role: Accessible.ListItem
        Accessible.name: row.name

        HoverHandler {
            id: rowHover
        }

        Column {
            id: texts

            anchors.left: parent.left
            anchors.right: downloadButton.left
            anchors.top: parent.top
            anchors.margins: Theme.trackItemPadding
            spacing: Theme.playerControlGap

            AppText {
                objectName: "resultName"
                width: parent.width
                text: row.name
                font.family: Theme.fontFamilyMono
                font.pixelSize: Theme.typeCaptionSize
                wrapMode: Text.WrapAnywhere
                maximumLineCount: 3
            }

            Flow {
                width: parent.width
                spacing: Theme.playerControlGap

                Badge {
                    objectName: "resultLanguage"
                    text: row.language
                }

                AppText {
                    objectName: "resultDownloads"
                    height: Theme.badgeHeight
                    verticalAlignment: Text.AlignVCenter
                    text: {
                        Fmt.revision;
                        //% "%1 downloads"
                        return qsTrId("downloads").arg(Fmt.count(row.downloads));
                    }
                    color: Theme.colorTextTertiary
                    font.pixelSize: Theme.typeCaptionSize
                }

                Badge {
                    objectName: "resultMatch"
                    visible: row.hashMatch
                    variant: "info"
                    iconName: "check"
                    //% "Matches this file"
                    text: qsTrId("matches_file")
                }

                Badge {
                    objectName: "resultDownloaded"
                    visible: row.downloaded
                    variant: "watched"
                    //% "Downloaded"
                    text: qsTrId("sub_downloaded")
                }
            }
        }

        AppButton {
            id: downloadButton

            objectName: "download_" + row.index
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: Theme.trackItemPadding
            size: "sm"
            iconName: row.downloaded ? "check" : "download"
            loading: row.busy
            enabled: row.busy || (!SubtitleSearch.downloading && (row.downloaded || !SubtitleSearch.quotaFull))
            text: row.downloaded ?
                      //% "Use"
                      qsTrId("use_subtitle") :
                      //% "Download"
                      qsTrId("download")
            Accessible.name: [downloadButton.text, row.name].join(": ")
            onClicked: SubtitleSearch.download(row.index)
            onActiveFocusChanged: {
                if (downloadButton.activeFocus)
                flickable.reveal(row);
            }
        }
    }

    component Note: Rectangle {
        id: note

        property string text: ""
        property string actionText: ""

        signal actionTriggered

        width: body.room
        implicitHeight: noteColumn.implicitHeight + 2 * Theme.space3
        radius: Theme.radiusSm
        color: Theme.colorDangerSubtle
        Accessible.role: Accessible.AlertMessage
        Accessible.name: note.text

        AppIcon {
            id: noteIcon

            x: Theme.space3
            y: Theme.space3
            name: "triangle-alert"
            size: Theme.iconSizeSm
            color: Theme.colorDanger
        }

        Column {
            id: noteColumn

            anchors.left: noteIcon.right
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: Theme.space3
            spacing: Theme.space2

            AppText {
                objectName: "noteText"
                width: parent.width
                text: note.text
                font.pixelSize: Theme.typeCaptionSize
                wrapMode: Text.Wrap
            }

            AppButton {
                objectName: "noteAction"
                visible: note.actionText !== ""
                size: "sm"
                iconName: "rotate-ccw"
                text: note.actionText
                onClicked: note.actionTriggered()
            }
        }
    }

    component Message: Column {
        id: message

        property string iconName: ""
        property bool failure: false
        property string title: ""
        property string text: ""
        default property alias buttons: buttonRow.data

        width: body.room
        topPadding: Theme.space8
        spacing: Theme.space2

        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            width: Theme.messageIconCircle
            height: Theme.messageIconCircle
            radius: width / 2
            color: message.failure ? Theme.colorDangerSubtle : Theme.colorHoverOverlay

            AppIcon {
                anchors.centerIn: parent
                name: message.iconName
                size: Theme.iconSizeLg
                color: message.failure ? Theme.colorDanger : Theme.colorTextTertiary
            }
        }

        AppText {
            objectName: "messageTitle"
            width: parent.width
            topPadding: Theme.space2
            horizontalAlignment: Text.AlignHCenter
            text: message.title
            font.pixelSize: Theme.typeH3Size
            font.weight: Theme.fontWeightBold
            wrapMode: Text.Wrap
            Accessible.role: Accessible.Heading
        }

        AppText {
            width: parent.width
            bottomPadding: Theme.space2
            horizontalAlignment: Text.AlignHCenter
            text: message.text
            color: Theme.colorTextSecondary
            font.pixelSize: Theme.typeLabelSize
            wrapMode: Text.Wrap
        }

        Row {
            id: buttonRow

            anchors.horizontalCenter: parent.horizontalCenter
            spacing: Theme.space2
        }
    }
}
