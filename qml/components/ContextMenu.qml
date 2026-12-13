// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import Makara

// Context menu of posters and cards (proto.css .menu; s10-components "menü"): surface-2 panel with shadow-2, 36 px
// items (16 px icon, label), hover / keyboard highlight surface-3, separators, danger items in red. Keyboard: Up / Down
// move, Enter / Return / Space trigger, Esc closes (T.Menu). The actions are data; their texts are translated by the
// caller (T-027 / T-028 wire Details, Mark as watched, Remove from row):
//     ContextMenu {
//         actions: [{ id: "details", iconName: "info", text: qsTrId("details") }, { separator: true },
//                   { id: "remove", iconName: "eye-off", text: qsTrId("remove_from_row"), danger: true }]
//         onTriggered: actionId => ...
//     }
// Open with popup() (at the mouse) or popup(item, x, y) (Menu key: at the focused item).
T.Menu {
    id: menu

    // [{ id, text, iconName?, danger?, enabled? } | { separator: true }]
    property var actions: []

    signal triggered(string actionId)

    function rebuild() {
        while (menu.count > 0) {
            const old = menu.takeItem(0);
            if (old)
                old.destroy();
        }
        for (const action of menu.actions) {
            if (action.separator) {
                menu.addItem(separatorComponent.createObject(null));
            } else {
                menu.addItem(entryComponent.createObject(null, {
                                                             "actionId": action.id,
                                                             "text": action.text,
                                                             "iconName": action.iconName || "",
                                                             "danger": !!action.danger,
                                                             "enabled": action.enabled !== false
                                                         }));
            }
        }
    }

    objectName: "contextMenu"
    //% "Context menu"
    title: qsTrId("ctx_menu")
    padding: Theme.menuPadding
    implicitWidth: Math.max(Theme.menuMinWidth, menu.contentWidth + menu.leftPadding + menu.rightPadding)
    implicitHeight: menu.contentHeight + menu.topPadding + menu.bottomPadding
    onActionsChanged: menu.rebuild()
    Component.onCompleted: menu.rebuild()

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

    Component {
        id: entryComponent

        T.MenuItem {
            id: entry

            property string actionId: ""
            property string iconName: ""
            property bool danger: false
            readonly property color foreground: entry.danger ? Theme.colorDanger : Theme.colorTextPrimary

            objectName: "menuItem_" + entry.actionId
            implicitWidth: entry.leftPadding + row.implicitWidth + entry.rightPadding
            implicitHeight: Theme.menuItemHeight
            width: parent ? parent.width : implicitWidth
            leftPadding: Theme.menuItemPadding
            rightPadding: Theme.menuItemPadding
            opacity: entry.enabled ? 1 : Theme.opacityDisabled
            Accessible.name: entry.text
            onTriggered: menu.triggered(entry.actionId)

            contentItem: Item {
                Row {
                    id: row

                    anchors.verticalCenter: parent.verticalCenter
                    spacing: Theme.menuItemGap

                    AppIcon {
                        anchors.verticalCenter: parent.verticalCenter
                        visible: entry.iconName !== ""
                        name: entry.iconName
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
