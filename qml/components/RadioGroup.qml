// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Makara

// Column of RadioRows with the keyboard of a radio group (WAI-ARIA): one Tab stop, the checked row; Up / Down (Left /
// Right) go to the previous / next row, around the ends, and choose it.
Column {
    id: group

    function step(direction: int) {
        const rows = [];
        for (let i = 0; i < group.children.length; ++i) {
            const row = group.children[i] as RadioRow;
            if (row && row.visible && row.enabled)
                rows.push(row);
        }
        const current = rows.findIndex(row => row.activeFocus);
        if (current < 0)
            return;
        const next = rows[(current + direction + rows.length) % rows.length];
        next.forceActiveFocus(direction > 0 ? Qt.TabFocusReason : Qt.BacktabFocusReason);
        next.activate();
    }

    spacing: Theme.space2
    Accessible.role: Accessible.Grouping
    Keys.onUpPressed: group.step(-1)
    Keys.onLeftPressed: group.step(-1)
    Keys.onDownPressed: group.step(1)
    Keys.onRightPressed: group.step(1)
}
