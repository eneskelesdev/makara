// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import Makara

TestCase {
    name: "Theme"

    function test_colorBgBase() {
        verify(String(Theme.colorBgBase) === "#0b0d12", "colorBgBase is " + Theme.colorBgBase);
        verify(Qt.colorEqual(Theme.colorBgBase, "#0b0d12"));
    }

    function test_windowMinimumSize() {
        compare(Theme.windowMinWidth, 1024);
        compare(Theme.windowMinHeight, 640);
    }
}
