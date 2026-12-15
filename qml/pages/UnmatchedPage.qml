// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import Makara

// Unmatched files (S-07, US-019; s07-unmatched): every file without a movie or series, with the reason, "Play" (works
// without a match) and "Match" (matchRequested: FixMatchDialog, opened by AppShell). Extras follow in a closed group. "All files
// are matched" when there is none. The ListView is the page's scroller (AppPage.flickable): a new library may have
// thousands of rows here.
//
// Keyboard (NFR-11): Tab reaches the current row's buttons; Up / Down (Page Up / Page Down, Home / End) move to the
// same button of another row.
AppPage {
    id: page

    // There is no Unmatched without an AppContext (tools, QML loaded on its own).
    readonly property int fileCount: Unmatched ? Unmatched.fileCount : 0
    readonly property alias list: list
    readonly property int listWidth: Math.max(0, Math.min(Theme.unmatchedMaxWidth, page.width) - 2 * page.gutter)

    signal matchRequested(real fileId)

    objectName: "unmatchedPage"
    //% "Unmatched"
    title: qsTrId("nav_unmatched")
    titleVisible: false
    flickable: list
    Component.onCompleted: {
        if (Unmatched)
        Unmatched.load();
    }

    body: [
        ListView {
            id: list

            // The button the arrow keys stay on: false = "Play", true = "Match".
            property bool onMatch: false

            readonly property real minContentY: list.originY
            readonly property real maxContentY: Math.max(list.minContentY, list.originY + list.contentHeight
                                                         + list.bottomMargin - list.height)

            // The current delegate (takeFocus(), matchFocused). Not a binding: onCurrentItemChanged would read the old one.
            function currentCell(): var {
            return list.currentItem;
        }

            // Scrolls the current row below the top bar; the first one together with the page's heading.
            function ensureCurrentVisible() {
                const item = list.currentItem;
                if (!item)
                return;
                let y = list.contentY;
                if (item.y + item.height + Theme.space4 > y + list.height)
                y = item.y + item.height + Theme.space4 - list.height;
                if (item.y - Theme.topbarHeight - Theme.space4 < y)
                y = item.y - Theme.topbarHeight - Theme.space4;
                if (list.currentIndex === 0)
                y = list.minContentY;
                list.contentY = Math.max(list.minContentY, Math.min(y, list.maxContentY));
            }

                function focusCurrent() {
                    if (list.currentItem)
                    list.currentCell().takeFocus(list.onMatch);
                    list.ensureCurrentVisible();
                }

                    function moveCurrent(index: int) {
                    if (list.count === 0)
                    return;
                    if (list.currentItem)
                    list.onMatch = list.currentCell().matchFocused;
                    list.currentIndex = Math.max(0, Math.min(index, list.count - 1));
                    list.focusCurrent();
                }

                    function rowsPerScreen(): int {
                                                  const height = list.currentItem ? list.currentItem.height :
                                                                                    list.height;
                                                  return Math.max(1, Math.floor((list.height - Theme.topbarHeight)
                                                                                / height) - 1);
                                              }

                    objectName: "unmatchedList"
                    width: parent ? parent.width : 0
                    height: parent ? parent.height : 0
                    model: Unmatched
                    bottomMargin: Theme.space12
                    boundsBehavior: Flickable.StopAtBounds
                    keyNavigationEnabled: false
                    highlightFollowsCurrentItem: false
                    Accessible.role: Accessible.List
                    Accessible.name: page.title
                    onActiveFocusChanged: {
                        if (list.activeFocus)
                            list.ensureCurrentVisible();
                    }
                    // The row with the focus is gone (matched meanwhile): on to the one in its place.
                    onCurrentItemChanged: {
                        if (list.activeFocus)
                            list.focusCurrent();
                    }
                    Keys.onPressed: event => {
                                        switch (event.key) {
                                            case Qt.Key_Down:
                                            list.moveCurrent(list.currentIndex + 1);
                                            break;
                                            case Qt.Key_Up:
                                            list.moveCurrent(list.currentIndex - 1);
                                            break;
                                            case Qt.Key_PageDown:
                                            list.moveCurrent(list.currentIndex + list.rowsPerScreen());
                                            break;
                                            case Qt.Key_PageUp:
                                            list.moveCurrent(list.currentIndex - list.rowsPerScreen());
                                            break;
                                            case Qt.Key_Home:
                                            list.moveCurrent(0);
                                            break;
                                            case Qt.Key_End:
                                            list.moveCurrent(list.count - 1);
                                            break;
                                            default:
                                            return;
                                        }
                                        event.accepted = true;
                                    }

                    T.ScrollBar.vertical: AppScrollBar {
                        parent: list.parent
                        x: list.parent ? list.parent.width - width : 0
                        y: Theme.topbarHeight
                        height: list.height - Theme.topbarHeight
                    }

                    header: Column {
                        x: page.gutter
                        width: page.listWidth
                        topPadding: Theme.topbarHeight + Theme.space8
                        bottomPadding: Theme.space5

                        Item {
                            width: parent.width
                            height: titleText.height

                            AppText {
                                id: titleText

                                objectName: "pageTitle"
                                text: page.title
                                font.pixelSize: Theme.typeH1Size
                                font.weight: Theme.fontWeightBold
                                font.letterSpacing: Theme.letterSpacingTight
                                lineHeight: Theme.typeH1Line
                                lineHeightMode: Text.FixedHeight
                                Accessible.role: Accessible.Heading
                            }

                            AppText {
                                objectName: "countText"
                                x: titleText.width + Theme.pageHeadGap
                                anchors.baseline: titleText.baseline
                                visible: page.fileCount > 0
                                //% "%n files"
                                text: qsTrId("file_count", page.fileCount)
                                color: Theme.colorTextTertiary
                                font.pixelSize: Theme.typeLabelSize
                            }
                        }

                        AppText {
                            objectName: "unmatchedLead"
                            width: Math.min(parent.width, Theme.unmatchedLeadMaxWidth)
                            topPadding: Theme.space4
                            visible: page.fileCount > 0
                            //% "These files don’t appear in rows or grids. Match them to add them to your library, or play them as they are."
                            text: qsTrId("unmatched_lead")
                            color: Theme.colorTextSecondary
                            lineHeight: Theme.typeBodyLine
                            lineHeightMode: Text.FixedHeight
                            wrapMode: Text.Wrap
                        }

                        EmptyState {
                            width: parent.width
                            topPadding: Theme.emptyPadding
                            bottomPadding: Theme.emptyPadding
                            visible: page.fileCount === 0
                            iconName: "check"
                            iconColor: Theme.colorSuccess
                            //% "All files are matched"
                            title: qsTrId("all_matched")
                            //% "Every file in your library is linked to a movie or show."
                            text: qsTrId("all_matched_text")
                        }
                    }

                    delegate: Item {
                        id: cell

                        required property int index
                        required property var model
                        readonly property bool extrasHeader: cell.model.extrasHeader ?? false
                        readonly property bool current: cell.ListView.isCurrentItem
                        readonly property bool matchFocused: fileRow.matchButton.activeFocus
                        readonly property alias fileRow: fileRow
                        readonly property alias extrasButton: extrasButton

                        function takeFocus(match: bool) {
                            let target = match || !fileRow.available ? fileRow.matchButton : fileRow.playButton;
                            if (cell.extrasHeader)
                                target = extrasButton;
                            target.forceActiveFocus(Qt.TabFocusReason);
                        }

                        objectName: "unmatchedCell"
                        width: list.width
                        height: cell.extrasHeader ? extrasButton.height + 2 * Theme.space4 : fileRow.implicitHeight

                        UnmatchedRow {
                            id: fileRow

                            x: page.gutter
                            width: page.listWidth
                            visible: !cell.extrasHeader
                            fileName: cell.model.fileName ?? ""
                            folderPath: cell.model.folderPath ?? ""
                            reason: cell.model.reason ?? ""
                            isEpisode: cell.model.episode ?? false
                            savedPosition: cell.model.savedPosition ?? 0
                            available: cell.model.available ?? true
                            first: cell.index === 0 || cell.index === page.fileCount + 1
                            last: cell.index === page.fileCount - 1 || cell.index === list.count - 1
                            current: cell.current
                            onPlayClicked: Unmatched.play(cell.model.fileId)
                            onMatchClicked: page.matchRequested(cell.model.fileId)
                        }

                        AppButton {
                            id: extrasButton

                            objectName: "extrasButton"
                            x: page.gutter
                            anchors.verticalCenter: parent.verticalCenter
                            visible: cell.extrasHeader
                            variant: "ghost"
                            size: "sm"
                            iconName: Unmatched && Unmatched.extrasShown ? "chevron-down" : "chevron-right"
                            focusPolicy: cell.current ? Qt.TabFocus : Qt.NoFocus
                            text: {
                                Fmt.revision;
                                //% "Extras (%1)"
                                return qsTrId("extras_group").arg(Fmt.count(Unmatched ? Unmatched.extraCount : 0));
                            }
                            Accessible.checkable: true
                            Accessible.checked: !!Unmatched && Unmatched.extrasShown
                            onClicked: Unmatched.extrasShown = !Unmatched.extrasShown
                        }
                    }
                }
    ]
            }
