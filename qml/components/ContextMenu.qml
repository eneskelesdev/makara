// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import Makara

// Context menu of posters and cards (proto.css .menu; s10-components "menü"): surface-2 panel with shadow-2, 36 px
// items (16 px icon, label), hover / keyboard highlight surface-3, separators, danger items in red. Keyboard: Up / Down
// move, Enter / Return / Space trigger, Esc closes (T.Menu). The actions are data; their texts are translated by the
// caller (T-028 wires Details, Mark as watched, Remove from row):
//     ContextMenu {
//         actions: [{ id: "details", iconName: "info", text: qsTrId("details") }, { separator: true },
//                   { id: "remove", iconName: "eye-off", text: qsTrId("remove_from_row"), danger: true }]
//         onTriggered: actionId => ...
//     }
// Open with popup() (at the mouse) or popup(item, x, y) (Menu key: at the focused item).
T.Menu {
    id: menu

    // [{ id, text, iconName?, danger?, enabled?, current?, hint? } | { separator: true }]. `current` (a choice list, like
    // the season selector): true = check mark and accent color, false = the mark's room stays empty; `hint`: a short
    // tertiary text on the right.
    property var actions: []

    signal triggered(string actionId)

    // The items get a parent: without one the garbage collector may delete them while the menu is closed.
    function rebuild() {
        d.stale = false;
        while (menu.count > 0) {
            const old = menu.takeItem(0);
            if (old)
                old.destroy();
        }
        for (const action of menu.actions) {
            if (action.separator) {
                menu.addItem(separatorComponent.createObject(menu.contentItem));
            } else {
                menu.addItem(entryComponent.createObject(menu.contentItem, {
                                                             "actionId": action.id,
                                                             "text": action.text,
                                                             "iconName": action.iconName || "",
                                                             "danger": !!action.danger,
                                                             "choice": action.current !== undefined,
                                                             "current": !!action.current,
                                                             "hint": action.hint || "",
                                                             "enabled": action.enabled !== false
                                                         }));
            }
        }
    }

    objectName: "contextMenu"
    //% "Context menu"
    title: qsTrId("ctx_menu")
    padding: Theme.menuPadding
    // Opened at the right or bottom edge of the window the menu moves in. Without margins Qt squeezes it into the room
    // that is left and cuts the texts off.
    margins: Theme.space2
    implicitWidth: Math.max(Theme.menuMinWidth, menu.contentWidth + menu.leftPadding + menu.rightPadding)
    implicitHeight: menu.contentHeight + menu.topPadding + menu.bottomPadding
    onActionsChanged: {
        if (menu.visible)
        d.stale = true;
        else
        menu.rebuild();
    }
    onVisibleChanged: {
        if (!menu.visible && d.stale)
        menu.rebuild();
    }
    Component.onCompleted: menu.rebuild()

    // An open menu keeps its items (see `stale`) but follows the language (US-034).
    function retranslate() {
        if (!menu.visible || menu.count !== menu.actions.length)
            return;
        menu.actions.forEach((action, i) => {
                                 if (action.separator)
                                 return;
                                 menu.itemAt(i).text = action.text;
                                 menu.itemAt(i).hint = action.hint || "";
                             });
    }

    readonly property Connections languageWatch: Connections {
        function onRevisionChanged() {
            Qt.callLater(menu.retranslate);
        }

        target: LanguageManager
    }

    readonly property QtObject internal: QtObject {
        id: d

        // The actions changed while the menu was open, usually by the action just chosen. Its item has to live until
        // it has closed the menu, so the new items wait for that.
        property bool stale: false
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
        // A list longer than the window scrolls.
        interactive: contentHeight > height
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        currentIndex: menu.currentIndex
        T.ScrollBar.vertical: AppScrollBar {}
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

    Component {
        id: entryComponent

        T.MenuItem {
            id: entry

            property string actionId: ""
            property string iconName: ""
            property bool danger: false
            property bool choice: false
            property bool current: false
            property string hint: ""
            readonly property color foreground: entry.danger ? Theme.colorDanger : entry.current ? Theme.colorAccent :
                                                                                                   Theme.colorTextPrimary

            objectName: "menuItem_" + entry.actionId
            implicitWidth: entry.leftPadding + row.implicitWidth + (hintText.visible ? hintText.implicitWidth
                                                                                       + Theme.space6 : 0)
                           + entry.rightPadding
            implicitHeight: Theme.menuItemHeight
            width: parent ? parent.width : implicitWidth
            leftPadding: Theme.menuItemPadding
            rightPadding: Theme.menuItemPadding
            opacity: entry.enabled ? 1 : Theme.opacityDisabled
            Accessible.name: entry.text
            Accessible.role: entry.choice ? Accessible.RadioButton : Accessible.MenuItem
            Accessible.checkable: entry.choice
            Accessible.checked: entry.current
            onTriggered: menu.triggered(entry.actionId)

            contentItem: Item {
                Row {
                    id: row

                    anchors.verticalCenter: parent.verticalCenter
                    spacing: Theme.menuItemGap

                    AppIcon {
                        anchors.verticalCenter: parent.verticalCenter
                        visible: entry.iconName !== "" || entry.choice
                        name: entry.choice ? (entry.current ? "check" : "") : entry.iconName
                        size: Theme.iconSizeSm
                        color: entry.foreground
                    }

                    AppText {
                        anchors.verticalCenter: parent.verticalCenter
                        text: entry.text
                        color: entry.foreground
                        font.pixelSize: Theme.typeLabelSize
                    }
                }

                AppText {
                    id: hintText

                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    visible: entry.hint !== ""
                    text: entry.hint
                    color: Theme.colorTextTertiary
                    font.pixelSize: Theme.typeCaptionSize
                }
            }

            background: Rectangle {
                radius: Theme.radiusSm
                color: entry.highlighted ? Theme.colorBgSurface3 : "transparent"
            }
        }
    }

    Component {
        id: separatorComponent

        T.MenuSeparator {
            objectName: "menuSeparator"
            topPadding: Theme.menuSeparatorMargin
            bottomPadding: Theme.menuSeparatorMargin
            leftPadding: Theme.menuSeparatorInset
            rightPadding: Theme.menuSeparatorInset
            implicitHeight: topPadding + bottomPadding + Theme.borderWidth

            contentItem: Rectangle {
                implicitHeight: Theme.borderWidth
                color: Theme.colorBorder
            }
        }
    }
}
