// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import Makara

// T-008 (NFR-14): the WindowGeometry singleton stores the window size in the settings file (isolated test profile)
// and restores it, never below the 1024x640 minimum. The offscreen test screen is 800x800: a restored size is fitted
// to it but never below the minimum, so the stored height is the value that tells "restored" from "default".
Item {
    id: root

    Component {
        id: windowComponent

        Window {
            minimumWidth: Theme.windowMinWidth
            minimumHeight: Theme.windowMinHeight
        }
    }

    TestCase {
        name: "WindowGeometry"

        function test_saveAndRestore() {
            const first = createTemporaryObject(windowComponent, root);
            WindowGeometry.restore(first);
            verify(first.width >= Theme.windowMinWidth);
            verify(first.height >= Theme.windowMinHeight);

            first.width = 1100;
            first.height = 700;
            WindowGeometry.save();
            const stored = WindowGeometry.stored();
            compare(stored.width, 1100);
            compare(stored.height, 700);
            compare(stored.maximized, false);

            const second = createTemporaryObject(windowComponent, root);
            WindowGeometry.restore(second);
            compare(second.width, Theme.windowMinWidth); // 1100 shrunk to the 800 px screen, then the minimum
            compare(second.height, 700);
        }

        function test_neverBelowTheMinimum() {
            const small = createTemporaryObject(windowComponent, root, {
                                                    minimumWidth: 100,
                                                    minimumHeight: 100
                                                });
            WindowGeometry.restore(small);
            small.width = 500;
            small.height = 300;
            WindowGeometry.save();
            compare(WindowGeometry.stored().width, 500);

            const next = createTemporaryObject(windowComponent, root);
            WindowGeometry.restore(next);
            compare(next.width, Theme.windowMinWidth);
            compare(next.height, Theme.windowMinHeight);
        }
    }
}
