// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import Makara

// Home (S-01 / S-02; US-002 - US-005). Follows `Library.mode` (HomeViewModel):
//   setup      the setup screen (SetupView: TMDB step, "Add library folder"; add errors as toasts)
//   preparing  "Preparing your library", the scan progress card and the "Recently added" shelf filling up
//   home       the featured item (Hero, full width under the transparent top bar), "Continue watching" (hidden while
//              empty; a card plays at once, its "…" menu has details / watched / remove, the
//              last one asks first), "Recently added"
//              and the genre shelves (US-028; title and "See all" open the genre's grid)
// Without a TMDB key (none stored, no MAKARA_TMDB_API_KEY) a warning banner with "Go to Settings" sits under the top
// bar (s02-home #nokey, US-001); the app keeps working. Below it one strip per disk that is not connected (can be
// closed, US-021) or whose ID is on several disks (US-033, "Details" opens Settings > Library). The header slot keeps the full-width notices and the hero.
AppPage {
    id: page

    readonly property alias noKeyBanner: noKeyBanner
    readonly property alias diskBanners: diskBanners
    readonly property alias hero: hero
    readonly property alias setupView: setupView
    readonly property alias scanCard: scanCard
    readonly property alias continueShelf: continueShelf
    readonly property alias continueMenu: continueMenu
    readonly property alias removeDialog: removeDialog
    readonly property alias recentShelf: recentShelf
    readonly property alias genreShelves: genreShelves
    // There is no Library without an AppContext (tools, QML loaded on its own): the setup screen then.
    readonly property string mode: Library ? Library.mode : "setup"
    // Stand-ins without a Library (default values: no item, idle).
    property homeHero noHero
    property scanState noScan

    objectName: "homePage"
    //% "Home"
    title: qsTrId("nav_home")
    titleVisible: false
    transparentTopBar: page.mode === "home" && !noKeyBanner.visible && diskBanners.count === 0
    header: [
        Banner {
            id: noKeyBanner

            objectName: "noKeyBanner"
            width: page.width
            horizontalPadding: page.gutter
            kind: "warning"
            iconName: "key"
            //% "No TMDB key: posters and details can’t be downloaded."
            text: qsTrId("banner_nokey")
            //% "Go to Settings"
            actionText: qsTrId("go_settings")
            actionVariant: "primary"
            // Only once the stored key is known: no flash of the banner while the keychain is read. There is no
            // TmdbSettings without an AppContext (tools, QML loaded on its own).
            visible: !!TmdbSettings && TmdbSettings.loaded && !TmdbSettings.hasKey
            onActionTriggered: Router.openSettings("tmdb")
        },
        Column {
            width: page.width
            visible: diskBanners.count > 0

            Repeater {
                id: diskBanners

                model: Library ? Library.banners : null

                Banner {
                    id: diskBanner

                    required property int index
                    required property string diskName
                    required property bool duplicate
                    readonly property string message: {
                        if (diskBanner.duplicate)
                            //% "Disk ID found on more than one disk: %1. Affected folders are kept offline for safety."
                            return qsTrId("banner_uuid");
                        //% "%1 is not connected. Items on this disk are dimmed; connect the disk to play them."
                        return qsTrId("banner_offline");
                    }

                    objectName: "diskBanner"
                    width: page.width
                    horizontalPadding: page.gutter
                    kind: diskBanner.duplicate ? "error" : "info"
                    iconName: diskBanner.duplicate ? "triangle-alert" : "unplug"
                    text: diskBanner.message.arg(Fmt.bold(diskBanner.diskName))
                    textFormat: Text.StyledText
                    plainText: diskBanner.message.arg(diskBanner.diskName)
                    //% "Details"
                    actionText: diskBanner.duplicate ? qsTrId("details") : ""
                    closable: !diskBanner.duplicate
                    onActionTriggered: Router.openSettings("library")
                    onDismissed: {
                        // The keyboard goes on behind the strip.
                        const next = diskBanner.closeButton.activeFocus ? diskBanner.closeButton.nextItemInFocusChain() :
                                                                          null;
                        Library.banners.dismiss(diskBanner.index);
                        if (next)
                            next.forceActiveFocus(Qt.TabFocusReason);
                    }
                }
            }
        },
        Hero {
            id: hero

            objectName: "hero"
            width: page.width
            height: Math.round(page.height * (page.compact ? Theme.heroHeightRatioSm : Theme.heroHeightRatio))
            visible: page.mode === "home"
            compact: page.compact
            gutter: page.gutter
            item: Library ? Library.homeHero : page.noHero
            onPlayClicked: Library.playHero()
            onDetailsClicked: Library.openHeroDetails()
        }
    ]

    SetupView {
        id: setupView

        x: (page.contentColumn.width - setupView.width) / 2
        width: Math.min(Theme.setupMaxWidth, page.contentColumn.width)
        visible: page.mode === "setup"
        onAddFailed: (messageId, path) => page.toastRequested(messageId, "error", [], path)
    }

    AppText {
        objectName: "preparingTitle"
        width: page.contentColumn.width
        visible: page.mode === "preparing"
        //% "Preparing your library"
        text: qsTrId("lib_preparing")
        font.pixelSize: Theme.typeH1Size
        font.weight: Theme.fontWeightBold
        font.letterSpacing: Theme.letterSpacingTight
        lineHeight: Theme.typeH1Line
        lineHeightMode: Text.FixedHeight
    }

    ScanProgressCard {
        id: scanCard

        objectName: "scanCard"
        width: page.contentColumn.width
        visible: page.mode === "preparing"
        scanState: Library ? Library.scanState : page.noScan
        itemCount: Library ? Library.itemCount : 0
    }

    Shelf {
        id: continueShelf

        objectName: "continueShelf"
        x: -page.gutter
        width: page.width
        visible: page.mode !== "setup" && continueShelf.count > 0
        gutter: page.gutter
        compact: page.compact
        variant: "landscape"
        //% "Continue watching"
        title: qsTrId("continue_watching")
        model: Library ? Library.continueModel : null
        onActivated: index => Library.playContinue(index)
        onContextMenuRequested: (index, item, x, y) => {
            const model = Library.continueModel;
            const row = model.index(index, 0);
            continueMenu.key = model.data(row, ContinueShelfModel.KeyRole);
            continueMenu.itemTitle = model.data(row, ContinueShelfModel.TitleRole);
            continueMenu.series = model.data(row, ContinueShelfModel.SeriesRole);
            continueMenu.popup(item, x, y);
        }
    }

    ContextMenu {
        id: continueMenu

        // The card the menu was opened for; rows may move while it is open.
        property string key: ""
        property string itemTitle: ""
        property bool series: false

        actions: [
            {
                id: "details",
                iconName: "info",
                //% "Details"
                text: qsTrId("details")
            },
            {
                id: "watched",
                iconName: "check",
                //% "Mark as watched"
                text: qsTrId("mark_watched")
            },
            {
                separator: true
            },
            {
                id: "remove",
                iconName: "eye-off",
                //% "Remove from row"
                text: qsTrId("remove_from_row")
            }
        ]
        onTriggered: actionId => {
            if (actionId === "details")
            Library.openContinueDetails(continueMenu.key);
            else if (actionId === "watched")
            Library.markContinueWatched(continueMenu.key);
            else
            removeDialog.ask(continueMenu.key, continueMenu.itemTitle, continueMenu.series);
        }
    }

    // Confirmation of "Remove from row"; AppDialog puts the focus on Cancel first.
    AppDialog {
        id: removeDialog

        property string key: ""
        property string itemTitle: ""
        property bool series: false

        function ask(key: string, itemTitle: string, series: bool) {
            removeDialog.key = key;
            removeDialog.itemTitle = itemTitle;
            removeDialog.series = series;
            removeDialog.open();
        }

        objectName: "removeContinueDialog"
        iconName: "eye-off"
        tone: "warning"
        //% "Remove “%1” from the row?"
        title: qsTrId("dlg_cw_remove_title").arg(removeDialog.itemTitle)
        //% "Remove"
        acceptText: qsTrId("remove")
        acceptVariant: "danger"
        onAccepted: Library.removeFromContinue(removeDialog.key)

        AppText {
            objectName: "removeContinueText"
            Layout.fillWidth: true
            text: removeDialog.series ?
                      //% "The series comes back to “Continue watching” once you watch an episode of it. Files on disk are not deleted."
                      qsTrId("dlg_cw_remove_series") :
                      //% "The position where you left off will be deleted; the movie will start from the beginning. Files on disk are not deleted."
                      qsTrId("dlg_cw_remove_movie")
            color: Theme.colorTextSecondary
            wrapMode: Text.Wrap
        }
    }

    // Full width: the posters start at the gutter and scroll to the window edges.
    Shelf {
        id: recentShelf

        objectName: "recentShelf"
        x: -page.gutter
        width: page.width
        visible: page.mode !== "setup" && recentShelf.count > 0
        gutter: page.gutter
        compact: page.compact
        //% "Recently added"
        title: qsTrId("recently_added")
        model: Library ? Library.recentModel : null
        onActivated: index => Library.openRecent(index)
    }

    Repeater {
        id: genreShelves

        model: Library ? Library.genreShelves : null

        Shelf {
            id: genreShelf

            required property int genreId
            required property string name
            required property RecentShelfModel shelfModel

            objectName: "genreShelf"
            x: -page.gutter
            width: page.width
            visible: page.mode !== "setup"
            gutter: page.gutter
            compact: page.compact
            title: genreShelf.name
            model: genreShelf.shelfModel
            seeAllVisible: true
            onSeeAllClicked: Library.openGenre(genreShelf.genreId)
            onActivated: index => Library.openGenreItem(genreShelf.genreId, index)
        }
    }
}
