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

    // T-010 (T-008 review): the transparent top bar's gradient takes its color from colorTopbarFade.
    function test_topbarFadeFollowsColorTopbarFade() {
        const stops = Theme.topbarFade.stops;
        compare(stops.length, 2);
        verify(Qt.colorEqual(stops[0].color, Theme.colorTopbarFade));
        const end = stops[1].color;
        verify(Qt.colorEqual(Qt.rgba(end.r, end.g, end.b, 1), Qt.rgba(Theme.colorTopbarFade.r, Theme.colorTopbarFade.g,
                                                                      Theme.colorTopbarFade.b, 1)));
        compare(end.a, 0);
    }
}
