// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Templates as T
import Makara

// Base of the browsing pages shown in the shell's StackView: vertical Flickable below the top bar, page gutter by
// window width (< 1440: 32, otherwise 56), optional full-width header (banners), h1 title, content as children. The
// StackView keeps a page alive while another one is pushed on top, so its scroll position (flickable.contentY)
// survives Router.back(). The page scrolls the keyboard focus item into view (below the top bar) when the focus moves
// inside its content (NFR-11).
FocusScope {
    id: page

    property string title: ""
    // false: the page draws its own heading (Settings: inside its section navigation); `title` still names the page.
    property bool titleVisible: true
    // true: content starts under a transparent top bar (hero backdrop); the bar turns solid once scrolled.
    property bool transparentTopBar: false
    readonly property bool scrolled: page.flickable.contentY - page.flickable.originY > Theme.topbarSolidThreshold
    readonly property bool compact: page.width < Theme.compactBreakpoint
    readonly property int gutter: page.compact ? Theme.pageGutterSm : Theme.pageGutterLg
    // The page's vertical scroller: the built-in flickable around the content column, or a view of the page's own in
    // `body` (BrowsePage's GridView, which creates delegates only for the rows in view; the built-in one is hidden).
    property Flickable flickable: flick
    readonly property alias contentColumn: column
    default property alias content: column.data
    // Full-page items below the top bar layer for pages that scroll a view of their own (see `flickable`).
    property alias body: bodySlot.data
    // Full-width items between the top bar and the content (Home's notice banners, proto.css .banner); they scroll
    // with the page. Give them `width: page.width`.
    property alias header: headerSlot.data
    // The window's focused item: the page scrolls it into view when it lies in the page's content (NFR-11, keyboard).
    readonly property Item focusedItem: page.Window.activeFocusItem

    // Asks the shell to show a toast (AppShell.toast.showMessage; the message is a translation ID, see Toast.qml).
    signal toastRequested(string messageId, string kind, list<string> args, string detail)

    // Scrolls the flickable so `item` (a descendant of the content) is fully visible below the top bar, with a margin.
    function ensureVisible(item: Item) {
        let ancestor = item;
        while (ancestor && ancestor !== flick.contentItem)
            ancestor = ancestor.parent;
        if (!ancestor || item.height <= 0)
            return;
        const top = item.mapToItem(flick.contentItem, 0, 0).y;
        const bottom = top + item.height;
        const viewTop = flick.contentY + Theme.topbarHeight + Theme.space4;
        const viewBottom = flick.contentY + flick.height - Theme.space4;
        let y = flick.contentY;
        if (bottom > viewBottom)
            y += bottom - viewBottom;
        if (top < viewTop + (y - flick.contentY))
            y = top - Theme.topbarHeight - Theme.space4;
        flick.contentY = Math.max(0, Math.min(y, flick.contentHeight - flick.height));
    }

    onFocusedItemChanged: {
        if (page.visible && page.focusedItem)
            page.ensureVisible(page.focusedItem);
    }

    Accessible.role: Accessible.Pane
    Accessible.name: page.title

    Rectangle {
        anchors.fill: parent
        color: Theme.colorBgBase
    }

    // Before the built-in flickable: findChild() and the focus chain meet a page's own view first.
    Item {
        id: bodySlot

        objectName: "pageBody"
        anchors.fill: parent
    }

    Flickable {
        id: flick

        objectName: "pageFlickable"
        anchors.fill: parent
        visible: page.flickable === flick
        enabled: flick.visible
        contentWidth: width
        contentHeight: column.y + column.implicitHeight + Theme.space12
        boundsBehavior: Flickable.StopAtBounds
        clip: true

        T.ScrollBar.vertical: AppScrollBar {}

        Column {
            id: headerSlot

            objectName: "pageHeader"
            y: page.transparentTopBar ? 0 : Theme.topbarHeight
            width: flick.width
        }

        Column {
            id: column

            x: page.gutter
            y: headerSlot.y + headerSlot.height + Theme.space8
            width: flick.width - 2 * page.gutter
            spacing: Theme.space6

            AppText {
                objectName: "pageTitle"
                width: column.width
                text: page.title
                visible: page.titleVisible && page.title !== ""
                font.pixelSize: Theme.typeH1Size
                font.weight: Theme.fontWeightBold
                font.letterSpacing: Theme.letterSpacingTight
                lineHeight: Theme.typeH1Line
                lineHeightMode: Text.FixedHeight
            }
        }
    }
}
