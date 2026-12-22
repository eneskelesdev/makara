// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import Makara

// T-018 (US-005, NFR-11, G3): the horizontal shelf. Model roles to Poster states, compact / wide sizes by window width
// (posters 148 x 222 / 184 x 276, gutter 32 / 56; cards 264 x 149 / 300 x 169), edge arrows only on hover / focus and
// towards a side that can scroll, Shift + wheel and horizontal wheel scroll the shelf while a plain wheel scrolls the
// page, the keyboard (Tab / Shift+Tab between regions, Left / Right / Home / End inside, the focused poster kept in
// view, Enter, Menu key), right click, "See all" and reduced motion.
Item {
    id: root

    readonly property bool compact: root.width < Theme.compactBreakpoint
    readonly property int gutter: root.compact ? Theme.pageGutterSm : Theme.pageGutterLg

    width: 1024
    height: 640

    ListModel {
        id: manyModel
    }

    ListModel {
        id: fewModel

        ListElement {
            title: "Kuzey"
            kind: "series"
            posterUrl: ""
            year: 2020
            watched: true
            progress: 0
            available: true
            matchPending: false
        }

        ListElement {
            title: "Yörünge 7"
            kind: "movie"
            posterUrl: ""
            year: 2019
            watched: false
            progress: 0.4
            available: false
            matchPending: false
        }

        ListElement {
            title: "Bekleyen"
            kind: "movie"
            posterUrl: ""
            year: 0
            watched: false
            progress: 0
            available: true
            matchPending: true
        }
    }

    // Only title and kind: the other roles take their defaults.
    ListModel {
        id: minimalModel

        ListElement {
            title: "Plain"
            kind: "movie"
        }
    }

    ListModel {
        id: cardModel

        ListElement {
            title: "Kuzey"
            season: 2
            episode: 5
            minutesLeft: 18
            progress: 0.5
        }

        ListElement {
            title: "Film"
            minutesLeft: 52
            progress: 0.2
        }
    }

    Flickable {
        id: page

        anchors.fill: parent
        contentWidth: width
        contentHeight: column.height + root.height
        boundsBehavior: Flickable.StopAtBounds

        Column {
            id: column

            width: page.width
            spacing: Theme.space8

            AppButton {
                id: before

                x: root.gutter
                text: qsTrId("play")
            }

            Shelf {
                id: shelfA

                width: page.width
                gutter: root.gutter
                compact: root.compact
                title: "Many"
                model: manyModel
                seeAllVisible: true
            }

            Shelf {
                id: shelfB

                width: page.width
                gutter: root.gutter
                compact: root.compact
                title: "Few"
                model: fewModel
            }

            Shelf {
                id: cards

                width: page.width
                gutter: root.gutter
                compact: root.compact
                variant: "landscape"
                title: qsTrId("continue_watching")
                model: cardModel
            }
        }
    }

    Component {
        id: spyComponent

        SignalSpy {}
    }

    Component {
        id: minimalShelf

        Shelf {
            width: root.width
            model: minimalModel
        }
    }

    TestCase {
        id: testCase

        function spy(target, signalName) {
            return createTemporaryObject(spyComponent, root, {
                                             "target": target,
                                             "signalName": signalName
                                         });
        }

        function item(shelf, index) {
            const list = shelf.list;
            const found = list.itemAtIndex(index);
            verify(found !== null, "no item " + index);
            return found;
        }

        // The item lies fully inside the list's viewport, the gutter kept free on both sides.
        function fullyInView(shelf, index) {
            const list = shelf.list;
            // The current item exists even outside the viewport (itemAtIndex only knows the laid out ones).
            const it = index === list.currentIndex ? list.currentItem : list.itemAtIndex(index);
            if (!it)
                return false;
            return it.x - shelf.gutter >= list.contentX - 0.5 && it.x + it.width + shelf.gutter <= list.contentX
                    + list.width + 0.5;
        }

        function leave() {
            mouseMove(root, root.width - 1, root.height - 1);
            mouseMove(root, 0, 0);
        }

        function settle() {
            wait(Theme.motionBase * 2);
        }

        name: "Shelf"
        when: windowShown

        function initTestCase() {
            for (let i = 0; i < 30; ++i)
                manyModel.append({
                                     "title": "Movie " + i,
                                     "kind": "movie",
                                     "posterUrl": "",
                                     "year": 2000 + i,
                                     "watched": false,
                                     "progress": 0,
                                     "available": true,
                                     "matchPending": false
                                 });
        }

        function init() {
            LanguageManager.setLanguage("en");
            Motion.reduced = false;
            root.width = 1024;
            root.height = 640;
            page.contentY = 0;
            // Stop a scroll animation left over from the previous test (QA T-019: under load a test could pass its
            // last tryVerify while the animation still ran; it then overwrote the contentX reset below). scrollTo
            // with reduced motion stops it and jumps.
            Motion.reduced = true;
            for (const shelf of [shelfA, shelfB, cards]) {
                shelf.list.currentIndex = 0;
                shelf.scrollTo(shelf.minContentX);
            }
            Motion.reduced = false;
            root.forceActiveFocus();
            leave();
            settle();
        }

        function cleanupTestCase() {
            Motion.reduced = false;
            LanguageManager.setLanguage("system");
        }

        // ------------------------------------------------------------------ roles and sizes
        function test_rolesBecomePosterStates() {
            compare(shelfB.count, 3);
            const watched = item(shelfB, 0);
            verify(watched.watched);
            compare(watched.kind, "series");
            compare(watched.year, 2020);
            const offline = item(shelfB, 1);
            verify(!offline.available);
            compare(offline.progress, 0.4);
            verify(findChild(offline, "offlineVeil").visible);
            compare(findChild(offline, "offlineBadge").text, qsTrId("not_connected"));
            compare(offline.Accessible.name, "Yörünge 7, Not connected, 40% watched");
            const pending = item(shelfB, 2);
            verify(pending.matchPending);
            verify(findChild(pending, "awaitingBadge").visible);
            // Missing roles: defaults.
            const shelf = createTemporaryObject(minimalShelf, root);
            const plain = shelf.list.itemAtIndex(0);
            verify(plain !== null);
            compare(plain.title, "Plain");
            verify(plain.available);
            verify(!plain.watched);
            verify(!plain.matchPending);
            compare(plain.progress, 0);
            compare(plain.year, 0);
        }

        function test_compactAndWideSizes() {
            // < 1440: compact.
            verify(root.compact);
            let first = item(shelfA, 0);
            compare(first.width, 148);
            compare(first.height, 222);
            compare(first.mapToItem(shelfA, 0, 0).x, 32);
            compare(findChild(shelfA, "shelfTitle").x, 32);
            compare(item(cards, 0).width, 264);
            compare(item(cards, 0).height, 149);
            compare(shelfA.list.height, 222 + Theme.shelfPaddingTop + Theme.shelfPaddingBottom);
            compare(cards.list.height, 149 + Theme.shelfPaddingTop + Theme.shelfPaddingBottom);
            // >= 1440: wide.
            root.width = 1440;
            root.height = 900;
            verify(!root.compact);
            // The list lays its items out again on the next polish.
            tryVerify(() => item(shelfA, 0).mapToItem(shelfA, 0, 0).x === 56);
            first = item(shelfA, 0);
            compare(first.width, 184);
            compare(first.height, 276);
            compare(first.mapToItem(shelfA, 0, 0).x, 56);
            compare(findChild(shelfA, "shelfTitle").x, 56);
            compare(item(cards, 0).width, 300);
            compare(item(cards, 0).height, 169);
            // Posters keep 2:3, cards 16:9 (rounded).
            compare(first.height / first.width, Theme.posterRatio);
            // Gap between posters (QA T-019: item 1 is moved at the list's next polish, which can come after the
            // contentX change awaited above when the machine is loaded).
            tryVerify(() => item(shelfA, 1).x - (first.x + first.width) === Theme.posterGap, 1000, "gap " + (item(shelfA,
                                                                                                                  1).x - (first.x
                                                                                                                          + first.width)));
        }

        function test_titleAndSeeAll() {
            const title = findChild(shelfA, "shelfTitle");
            compare(title.text, "Many");
            compare(title.font.pixelSize, Theme.typeH2Size);
            compare(shelfA.list.Accessible.name, "Many");
            const link = shelfA.seeAllLink;
            verify(link.visible);
            verify(!shelfB.seeAllLink.visible);
            compare(link.Accessible.name, qsTrId("see_all"));
            verify(link.x >= title.x + title.width);
            const clicked = spy(shelfA, "seeAllClicked");
            mouseClick(link);
            compare(clicked.count, 1);
            LanguageManager.setLanguage("tr");
            compare(link.Accessible.name, "Tümünü gör");
        }

        // ------------------------------------------------------------------ arrows
        function test_arrowsOnlyOnHoverAndTowardsScrollableSides() {
            const left = shelfA.leftArrow;
            const right = shelfA.rightArrow;
            verify(!left.visible);
            verify(!right.visible, "no arrows without hover or focus");
            // Hover at the start: only the right arrow.
            mouseMove(shelfA.list, 300, 100);
            tryCompare(right, "opacity", 1);
            verify(!left.visible, "nothing to the left at the start");
            compare(right.Accessible.name, qsTrId("scroll_right"));
            // Arrow sits on the posters' vertical center, 8 px inside the edge.
            compare(right.x + right.width, shelfA.width - Theme.shelfArrowInset);
            compare(right.width, Theme.shelfArrowSize);
            // Click: about 80 % of the width.
            const start = shelfA.list.contentX;
            mouseClick(right);
            tryCompare(shelfA.list, "contentX", start + shelfA.list.width * Theme.shelfPageFraction);
            tryCompare(left, "opacity", 1);
            compare(left.Accessible.name, qsTrId("scroll_left"));
            // At the end: no right arrow.
            shelfA.scrollTo(shelfA.maxContentX);
            tryCompare(shelfA.list, "contentX", shelfA.maxContentX);
            tryCompare(right, "visible", false);
            verify(left.visible);
            mouseClick(left);
            tryCompare(shelfA.list, "contentX", shelfA.maxContentX - shelfA.list.width * Theme.shelfPageFraction);
            tryCompare(right, "opacity", 1);
            // Mouse leaves: both hidden.
            leave();
            tryCompare(left, "visible", false);
            tryCompare(right, "visible", false);
            // A shelf that fits has none.
            mouseMove(shelfB.list, 100, 100);
            settle();
            verify(!shelfB.leftArrow.visible);
            verify(!shelfB.rightArrow.visible);
        }

        function test_arrowsOnFocusAndNotTabStops() {
            shelfA.list.forceActiveFocus(Qt.TabFocusReason);
            tryCompare(shelfA.rightArrow, "opacity", 1);
            verify(!shelfA.leftArrow.visible);
            compare(shelfA.rightArrow.focusPolicy, Qt.NoFocus);
            root.forceActiveFocus();
            tryCompare(shelfA.rightArrow, "visible", false);
        }

        // ------------------------------------------------------------------ wheel (G3)
        function test_wheel() {
            const list = shelfA.list;
            const step = shelfA.itemWidth + Theme.posterGap;
            const start = list.contentX;
            // Plain vertical wheel: the page scrolls, the shelf does not.
            mouseWheel(list, 300, 100, 0, -120);
            compare(list.contentX, start);
            tryVerify(() => page.contentY > 0, 1000, "the page did not scroll");
            page.contentY = 0;
            // Shift + wheel down: one item to the right.
            mouseWheel(list, 300, 100, 0, -120, Qt.NoButton, Qt.ShiftModifier);
            compare(list.contentX, start + step);
            compare(page.contentY, 0);
            // Shift + wheel up: back.
            mouseWheel(list, 300, 100, 0, 120, Qt.NoButton, Qt.ShiftModifier);
            compare(list.contentX, start);
            // Horizontal wheel / touchpad: the shelf.
            mouseWheel(list, 300, 100, -240, 0);
            compare(list.contentX, start + 2 * step);
            compare(page.contentY, 0);
            // Never past the ends.
            mouseWheel(list, 300, 100, 120 * 10, 0);
            compare(list.contentX, shelfA.minContentX);
            for (let i = 0; i < 40; ++i)
                mouseWheel(list, 300, 100, -120 * 4, 0);
            compare(list.contentX, shelfA.maxContentX);
        }

        // ------------------------------------------------------------------ keyboard
        function test_tabMovesBetweenRegions() {
            before.forceActiveFocus(Qt.TabFocusReason);
            keyClick(Qt.Key_Tab);
            verify(shelfA.seeAllLink.activeFocus, "Tab did not reach See all");
            verify(findChild(shelfA.seeAllLink, "focusRing").visible);
            keyClick(Qt.Key_Tab);
            verify(shelfA.list.activeFocus, "Tab did not reach shelf A");
            verify(item(shelfA, 0).showFocus);
            keyClick(Qt.Key_Tab);
            verify(shelfB.list.activeFocus, "Tab did not reach shelf B");
            verify(item(shelfB, 0).showFocus);
            verify(!item(shelfA, 0).showFocus);
            keyClick(Qt.Key_Tab);
            verify(cards.list.activeFocus, "Tab did not reach the card shelf");
            verify(item(cards, 0).showFocus);
            keyClick(Qt.Key_Backtab);
            verify(shelfB.list.activeFocus);
            keyClick(Qt.Key_Backtab);
            verify(shelfA.list.activeFocus);
            keyClick(Qt.Key_Backtab);
            keyClick(Qt.Key_Backtab);
            verify(before.activeFocus, "Shift+Tab did not go back to the button");
        }

        function test_arrowKeysMoveAndScrollIntoView() {
            const list = shelfA.list;
            const activated = spy(shelfA, "activated");
            list.forceActiveFocus(Qt.TabFocusReason);
            compare(list.currentIndex, 0);
            keyClick(Qt.Key_Left);
            compare(list.currentIndex, 0, "no wrap at the start");
            verify(list.activeFocus, "Left at the start keeps the focus");
            for (let i = 1; i <= 8; ++i) {
                keyClick(Qt.Key_Right);
                compare(list.currentIndex, i);
                verify(item(shelfA, i).showFocus);
                verify(item(shelfA, i).Accessible.focused);
                verify(!item(shelfA, i - 1).showFocus);
                tryVerify(() => fullyInView(shelfA, i), 1000, "poster " + i + " not scrolled into view");
            }
            verify(list.contentX > shelfA.minContentX);
            keyClick(Qt.Key_Return);
            compare(activated.count, 1);
            compare(activated.signalArguments[0][0], 8);
            keyClick(Qt.Key_Enter);
            keyClick(Qt.Key_Space);
            compare(activated.count, 3);
            keyClick(Qt.Key_End);
            compare(list.currentIndex, manyModel.count - 1);
            tryVerify(() => fullyInView(shelfA, manyModel.count - 1));
            tryCompare(list, "contentX", shelfA.maxContentX);
            keyClick(Qt.Key_Right);
            compare(list.currentIndex, manyModel.count - 1, "no wrap at the end");
            keyClick(Qt.Key_Home);
            compare(list.currentIndex, 0);
            tryCompare(list, "contentX", shelfA.minContentX);
            // Going left from a poster at the left edge scrolls back with the gutter free.
            keyClick(Qt.Key_End);
            tryCompare(list, "contentX", shelfA.maxContentX);
            for (let i = 0; i < 10; ++i)
                keyClick(Qt.Key_Left);
            tryVerify(() => fullyInView(shelfA, list.currentIndex));
        }

        function test_focusReturnsToAVisiblePoster() {
            const list = shelfA.list;
            list.currentIndex = 0;
            // Scrolled by mouse far away from the current poster, then focused by Tab.
            mouseWheel(list, 300, 100, -120 * 10, 0);
            const view = list.contentX;
            verify(view > 0);
            before.forceActiveFocus(Qt.TabFocusReason);
            keyClick(Qt.Key_Tab);
            keyClick(Qt.Key_Tab);
            verify(list.activeFocus);
            verify(list.currentIndex > 0, "the current poster is one in view");
            verify(fullyInView(shelfA, list.currentIndex));
            compare(list.contentX, view);
        }

        function test_menuKeyAndRightClick() {
            const list = shelfA.list;
            const menu = spy(shelfA, "contextMenuRequested");
            list.forceActiveFocus(Qt.TabFocusReason);
            keyClick(Qt.Key_Right);
            keyClick(Qt.Key_Menu);
            compare(menu.count, 1);
            compare(menu.signalArguments[0][0], 1);
            compare(menu.signalArguments[0][1], item(shelfA, 1));
            keyClick(Qt.Key_F10, Qt.ShiftModifier);
            compare(menu.count, 2);
            // Right click on another poster: it becomes current.
            const third = item(shelfA, 2);
            mouseClick(third, 10, 20, Qt.RightButton);
            compare(menu.count, 3);
            compare(menu.signalArguments[2][0], 2);
            compare(menu.signalArguments[2][2], 10);
            compare(menu.signalArguments[2][3], 20);
            compare(list.currentIndex, 2);
            // Cards: the "…" button.
            const cardMenu = spy(cards, "contextMenuRequested");
            mouseClick(item(cards, 1).moreButton);
            compare(cardMenu.count, 1);
            compare(cardMenu.signalArguments[0][0], 1);
        }

        function test_clickActivates() {
            const activated = spy(shelfB, "activated");
            mouseClick(item(shelfB, 1));
            compare(activated.count, 1);
            compare(activated.signalArguments[0][0], 1);
            compare(shelfB.list.currentIndex, 1);
            const cardActivated = spy(cards, "activated");
            mouseClick(item(cards, 0));
            compare(cardActivated.count, 1);
        }

        function test_cardShelfRoles() {
            const first = item(cards, 0);
            compare(first.subtitle, "S2 E5 · 18 min left");
            compare(first.progress, 0.5);
            verify(first.available);
            compare(item(cards, 1).subtitle, "52 min left");
            compare(cards.list.Accessible.name, qsTrId("continue_watching"));
        }

        // ------------------------------------------------------------------ reduced motion
        function test_smoothScrollingAndReducedMotion() {
            const list = shelfA.list;
            const target = list.contentX + list.width * Theme.shelfPageFraction;
            // Smooth: on the way first.
            shelfA.scrollBy(list.width * Theme.shelfPageFraction);
            verify(list.contentX < target, "the arrow scroll is animated");
            tryCompare(list, "contentX", target);
            // Reduced motion: at once.
            Motion.reduced = true;
            shelfA.scrollBy(-list.width * Theme.shelfPageFraction);
            compare(list.contentX, shelfA.minContentX);
            list.forceActiveFocus(Qt.TabFocusReason);
            keyClick(Qt.Key_End);
            compare(list.contentX, shelfA.maxContentX);
        }
    }
}
