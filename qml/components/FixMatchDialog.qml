// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import Makara

// "Fix match" (S-07, US-020; s07-unmatched "fix-*"): searches TMDB for the file's movie or show and binds it to the
// chosen result. Opens by itself when `FixMatch` has something to fix (FixMatch.openFile / openItem) and stays open
// until the match is applied. "Cancel" and Esc change nothing.
//
// Keyboard: Enter in a field searches; Up / Down move in the results, Space / Enter choose one.
AppDialog {
    id: dialog

    // TMDB id of the chosen result; 0 = none.
    property int selectedId: 0
    readonly property string matchState: FixMatch ? FixMatch.state : "idle"
    readonly property string error: FixMatch ? FixMatch.error : ""
    readonly property bool busy: dialog.matchState === "applying"
    readonly property alias movieButton: movieButton
    readonly property alias seriesButton: seriesButton
    readonly property alias titleField: titleField
    readonly property alias yearField: yearField
    readonly property alias searchButton: searchButton
    readonly property alias resultList: resultList

    function search() {
        dialog.selectedId = 0;
        FixMatch.search(titleField.text, yearField.text);
    }

    width: Math.min(Theme.dialogWidthLg, (dialog.parent ? dialog.parent.width : Theme.dialogWidthLg) - 2 * Theme.space6)
    //% "Fix match"
    title: qsTrId("fix_match")
    //% "Applying…"
    acceptText: dialog.busy ? qsTrId("applying") :
                              //% "Apply"
                              qsTrId("apply")
    acceptEnabled: dialog.selectedId !== 0
    acceptLoading: dialog.busy
    acceptCloses: false
    onAccepted: FixMatch.apply(dialog.selectedId)
    onOpened: titleField.forceActiveFocus(Qt.ActiveWindowFocusReason)
    onClosed: FixMatch.close()

    Connections {
        function onApplied() {
            dialog.close();
        }

        function onOpened() {
            dialog.selectedId = 0;
            titleField.text = FixMatch.title;
            yearField.text = FixMatch.year;
            dialog.open();
        }

        function onSeriesChanged() {
            dialog.selectedId = 0;
        }

        target: FixMatch
    }

    component Note: Rectangle {
        id: note

        property string iconName: "info"
        property bool monospace: false
        property color iconColor: Theme.colorTextSecondary
        property alias text: noteText.text
        property alias textColor: noteText.color
        default property alias extra: noteRow.data

        Layout.fillWidth: true
        implicitHeight: noteRow.implicitHeight + 2 * Theme.space2
        radius: Theme.radiusSm
        color: Theme.colorBgSurface

        RowLayout {
            id: noteRow

            anchors.left: parent.left
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            anchors.leftMargin: Theme.space3
            anchors.rightMargin: Theme.space3
            spacing: Theme.space2

            AppIcon {
                visible: note.iconName !== ""
                name: note.iconName
                size: Theme.iconSizeSm
                color: note.iconColor
            }

            AppText {
                id: noteText

                objectName: "noteText"
                Layout.fillWidth: true
                color: Theme.colorTextSecondary
                font.family: note.monospace ? Theme.fontFamilyMono : Theme.fontFamilyUi
                font.pixelSize: Theme.typeCaptionSize
                // File names break anywhere; two lines show any usual one.
                wrapMode: note.monospace ? Text.WrapAnywhere : Text.Wrap
                maximumLineCount: note.monospace ? 2 : 4
                elide: Text.ElideRight
            }
        }
    }

    component Segment: ControlBase {
        id: segment

        property string text: ""
        property bool checked: false

        implicitHeight: Theme.controlHeightSm
        implicitWidth: segment.implicitContentWidth + 2 * Theme.space4
        enabled: !dialog.busy
        Accessible.role: Accessible.RadioButton
        Accessible.name: segment.text
        Accessible.checkable: true
        Accessible.checked: segment.checked

        background: Rectangle {
            radius: height / 2
            color: segment.checked ? Theme.colorBgSurface3 : "transparent"

            FocusRing {
                radius: parent.radius
                shown: segment.visualFocus
            }
        }

        contentItem: AppText {
            text: segment.text
            color: segment.checked || segment.hot ? Theme.colorTextPrimary : Theme.colorTextSecondary
            font.pixelSize: Theme.typeLabelSize
            font.weight: Theme.fontWeightMedium
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
    }

    component FieldLabel: AppText {
        font.pixelSize: Theme.typeLabelSize
        font.weight: Theme.fontWeightSemibold
    }

    Note {
        objectName: "fixFileName"
        iconName: ""
        monospace: true
        text: FixMatch ? FixMatch.fileName : ""
    }

    GridLayout {
        Layout.fillWidth: true
        Layout.topMargin: Theme.space1
        columns: 4
        columnSpacing: Theme.space3
        rowSpacing: Theme.fieldGap

        FieldLabel {
            //% "Type"
            text: qsTrId("type")
        }

        FieldLabel {
            //% "Title"
            text: qsTrId("name")
        }

        FieldLabel {
            Layout.columnSpan: 2
            //% "Year"
            text: qsTrId("year")
        }

        Rectangle {
            implicitWidth: segments.implicitWidth + 2 * Theme.segmentPadding
            implicitHeight: Theme.controlHeight
            radius: height / 2
            color: Theme.colorBgBase
            border.width: Theme.borderWidth
            border.color: Theme.colorBorder

            Row {
                id: segments

                anchors.centerIn: parent

                Segment {
                    id: movieButton

                    objectName: "fixMovie"
                    //% "Movie"
                    text: qsTrId("movie")
                    checked: !!FixMatch && !FixMatch.series
                    onClicked: FixMatch.series = false
                }

                Segment {
                    id: seriesButton

                    objectName: "fixSeries"
                    //% "TV show"
                    text: qsTrId("series")
                    checked: !!FixMatch && FixMatch.series
                    onClicked: FixMatch.series = true
                }
            }
        }

        AppTextField {
            id: titleField

            objectName: "fixTitle"
            Layout.fillWidth: true
            enabled: !dialog.busy
            Accessible.name: qsTrId("name")
            onAccepted: dialog.search()
        }

        AppTextField {
            id: yearField

            objectName: "fixYear"
            Layout.preferredWidth: Theme.fixYearWidth
            enabled: !dialog.busy
            //% "Optional"
            placeholderText: qsTrId("optional")
            inputMethodHints: Qt.ImhDigitsOnly
            validator: RegularExpressionValidator {
                regularExpression: /(?:19|20)\d\d/
            }
            Accessible.name: qsTrId("year")
            onAccepted: dialog.search()
        }

        AppButton {
            id: searchButton

            objectName: "fixSearch"
            enabled: titleField.text.trim() !== "" && (yearField.length === 0 || yearField.acceptableInput) &&
                     !dialog.busy

            loading: dialog.matchState === "searching"
            iconName: "search"
            //% "Search"
            text: qsTrId("search_btn")
            onClicked: dialog.search()
        }
    }

    Note {
        objectName: "fixError"
        visible: dialog.error !== ""
        color: Theme.colorDangerSubtle
        iconName: "triangle-alert"
        iconColor: Theme.colorDanger
        textColor: Theme.colorTextPrimary
        text: dialog.error === "key" ?
                  //% "The TMDB key is invalid or not set."
                  qsTrId("fix_err_key") :
                  //% "Couldn’t reach TMDB. Check your internet connection and try again."
                  qsTrId("fix_err_net")
        Accessible.role: Accessible.AlertMessage
        Accessible.name: text

        AppButton {
            objectName: "fixSettings"
            visible: dialog.error === "key"
            size: "sm"
            //% "Go to Settings"
            text: qsTrId("go_settings")
            onClicked: {
                dialog.close();
                Router.openSettings("tmdb");
            }
        }
    }

    Item {
        id: resultArea

        Layout.fillWidth: true
        // One height for every state, so the dialog does not jump; less in a low window.
        Layout.preferredHeight: Math.max(Theme.fixResultsMinHeight, Math.min(Theme.fixResultsHeight, (dialog.parent
                                                                                                      ? dialog.parent.height :
                                                                                                        0) - Theme.fixDialogChrome))
        visible: ["searching", "results", "none", "applying"].includes(dialog.matchState)

        Column {
            objectName: "fixSkeleton"
            anchors.fill: parent
            clip: true
            spacing: Theme.space2
            visible: dialog.matchState === "searching"

            Repeater {
                model: 3

                Rectangle {
                    width: parent.width
                    height: Theme.fixPosterHeight + 2 * Theme.fixRowPadding
                    radius: Theme.radiusMd
                    color: "transparent"
                    border.width: Theme.borderWidth
                    border.color: Theme.colorBorder

                    Skeleton {
                        id: posterSkeleton

                        x: Theme.fixRowPadding
                        y: Theme.fixRowPadding
                        width: Theme.fixPosterWidth
                        height: Theme.fixPosterHeight
                    }

                    Skeleton {
                        id: titleSkeleton

                        anchors.left: posterSkeleton.right
                        anchors.top: posterSkeleton.top
                        anchors.leftMargin: Theme.space3
                        width: parent.width * 0.4
                        height: Theme.typeLabelSize
                    }

                    Skeleton {
                        anchors.left: titleSkeleton.left
                        anchors.top: titleSkeleton.bottom
                        anchors.topMargin: Theme.space3
                        width: parent.width * 0.7
                        height: Theme.typeLabelSize
                    }
                }
            }
        }

        EmptyState {
            objectName: "fixNone"
            anchors.centerIn: parent
            width: parent.width
            visible: dialog.matchState === "none"
            iconName: "search"
            //% "No results found"
            title: qsTrId("no_results")
            //% "Try a shorter title, removing the year or switching the type."
            text: qsTrId("fix_none_hint")
        }

        ListView {
            id: resultList

            function moveCurrent(step: int) {
                resultList.currentIndex = Math.max(0, Math.min(resultList.currentIndex + step, resultList.count - 1));
                if (resultList.currentItem)
                    resultList.currentItem.forceActiveFocus(Qt.TabFocusReason);
            }

            objectName: "fixResults"
            anchors.fill: parent
            clip: true
            visible: dialog.matchState === "results" || dialog.busy
            enabled: !dialog.busy
            model: FixMatch ? FixMatch.results : []
            spacing: Theme.space2
            boundsBehavior: Flickable.StopAtBounds
            keyNavigationEnabled: false
            Accessible.role: Accessible.List
            //% "Results"
            Accessible.name: qsTrId("results")
            Keys.onDownPressed: resultList.moveCurrent(1)
            Keys.onUpPressed: resultList.moveCurrent(-1)

            T.ScrollBar.vertical: AppScrollBar {}

            delegate: ControlBase {
                id: row

                required property int index
                required property var modelData
                readonly property bool checked: dialog.selectedId === row.modelData.tmdbId
                readonly property string yearText: row.modelData.year === "" ? "" : `(${row.modelData.year})`

                objectName: "fixResult"
                width: ListView.view.width - Theme.space3
                height: Theme.fixPosterHeight + 2 * Theme.fixRowPadding
                padding: Theme.fixRowPadding
                focusPolicy: row.ListView.isCurrentItem ? Qt.TabFocus : Qt.NoFocus
                Accessible.role: Accessible.RadioButton
                Accessible.name: [row.modelData.title, row.yearText].join(" ").trim()
                Accessible.description: row.modelData.overview
                Accessible.checkable: true
                Accessible.checked: row.checked
                onClicked: {
                    resultList.currentIndex = row.index;
                    dialog.selectedId = row.modelData.tmdbId;
                }

                background: Rectangle {
                    radius: Theme.radiusMd
                    color: row.checked ? Theme.colorAccentSubtle : "transparent"
                    border.width: Theme.borderWidth
                    border.color: row.checked ? Theme.colorAccent : row.hot ? Theme.colorBorderStrong :
                                                                              Theme.colorBorder

                    FocusRing {
                        radius: Theme.radiusMd
                        shown: row.visualFocus
                    }
                }

                contentItem: RowLayout {
                    spacing: Theme.space3

                    Rectangle {
                        Layout.alignment: Qt.AlignTop
                        implicitWidth: Theme.fixPosterWidth
                        implicitHeight: Theme.fixPosterHeight
                        color: Theme.colorBgSurface3

                        AppIcon {
                            anchors.centerIn: parent
                            visible: poster.status !== Image.Ready
                            name: FixMatch && FixMatch.series ? "tv" : "film"
                            size: Theme.iconSizeSm
                            color: Theme.colorTextTertiary
                        }

                        Image {
                            id: poster

                            objectName: "fixPoster"
                            anchors.fill: parent
                            source: row.modelData.poster
                            asynchronous: true
                            fillMode: Image.PreserveAspectCrop
                        }
                    }

                    ColumnLayout {
                        Layout.alignment: Qt.AlignTop
                        Layout.fillWidth: true
                        spacing: Theme.space1

                        Row {
                            id: heading

                            Layout.fillWidth: true
                            spacing: Theme.space1

                            AppText {
                                id: resultTitle

                                objectName: "fixResultTitle"
                                width: Math.min(implicitWidth, heading.width - resultYear.width - heading.spacing)
                                text: row.modelData.title
                                font.pixelSize: Theme.typeLabelSize
                                font.weight: Theme.fontWeightBold
                                elide: Text.ElideRight
                            }

                            AppText {
                                id: resultYear

                                objectName: "fixResultYear"
                                text: row.yearText
                                color: Theme.colorTextTertiary
                                font.pixelSize: Theme.typeLabelSize
                            }
                        }

                        AppText {
                            objectName: "fixResultOverview"
                            Layout.fillWidth: true
                            text: row.modelData.overview
                            color: Theme.colorTextSecondary
                            font.pixelSize: Theme.typeCaptionSize
                            wrapMode: Text.Wrap
                            maximumLineCount: 2
                            elide: Text.ElideRight
                        }
                    }
                }
            }
        }
    }

    Note {
        objectName: "fixSeriesNote"
        visible: !!FixMatch && FixMatch.series && FixMatch.episodeCount > 1 && dialog.selectedId !== 0
        text: {
            Fmt.revision;
            //% "All %1 episodes in this group will be linked to the show you choose."
            return qsTrId("fix_series_note").arg(Fmt.count(FixMatch ? FixMatch.episodeCount : 0));
        }
    }
}
