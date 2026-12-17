// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import Makara

// QA (T-008): acceptance checks of the application shell beyond the developer's tests: every interactive item on every
// page has an accessible name and a visible keyboard focus ring along the Tab chain, nothing overflows the top bar at
// the minimum window size (TR and EN), long texts elide, Esc inside a dialog does not navigate, mouse back button,
// toast placement / long text / hover restart inside the shell.
Item {
    id: root

    width: 1024
    height: 640

    AppShell {
        id: shell

        anchors.fill: parent
        focus: true
    }

    Component {
        id: dialogComponent

        AppDialog {
            //% "Close"
            title: qsTrId("close")
            //% "OK"
            acceptText: qsTrId("ok")
        }
    }

    Component {
        id: bannerComponent

        Banner {
            closable: true
            //% "Go to Settings"
            actionText: qsTrId("go_settings")
        }
    }

    Component {
        id: spyComponent

        SignalSpy {}
    }

    Component {
        id: buttonComponent

        AppButton {}
    }

    TestCase {
        id: testCase

        readonly property var destinations: [
            {
                name: "home",
                open: () => Router.goHome()
            },
            {
                name: "movies",
                open: () => Router.openBrowse("movies")
            },
            {
                name: "series",
                open: () => Router.openBrowse("series")
            },
            {
                name: "unmatched",
                open: () => Router.openUnmatched()
            },
            {
                name: "settings",
                open: () => Router.openSettings("")
            },
            {
                name: "movie",
                open: () => Router.openMovie(1)
            },
            {
                name: "series detail",
                open: () => Router.openSeries(1)
            }
        ]

        function settle() {
            tryCompare(shell.stack, "busy", false);
        }

        function current() {
            testCase.settle();
            return shell.stack.currentItem;
        }

        function bar(name) {
            const item = findChild(shell.topBar, name);
            verify(item !== null, "no top bar item " + name);
            return item;
        }

        function shownInTree(item) {
            for (let i = item; i; i = i.parent) {
                if (!i.visible)
                    return false;
            }
            return true;
        }

        // Every visible item that takes keyboard focus (Tab) below `item`.
        function focusables(item, out) {
            const list = out || [];
            if (!item || !item.visible)
                return list;
            if (item.activeFocusOnTab && item.enabled)
                list.push(item);
            for (let i = 0; i < item.children.length; ++i)
                testCase.focusables(item.children[i], list);
            return list;
        }

        function rectIn(item, target) {
            const p = item.mapToItem(target, 0, 0);
            return {
                left: p.x,
                right: p.x + item.width,
                top: p.y,
                bottom: p.y + item.height
            };
        }

        name: "ShellQa"
        when: windowShown

        function init() {
            LanguageManager.setLanguage("en");
            Router.start("");
            shell.topBar.unmatchedCount = 0;
            testCase.settle();
            shell.forceActiveFocus();
        }

        function cleanupTestCase() {
            LanguageManager.setLanguage("en");
            Router.start("");
        }

        // NFR-11: every interactive item (top bar + page content) has an accessible name, on every page.
        function test_everyInteractiveItemHasAnAccessibleName() {
            shell.topBar.unmatchedCount = 5;
            for (const destination of testCase.destinations) {
                destination.open();
                testCase.settle();
                const items = testCase.focusables(shell);
                verify(items.length >= 6, destination.name + ": too few focusable items: " + items.length);
                for (const item of items) {
                    const label = item.objectName !== "" ? item.objectName : String(item);
                    verify(item.Accessible.name !== undefined && item.Accessible.name !== "", destination.name + ": "
                           + label + " has no accessible name");
                    verify(item.Accessible.role !== Accessible.NoRole, destination.name + ": " + label
                           + " has no role");
                }
            }
        }

        // Tab walks the whole chain (top bar -> page -> back to the top bar); every stop shows the focus ring and the
        // focus never gets lost.
        function test_tabChainHasVisibleFocusOnEveryPage() {
            for (const destination of testCase.destinations) {
                destination.open();
                const page = testCase.current();
                bar("wordmark").forceActiveFocus(Qt.TabFocusReason);
                const visited = [];
                for (let step = 0; step < 30; ++step) {
                    const focused = root.Window.activeFocusItem;
                    verify(focused !== null, destination.name + ": focus lost after " + step + " Tab presses");
                    if (step > 0 && focused === bar("wordmark"))
                        break;
                    visited.push(focused);
                    if (focused === bar("searchField")) {
                        // Text fields show the focus by their accent border.
                        verify(Qt.colorEqual(focused.background.border.color, Theme.colorAccent));
                    } else {
                        const ring = findChild(focused, "focusRing");
                        verify(ring !== null, destination.name + ": no focus ring on " + focused.objectName);
                        verify(ring.visible, destination.name + ": focus ring hidden on " + focused.objectName);
                    }
                    verify(testCase.shownInTree(focused), destination.name + ": invisible item focused");
                    keyClick(Qt.Key_Tab);
                }
                compare(root.Window.activeFocusItem, bar("wordmark"), destination.name + ": Tab does not wrap around");
                verify(visited.length >= 6, destination.name + ": Tab visited only " + visited.length + " items");
                // The current page is still the same (Tab does not navigate).
                compare(shell.stack.currentItem, page);
                // Esc from the keyboard-focused top bar still goes back.
                if (Router.canGoBack) {
                    const depth = Router.depth;
                    keyClick(Qt.Key_Escape);
                    compare(Router.depth, depth - 1, destination.name + ": Esc did not go back");
                    compare(shell.stack.depth, Router.depth);
                }
                Router.goHome();
            }
        }

        // Minimum window (1024 x 640): the top bar items stay inside the bar and do not overlap, in both languages and
        // with a large unmatched count.
        function test_topBarFitsAtMinimumSize_data() {
            return [
                        {
                            tag: "en",
                            language: "en"
                        },
                        {
                            tag: "tr",
                            language: "tr"
                        }
                    ];
        }

        function test_topBarFitsAtMinimumSize(data) {
            LanguageManager.setLanguage(data.language);
            shell.topBar.unmatchedCount = 1234;
            compare(root.width, 1024);
            compare(root.height, 640);
            waitForRendering(shell);
            const order = ["wordmark", "navHome", "navMovies", "navSeries", "navUnmatched", "searchField",
                           "navSettings"];
            let previousRight = 0;
            for (const name of order) {
                const item = bar(name);
                const r = testCase.rectIn(item, shell.topBar);
                verify(r.left >= previousRight, data.tag + ": " + name + " overlaps the previous item (" + r.left
                       + " < " + previousRight + ")");
                verify(r.right <= shell.topBar.width, data.tag + ": " + name + " leaves the bar");
                verify(r.top >= 0 && r.bottom <= shell.topBar.height, data.tag + ": " + name
                       + " is taller than the bar");
                previousRight = r.right;
            }
            // Tab labels are not elided at the minimum width.
            for (const name of ["navHome", "navMovies", "navSeries", "navUnmatched"]) {
                const tab = bar(name);
                verify(tab.width >= tab.implicitWidth, data.tag + ": " + name + " is squeezed");
            }
            const unmatchedLabel = qsTrId("nav_unmatched");
            verify(unmatchedLabel !== "nav_unmatched");
            compare(bar("navUnmatched").text, unmatchedLabel);
            // Placeholder page content stays inside the window horizontally.
            for (const destination of testCase.destinations) {
                destination.open();
                const page = testCase.current();
                const title = findChild(page, "pageTitle");
                const r = testCase.rectIn(title, shell);
                verify(r.left >= 0 && r.right <= shell.width, data.tag + ": " + page.objectName + " title overflows");
                verify(!title.truncated, data.tag + ": " + page.objectName + " title truncated at 1024");
                // Settings (T-010) opens on its General section, next to the section navigation.
                const isSettings = page.objectName === "settingsPage";
                // Home (T-016) shows its setup screen while the library is empty.
                const content = isSettings ? page.generalSection : page.objectName === "homePage" ? page.setupView : findChild(
                                                                                                        page, "emptyTitle");
                const e = testCase.rectIn(content, shell);
                verify(e.left >= 0 && e.right <= shell.width, data.tag + ": page content overflows");
            }
        }

        // Long text: a long search title elides (one line, inside the page); a long button label elides inside the
        // button's width; the toast wraps a long message inside its maximum width.
        function test_longTextsElide() {
            const query = "A very long search query that never fits on a single line of the page title at the minimum "
                  + "window width of the application, repeated: A very long search query that never fits";
            verify(Router.openBrowse("search", query));
            const page = testCase.current();
            const title = findChild(page, "pageTitle");
            verify(title.text.indexOf(query) >= 0);
            compare(title.elide, Text.ElideRight);
            verify(title.truncated, "long title not elided");
            compare(title.lineCount, 1);
            const r = testCase.rectIn(title, shell);
            verify(r.right <= shell.width - page.gutter + 1, "elided title overflows the gutter");

            const longButton = createTemporaryObject(buttonComponent, root, {
                                                         text: query,
                                                         width: 200
                                                     });
            waitForRendering(longButton);
            // The label is the only Text below the button's content item.
            let text = null;
            const stack = [longButton.contentItem];
            while (stack.length > 0 && text === null) {
                const it = stack.pop();
                if (it.text === query && it.truncated !== undefined)
                    text = it;
                for (let i = 0; i < it.children.length; ++i)
                    stack.push(it.children[i]);
            }
            verify(text !== null, "no label in the button");
            verify(text.truncated, "long button label not elided");
            verify(text.width <= longButton.availableWidth, "button label wider than the button");
            compare(longButton.Accessible.name, query, "accessible name must be the full text");

            shell.toast.show(query + " " + query, "error");
            verify(shell.toast.visible);
            verify(shell.toast.width <= Theme.toastMaxWidth, "toast wider than its maximum");
            const t = testCase.rectIn(shell.toast, shell);
            verify(t.left >= 0 && t.right <= shell.width && t.bottom <= shell.height, "toast leaves the window");
            compare(t.left + shell.toast.width / 2, shell.width / 2);
            compare(shell.toast.Accessible.name, query + " " + query);
            shell.toast.close();
        }

        // Esc with a dialog open closes only the dialog (rejected), it does not navigate back; the next Esc does.
        function test_escapeInDialogDoesNotNavigate() {
            Router.openBrowse("movies");
            const page = testCase.current();
            const dialog = createTemporaryObject(dialogComponent, page);
            const rejected = createTemporaryObject(spyComponent, testCase, {
                                                       target: dialog,
                                                       signalName: "rejected"
                                                   });
            dialog.open();
            tryCompare(dialog, "opened", true);
            verify(dialog.rejectButton.activeFocus);
            keyClick(Qt.Key_Escape);
            tryCompare(dialog, "visible", false);
            compare(rejected.count, 1);
            compare(testCase.current(), page, "Esc in the dialog navigated back");
            compare(Router.depth, 2);
            // Alt+Left inside the dialog does not navigate either.
            dialog.open();
            tryCompare(dialog, "opened", true);
            keyClick(Qt.Key_Left, Qt.AltModifier);
            compare(testCase.current(), page, "Alt+Left in the dialog navigated back");
            keyClick(Qt.Key_Escape);
            tryCompare(dialog, "visible", false);
            // Focus is back in the shell: Esc now goes back to Home.
            keyClick(Qt.Key_Escape);
            compare(testCase.current().objectName, "homePage");
        }

        // The mouse back button goes back from anywhere in the window (also over the top bar).
        function test_mouseBackButton() {
            Router.openUnmatched();
            Router.openMovie(3);
            compare(testCase.current().objectName, "moviePage");
            mouseClick(shell, shell.width / 2, shell.height / 2, Qt.BackButton);
            compare(testCase.current().objectName, "unmatchedPage");
            mouseClick(shell.topBar, shell.topBar.width / 2, shell.topBar.height / 2, Qt.BackButton);
            compare(testCase.current().objectName, "homePage");
            mouseClick(shell, shell.width / 2, shell.height / 2, Qt.BackButton);
            compare(testCase.current().objectName, "homePage");
            compare(Router.depth, 1);
        }

        // A detail page opened from a section: Esc twice ends on Home, the tab highlight follows.
        function test_escapeUnwindsDetailThenSection() {
            mouseClick(bar("navSeries"));
            Router.openSeries(9);
            compare(testCase.current().objectName, "seriesPage");
            compare(Router.activeTab, "series");
            verify(findChild(bar("navSeries"), "currentIndicator").visible);
            keyClick(Qt.Key_Escape);
            compare(testCase.current().objectName, "browsePage");
            keyClick(Qt.Key_Escape);
            compare(testCase.current().objectName, "homePage");
            verify(findChild(bar("navHome"), "currentIndicator").visible);
            verify(!findChild(bar("navSeries"), "currentIndicator").visible);
        }

        // Clicking the current tab again does nothing (no extra page, no lost scroll).
        function test_clickingTheCurrentTabKeepsThePage() {
            mouseClick(bar("navMovies"));
            const page = testCase.current();
            mouseClick(bar("navMovies"));
            compare(testCase.current(), page);
            compare(shell.stack.depth, 2);
            mouseClick(bar("navSettings"));
            compare(testCase.current().objectName, "settingsPage");
            compare(shell.stack.depth, 2, "sections stack on top of each other");
        }

        // Toast in the shell: the countdown restarts from the full duration after the pointer leaves.
        function test_toastRestartsAfterHover() {
            const toast = shell.toast;
            const old = toast.duration;
            toast.duration = 600;
            toast.show("x", "success");
            // The card relayouts after a longer previous message (anchored at the bottom): hover its final geometry.
            waitForRendering(shell);
            mouseMove(toast, toast.width / 2, toast.height / 2);
            tryCompare(toast, "countingDown", false);
            wait(800);
            verify(toast.visible);
            mouseMove(shell, 5, shell.height / 2);
            tryCompare(toast, "countingDown", true);
            wait(300);
            verify(toast.visible, "remaining time was not reset after hover");
            tryCompare(toast, "visible", false, 2000);
            toast.duration = old;
        }

        // Banner: close and action are reachable by keyboard and named.
        function test_bannerKeyboard() {
            const banner = createTemporaryObject(bannerComponent, root, {
                                                     width: root.width,
                                                     text: "x",
                                                     kind: "info"
                                                 });
            const close = findChild(banner, "bannerClose");
            const action = findChild(banner, "bannerAction");
            verify(close.Accessible.name !== "");
            verify(action.Accessible.name !== "");
            compare(banner.iconName, "info");
            action.forceActiveFocus(Qt.TabFocusReason);
            verify(findChild(action, "focusRing").visible);
            const dismissed = createTemporaryObject(spyComponent, testCase, {
                                                        target: banner,
                                                        signalName: "dismissed"
                                                    });
            close.forceActiveFocus(Qt.TabFocusReason);
            keyClick(Qt.Key_Return);
            compare(dismissed.count, 1);
        }

        // Disabled / loading buttons ignore Enter as well, and a disabled button is skipped by Tab.
        function test_disabledButtonSkippedByTab() {
            const a = createTemporaryObject(buttonComponent, root, {
                                                text: "a",
                                                x: 10,
                                                y: 300
                                            });
            const b = createTemporaryObject(buttonComponent, root, {
                                                text: "b",
                                                x: 100,
                                                y: 300,
                                                enabled: false
                                            });
            const c = createTemporaryObject(buttonComponent, root, {
                                                text: "c",
                                                x: 200,
                                                y: 300,
                                                loading: true
                                            });
            const clicked = createTemporaryObject(spyComponent, testCase, {
                                                      target: c,
                                                      signalName: "clicked"
                                                  });
            a.forceActiveFocus(Qt.TabFocusReason);
            keyClick(Qt.Key_Tab);
            verify(!b.activeFocus, "Tab stopped on a disabled button");
            verify(c.activeFocus, "a loading button keeps its place in the Tab chain");
            keyClick(Qt.Key_Return);
            keyClick(Qt.Key_Enter);
            keyClick(Qt.Key_Space);
            compare(clicked.count, 0);
            compare(c.scale, 1, "loading button reacts to a key press");
        }
    }
}
