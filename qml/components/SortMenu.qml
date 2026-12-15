// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import Makara

// Sort select of the browsing grids (proto.css .select + .menu; s03-browse "sıralama menüsü"): a 36 px pill with
// "Sort:" (tertiary) and the current choice, opening a menu of radio items "Title (A–Z)", "Recently added", "Year"; the
// current one is in the accent color with a check. Keyboard: Enter / Return / Space open the menu, Up / Down move,
// Enter / Return / Space choose, Esc closes; the focus returns to the select. The choice is applied by the caller
// (sortSelected); `currentSort` follows the model.
ControlBase {
    id: control

    // GridModel.ByTitle | GridModel.ByRecent | GridModel.ByYear
    property int currentSort: GridModel.ByTitle
    readonly property alias menu: menu
    readonly property var options: [
        {
            sort: GridModel.ByTitle,
            //% "Title (A–Z)"
            text: qsTrId("sort_title")
        },
        {
            sort: GridModel.ByRecent,
            //% "Recently added"
            text: qsTrId("sort_added")
        },
        {
            sort: GridModel.ByYear,
            //% "Year"
            text: qsTrId("sort_year")
        }
    ]
    readonly property string currentText: {
        for (const option of control.options) {
            if (option.sort === control.currentSort)
            return option.text;
        }
        return "";
    }
    //% "Sort:"
    readonly property string labelText: qsTrId("sort")

    // The menu was opened from the keyboard: the focus ring comes back with the focus when it closes.
    property bool openedByKeyboard: false

    signal sortSelected(int sort)

    implicitWidth: control.leftPadding + row.implicitWidth + control.rightPadding
    implicitHeight: Theme.selectHeight
    leftPadding: Theme.selectPaddingLeft
    rightPadding: Theme.selectPaddingRight
    Accessible.role: Accessible.ComboBox
    Accessible.name: [control.labelText, control.currentText].join(" ") // i18n-allow: word separator
    onClicked: {
        control.openedByKeyboard = control.visualFocus;
        menu.open();
    }

    background: Rectangle {
        radius: height / 2
        color: Theme.colorBgSurface
        border.width: Theme.borderWidth
        border.color: control.hot || menu.visible ? Theme.colorBorderStrong : Theme.colorBorder

        FocusRing {
            radius: parent.height / 2
            shown: control.visualFocus
        }
    }

    contentItem: Item {
        Row {
            id: row

            anchors.verticalCenter: parent.verticalCenter
            spacing: Theme.selectGap

            AppText {
                objectName: "sortLabel"
                anchors.verticalCenter: parent.verticalCenter
                text: control.labelText
                color: Theme.colorTextTertiary
                font.pixelSize: Theme.typeLabelSize
            }

            AppText {
                objectName: "sortValue"
                anchors.verticalCenter: parent.verticalCenter
                text: control.currentText
                font.pixelSize: Theme.typeLabelSize
            }

            AppIcon {
                anchors.verticalCenter: parent.verticalCenter
                name: "chevron-down"
                size: Theme.iconSizeSm
                color: Theme.colorTextSecondary
            }
        }
    }

    T.Menu {
        id: menu

        objectName: "sortMenu"
        x: control.width - menu.width
        y: control.height + Theme.space2
        padding: Theme.menuPadding
        implicitWidth: Math.max(Theme.menuMinWidth, menu.contentWidth + menu.leftPadding + menu.rightPadding)
        implicitHeight: menu.contentHeight + menu.topPadding + menu.bottomPadding
        title: control.labelText
        onAboutToShow: {
            for (let i = 0; i < control.options.length; ++i) {
                if (control.options[i].sort === control.currentSort)
                menu.currentIndex = i;
            }
        }
        // The popup hands the focus back with PopupFocusReason, which does not count as keyboard focus.
        onClosed: {
            if (control.openedByKeyboard && control.activeFocus)
            control.focusReason = Qt.TabFocusReason;
        }

        contentItem: ListView {
            implicitHeight: contentHeight
            implicitWidth: {
                let widest = 0;
                for (let i = 0; i < menu.count; ++i)
                widest = Math.max(widest, menu.itemAt(i).implicitWidth);
                return widest;
            }
            model: menu.contentModel
            interactive: false
            clip: true
            currentIndex: menu.currentIndex
        }

        background: Item {
            implicitWidth: Theme.menuMinWidth

            ElevationShadow {
                anchors.fill: panel
                source: panel
                level: 2
            }

            Rectangle {
                id: panel

                anchors.fill: parent
                radius: Theme.radiusMd
                color: Theme.colorBgSurface2
                border.width: Theme.borderWidth
                border.color: Theme.colorBorder
            }
        }

        SortOption {
            index: 0
        }

        SortOption {
            index: 1
        }

        SortOption {
            index: 2
        }
    }

    component SortOption: T.MenuItem {
        id: entry

        required property int index
        readonly property var option: control.options[entry.index]
        readonly property bool current: entry.option.sort === control.currentSort
        readonly property color foreground: entry.current ? Theme.colorAccent : Theme.colorTextPrimary

        objectName: "sortOption_" + entry.index
        implicitWidth: entry.leftPadding + entryRow.implicitWidth + entry.rightPadding
        implicitHeight: Theme.menuItemHeight
        width: parent ? parent.width : implicitWidth
        leftPadding: Theme.menuItemPadding
        rightPadding: Theme.menuItemPadding
        text: entry.option.text
        checkable: true
        checked: entry.current
        Accessible.role: Accessible.RadioButton
        Accessible.name: entry.text
        Accessible.checkable: true
        Accessible.checked: entry.current
        onTriggered: control.sortSelected(entry.option.sort)

        contentItem: Item {
            Row {
                id: entryRow

                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.menuItemGap

                Item {
                    anchors.verticalCenter: parent.verticalCenter
                    width: Theme.iconSizeSm
                    height: Theme.iconSizeSm

                    AppIcon {
                        objectName: "sortCheck"
                        anchors.fill: parent
                        visible: entry.current
                        name: "check"
                        size: Theme.iconSizeSm
                        color: entry.foreground
                    }
                }

                AppText {
                    anchors.verticalCenter: parent.verticalCenter
                    text: entry.text
                    color: entry.foreground
                    font.pixelSize: Theme.typeLabelSize
                }
            }
        }

        background: Rectangle {
            radius: Theme.radiusSm
            color: entry.highlighted ? Theme.colorBgSurface3 : "transparent"
        }
    }
}
