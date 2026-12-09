// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Templates as T
import Makara

// Base of the browsing pages shown in the shell's StackView: vertical Flickable below the top bar, page gutter by
// window width (< 1440: 32, otherwise 56), h1 title, content as children. The StackView keeps a page alive while
// another one is pushed on top, so its scroll position (flickable.contentY) survives Router.back().
FocusScope {
    id: page

    property string title: ""
    // true: content starts under a transparent top bar (hero backdrop); the bar turns solid once scrolled.
    property bool transparentTopBar: false
    readonly property bool scrolled: flick.contentY > Theme.topbarSolidThreshold
    readonly property bool compact: page.width < Theme.compactBreakpoint
    readonly property int gutter: page.compact ? Theme.pageGutterSm : Theme.pageGutterLg
    readonly property alias flickable: flick
    readonly property alias contentColumn: column
    default property alias content: column.data

    Accessible.role: Accessible.Pane
    Accessible.name: page.title

    Rectangle {
        anchors.fill: parent
        color: Theme.colorBgBase
    }

    Flickable {
        id: flick

        objectName: "pageFlickable"
        anchors.fill: parent
        contentWidth: width
        contentHeight: column.y + column.implicitHeight + Theme.space12
        boundsBehavior: Flickable.StopAtBounds
        clip: true

        T.ScrollBar.vertical: AppScrollBar {}

        Column {
            id: column

            x: page.gutter
            y: (page.transparentTopBar ? 0 : Theme.topbarHeight) + Theme.space8
            width: flick.width - 2 * page.gutter
            spacing: Theme.space6

            AppText {
                objectName: "pageTitle"
                width: column.width
                text: page.title
                visible: page.title !== ""
                font.pixelSize: Theme.typeH1Size
                font.weight: Theme.fontWeightBold
                font.letterSpacing: Theme.letterSpacingTight
                lineHeight: Theme.typeH1Line
                lineHeightMode: Text.FixedHeight
            }
        }
    }
}
