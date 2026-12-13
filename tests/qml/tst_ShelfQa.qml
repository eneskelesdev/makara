// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import Makara

// QA for T-018 (US-005, NFR-11, G3): Shelf edge cases the developer's tests leave out. An empty shelf (no signals,
// no arrows), the edge arrows never take the focus (full Tab cycle while hovered, arrow click keeps the list focus),
// Up / Down go on to the page, the plain / diagonal wheel goes to the page also mid-scroll, reduced motion scrolls
// the keyboard at once, model changes while focused keep a valid current item, a long title and "See all" stay
// inside 1024 px, the arrows' accessible names in Turkish, the card shelf's Home / End.
Item {
    id: root

    width: 1024
    height: 640

    property int upDownToPage: 0

    ListModel {
        id: manyModel
    }

    ListModel {
        id: emptyModel
    }

    ListModel {
        id: cardModel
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
            Keys.onPressed: event => {
                                if (event.key === Qt.Key_Up || event.key === Qt.Key_Down) {
                                    root.upDownToPage += 1;
                                    event.accepted = true;
                                }
                            }

            AppButton {
                id: before

                x: Theme.pageGutterSm
                text: qsTrId("play")
            }

            Shelf {
                id: shelf

                width: page.width
                title: "The Extraordinarily Long and Winding Shelf Title That Never Seems to End at All Anywhere"
                model: manyModel
                seeAllVisible: true
            }

            Shelf {
                id: empty

                width: page.width
                title: "Empty"
                model: emptyModel
            }

            Shelf {
                id: cards

                width: page.width
                variant: "landscape"
                title: "Cards"
                model: cardModel
            }

            AppButton {
                id: after

                x: Theme.pageGutterSm
                text: qsTrId("play")
            }
        }
    }

    Component {
        id: spyComponent

        SignalSpy {}
    }

    TestCase {
        id: testCase

        function spy(target, signalName) {
            return createTemporaryObject(spyComponent, root, {
                                             "target": target,
                                             "signalName": signalName
                                         });
        }

        function leave() {
            mouseMove(root, root.width - 1, root.height - 1);
            mouseMove(root, 0, 0);
        }

        function fill(model, n, prefix) {
            model.clear();
            for (let i = 0; i < n; ++i)
                model.append({
                                 "title": prefix + " " + i,
                                 "kind": "movie",
                                 "minutesLeft": 10 + i,
                                 "progress": 0.5
                             });
        }

        name: "ShelfQa"
        when: windowShown

        function init() {
            LanguageManager.setLanguage("en");
            Motion.reduced = false;
            fill(manyModel, 30, "Movie");
            fill(cardModel, 12, "Card");
            emptyModel.clear();
            root.width = 1024;
            root.height = 640;
            shelf.gutter = Theme.pageGutterSm;
            shelf.compact = true;
            page.contentY = 0;
            root.upDownToPage = 0;
            // Stop a scroll animation left over from the previous test (scrollTo with reduced motion jumps).
            Motion.reduced = true;
            for (const s of [shelf, empty, cards]) {
                s.list.currentIndex = s.count > 0 ? 0 : -1;
                s.scrollTo(s.minContentX);
            }
            Motion.reduced = false;
            root.forceActiveFocus();
            leave();
            wait(Theme.motionBase * 2);
        }

        function cleanupTestCase() {
            Motion.reduced = false;
            LanguageManager.setLanguage("system");
        }

        // ------------------------------------------------------------------ empty shelf
        function test_emptyShelf() {
            compare(empty.count, 0);
            const activated = spy(empty, "activated");
            const menu = spy(empty, "contextMenuRequested");
            empty.list.forceActiveFocus(Qt.TabFocusReason);
            for (const key of [Qt.Key_Right, Qt.Key_Left, Qt.Key_Home, Qt.Key_End, Qt.Key_Return, Qt.Key_Space,
                               Qt.Key_Menu])
                keyClick(key);
            keyClick(Qt.Key_F10, Qt.ShiftModifier);
            compare(activated.count, 0);
            compare(menu.count, 0);
            mouseMove(empty.list, 200, 50);
            wait(Theme.motionBase * 2);
            verify(!empty.leftArrow.visible);
            verify(!empty.rightArrow.visible);
            mouseWheel(empty.list, 200, 50, -120, 0);
            compare(empty.list.contentX, empty.minContentX);
        }

        // ------------------------------------------------------------------ arrows never take the focus
        function test_arrowsAreNeverTabStops() {
            // Hovered (arrows shown) and scrolled to the middle (both arrows).
            const middle = Math.round((shelf.minContentX + shelf.maxContentX) / 2);
            shelf.scrollTo(middle);
            tryCompare(shelf.list, "contentX", middle);
            mouseMove(shelf.list, 300, 100);
            tryCompare(shelf.leftArrow, "opacity", 1);
            tryCompare(shelf.rightArrow, "opacity", 1);
            before.forceActiveFocus(Qt.TabFocusReason);
            const visited = [];
            for (let i = 0; i < 6; ++i) {
                keyClick(Qt.Key_Tab);
                verify(!shelf.leftArrow.activeFocus && !shelf.rightArrow.activeFocus, "Tab reached an arrow");
                verify(!cards.leftArrow.activeFocus && !cards.rightArrow.activeFocus, "Tab reached a card arrow");
                // The list is a focus scope: its current delegate holds the active focus inside it.
                visited.push(shelf.list.activeFocus ? shelf.list : cards.list.activeFocus ? cards.list :
                                                                                            root.Window.activeFocusItem);
            }
            verify(visited.indexOf(shelf.seeAllLink) >= 0, "See all is a Tab stop");
            verify(visited.indexOf(shelf.list) >= 0, "the shelf is a Tab stop");
            verify(visited.indexOf(cards.list) >= 0, "the card shelf is a Tab stop");
            verify(!shelf.leftArrow.Accessible.focusable);
            verify(!shelf.rightArrow.Accessible.focusable);
            // Back the other way.
            for (let i = 0; i < 6; ++i) {
                keyClick(Qt.Key_Backtab);
                verify(!shelf.leftArrow.activeFocus && !shelf.rightArrow.activeFocus, "Shift+Tab reached an arrow");
            }
        }

        function test_arrowClickKeepsTheListFocus() {
            shelf.list.forceActiveFocus(Qt.TabFocusReason);
            mouseMove(shelf.list, 300, 100);
            tryCompare(shelf.rightArrow, "opacity", 1);
            mouseClick(shelf.rightArrow);
            verify(shelf.list.activeFocus, "clicking an arrow took the focus from the list");
            tryVerify(() => shelf.list.contentX > shelf.minContentX);
        }

        function test_arrowNamesInTurkish() {
            LanguageManager.setLanguage("tr");
            compare(shelf.leftArrow.Accessible.name, "Sola kaydır");
            compare(shelf.rightArrow.Accessible.name, "Sağa kaydır");
            compare(shelf.seeAllLink.Accessible.name, "Tümünü gör");
        }

        function test_arrowsCenteredOnCards() {
            page.contentY = cards.mapToItem(column, 0, 0).y;
            wait(0);
            mouseMove(cards.list, 300, 60);
            tryCompare(cards.rightArrow, "opacity", 1);
            const arrow = cards.rightArrow.mapToItem(root, 0, 0);
            const card = cards.list.itemAtIndex(0).mapToItem(root, 0, 0);
            compare(Math.round(arrow.y + cards.rightArrow.height / 2), Math.round(card.y + cards.itemHeight / 2));
        }

        // The track keeps room above the posters for the hover / focus scale and the 2 px ring (proto.css .rail-track
        // padding 10 px top, 14 px bottom): the posters start Theme.shelfPaddingTop below the list's top, and the ring
        // of a focused (scaled) compact poster lies fully inside the clipped list.
        function test_posterRoomForScaleAndFocusRing() {
            const list = shelf.list;
            list.forceActiveFocus(Qt.TabFocusReason);
            const first = list.currentItem;
            verify(first.showFocus);
            tryCompare(findChild(first, "posterFrame"), "scale", Theme.posterHoverScale);
            const y = first.mapToItem(list, 0, 0).y;
            compare(y, Theme.shelfPaddingTop, "posters sit " + y + " px below the list top");
            const ring = findChild(first, "focusRing");
            verify(ring.visible);
            const top = ring.mapToItem(list, 0, 0).y;
            const bottom = ring.mapToItem(list, 0, ring.height).y;
            verify(top >= 0, "focus ring clipped at the top of the shelf (top " + top + ")");
            verify(bottom <= list.height, "focus ring clipped at the bottom (" + bottom + " > " + list.height + ")");
        }

        // Round 2: the cross-axis offset (contentY = -shelfPaddingTop) survives every way the shelf scrolls or relays
        // out: keys, Home / End, arrows, Shift + wheel, positionViewAtIndex, model reset, compact <-> wide.
        function itemTop(s, index) {
            const it = index === s.list.currentIndex ? s.list.currentItem : s.list.itemAtIndex(index);
            verify(it !== null, "no item " + index);
            return it.mapToItem(s.list, 0, 0).y;
        }

        function checkOffset(s, tag) {
            compare(s.list.contentY, -Theme.shelfPaddingTop, tag + ": contentY");
            const i = s.list.currentIndex >= 0 ? s.list.currentIndex : 0;
            compare(itemTop(s, i), Theme.shelfPaddingTop, tag + ": item top");
        }

        function test_offsetSurvivesScrolling() {
            const list = shelf.list;
            checkOffset(shelf, "start");
            list.forceActiveFocus(Qt.TabFocusReason);
            for (let i = 0; i < 8; ++i)
                keyClick(Qt.Key_Right);
            tryVerify(() => !list.moving && list.currentItem.x + list.currentItem.width + shelf.gutter <= list.contentX
                      + list.width + 0.5);
            checkOffset(shelf, "after Right");
            keyClick(Qt.Key_End);
            tryCompare(list, "contentX", shelf.maxContentX);
            checkOffset(shelf, "after End");
            keyClick(Qt.Key_Home);
            tryCompare(list, "contentX", shelf.minContentX);
            checkOffset(shelf, "after Home");
            mouseWheel(list, 300, 100, 0, -120 * 3, Qt.NoButton, Qt.ShiftModifier);
            checkOffset(shelf, "after Shift+wheel");
            mouseMove(list, 300, 100);
            tryCompare(shelf.rightArrow, "opacity", 1);
            mouseClick(shelf.rightArrow);
            wait(Theme.motionBase * 2);
            checkOffset(shelf, "after arrow");
            // positionViewAtIndex (a ListView API a caller may use): items stay below the top padding.
            list.positionViewAtIndex(20, ListView.Beginning);
            wait(0);
            compare(itemTop(shelf, 20), Theme.shelfPaddingTop, "positionViewAtIndex moved the items vertically");
            list.positionViewAtIndex(0, ListView.Beginning);
            // Model reset / refill.
            fill(manyModel, 25, "Refill");
            wait(0);
            checkOffset(shelf, "after refill");
        }

        function test_offsetAndGutterAtWideWidth() {
            const list = shelf.list;
            root.width = 1440;
            root.height = 900;
            shelf.gutter = Theme.pageGutterLg;
            shelf.compact = false;
            tryVerify(() => list.itemAtIndex(0) && list.itemAtIndex(0).mapToItem(shelf, 0, 0).x === Theme.pageGutterLg,
                      2000, "the first poster is not on the wide gutter");
            compare(list.itemAtIndex(0).height, 276);
            checkOffset(shelf, "wide");
            list.forceActiveFocus(Qt.TabFocusReason);
            const it = list.currentItem;
            tryCompare(findChild(it, "posterFrame"), "scale", Theme.posterHoverScale);
            const ring = findChild(it, "focusRing");
            const top = ring.mapToItem(list, 0, 0).y;
            const bottom = ring.mapToItem(list, 0, ring.height).y;
            // 276 * 0.025 + 4 = 10.9 px over a 10 px padding: about 1 px of the ring is cut, as in proto.css (noted).
            verify(top >= -1.5, "wide: focus ring clipped at the top (" + top + ")");
            verify(bottom <= list.height, "wide: focus ring clipped at the bottom");
            const left = ring.mapToItem(list, 0, 0).x;
            verify(left >= 0, "wide: focus ring clipped on the left (" + left + ")");
            keyClick(Qt.Key_End);
            tryCompare(list, "contentX", shelf.maxContentX);
            const r2 = findChild(list.currentItem, "focusRing");
            tryCompare(findChild(list.currentItem, "posterFrame"), "scale", Theme.posterHoverScale);
            verify(r2.mapToItem(list, r2.width, 0).x <= list.width, "wide: focus ring clipped on the right");
            // Back to compact: still on the gutter and the vertical offset.
            keyClick(Qt.Key_Home);
            tryCompare(list, "contentX", shelf.minContentX);
            root.width = 1024;
            root.height = 640;
            shelf.gutter = Theme.pageGutterSm;
            shelf.compact = true;
            tryVerify(() => list.itemAtIndex(0) && list.itemAtIndex(0).mapToItem(shelf, 0, 0).x === Theme.pageGutterSm,
                      2000, "the first poster is not on the compact gutter");
            checkOffset(shelf, "compact again");
        }

        function test_cardRingInsideTheTrack() {
            page.contentY = cards.mapToItem(column, 0, 0).y;
            const list = cards.list;
            list.forceActiveFocus(Qt.TabFocusReason);
            const ring = findChild(list.currentItem, "focusRing");
            verify(ring.visible);
            verify(ring.mapToItem(list, 0, 0).y >= 0);
            verify(ring.mapToItem(list, 0, ring.height).y <= list.height);
            // Hover scale of a card: inside too.
            mouseMove(list.itemAtIndex(1), 50, 50);
            const frame = findChild(list.itemAtIndex(1), "cardFrame");
            tryCompare(frame, "scale", Theme.posterHoverScale);
            verify(frame.mapToItem(list, 0, 0).y >= 0, "hovered card clipped at the top");
            verify(frame.mapToItem(list, 0, frame.height).y <= list.height, "hovered card clipped at the bottom");
        }

        function test_menuKeyAfterEmptying() {
            const list = shelf.list;
            list.forceActiveFocus(Qt.TabFocusReason);
            keyClick(Qt.Key_Right);
            const menu = spy(shelf, "contextMenuRequested");
            manyModel.clear();
            keyClick(Qt.Key_Menu);
            keyClick(Qt.Key_F10, Qt.ShiftModifier);
            compare(menu.count, 0);
            // The ListView settles its count at the next layout (slow under load): eventually none is current.
            tryCompare(list, "currentIndex", -1);
            // Rows come back while focused: the first is current with the ring.
            fill(manyModel, 4, "Back");
            tryCompare(list, "currentIndex", 0);
            tryVerify(() => list.currentItem && list.currentItem.showFocus);
        }

        // ------------------------------------------------------------------ keys and wheel that belong to the page
        function test_upDownGoOnToThePage() {
            shelf.list.forceActiveFocus(Qt.TabFocusReason);
            keyClick(Qt.Key_Down);
            keyClick(Qt.Key_Up);
            compare(root.upDownToPage, 2, "the shelf swallowed Up / Down");
            verify(shelf.list.activeFocus);
            compare(shelf.list.currentIndex, 0);
        }

        function test_plainWheelMidScrollGoesToThePage() {
            const list = shelf.list;
            mouseWheel(list, 300, 100, -120 * 5, 0);
            const x = list.contentX;
            verify(x > shelf.minContentX);
            // Plain vertical wheel: the page.
            mouseWheel(list, 300, 100, 0, -120);
            compare(list.contentX, x);
            tryVerify(() => page.contentY > 0, 1000, "the page did not scroll");
            page.contentY = 0;
            // Diagonal with equal parts: treated as vertical (page).
            mouseWheel(list, 300, 100, -120, -120);
            compare(list.contentX, x);
            page.contentY = 0;
            // Shift + horizontal-only delta (some systems turn Shift + wheel into a horizontal wheel): the shelf.
            mouseWheel(list, 300, 100, -120, 0, Qt.NoButton, Qt.ShiftModifier);
            verify(list.contentX > x);
            compare(page.contentY, 0);
        }

        // ------------------------------------------------------------------ reduced motion keyboard
        function test_reducedMotionKeyboardScrollsAtOnce() {
            Motion.reduced = true;
            const list = shelf.list;
            list.forceActiveFocus(Qt.TabFocusReason);
            for (let i = 0; i < 10; ++i) {
                keyClick(Qt.Key_Right);
                const it = list.currentItem;
                // In view straight after the key press (no animation).
                verify(it.x + it.width + shelf.gutter <= list.contentX + list.width + 0.5, "not in view at once");
            }
            mouseMove(shelf.list, 300, 100);
            tryCompare(shelf.leftArrow, "opacity", 1);
            const x = list.contentX;
            mouseClick(shelf.leftArrow);
            compare(list.contentX, Math.max(shelf.minContentX, x - list.width * Theme.shelfPageFraction));
        }

        // ------------------------------------------------------------------ model changes while focused
        function test_modelChangesWhileFocused() {
            const list = shelf.list;
            list.forceActiveFocus(Qt.TabFocusReason);
            for (let i = 0; i < 5; ++i)
                keyClick(Qt.Key_Right);
            compare(list.currentIndex, 5);
            const title = list.currentItem.title;
            // A new item in front: the same poster stays current.
            manyModel.insert(0, {
                                 "title": "New",
                                 "kind": "movie"
                             });
            compare(list.currentItem.title, title);
            verify(list.currentItem.showFocus);
            // The current item is removed: still a valid current item with the ring.
            manyModel.remove(list.currentIndex);
            verify(list.currentIndex >= 0 && list.currentIndex < list.count);
            verify(list.currentItem !== null);
            tryVerify(() => list.currentItem.showFocus);
            keyClick(Qt.Key_Right);
            verify(list.currentIndex >= 0 && list.currentIndex < list.count);
            // Refilled: keys work again.
            const activated = spy(shelf, "activated");
            fill(manyModel, 3, "Again");
            keyClick(Qt.Key_End);
            compare(list.currentIndex, 2);
            keyClick(Qt.Key_Return);
            compare(activated.count, 1);
            compare(activated.signalArguments[0][0], 2);
        }

        // A refresh to fewer rows than the current index (model reset / clear + refill) while the shelf has the focus:
        // the focus ring must stay on an existing item and Enter must not report a row that does not exist.
        function test_shrinkBelowTheCurrentIndexWhileFocused() {
            const list = shelf.list;
            list.forceActiveFocus(Qt.TabFocusReason);
            keyClick(Qt.Key_End);
            compare(list.currentIndex, 29);
            const activated = spy(shelf, "activated");
            fill(manyModel, 3, "Fewer");
            compare(list.count, 3);
            verify(list.currentIndex >= 0 && list.currentIndex < list.count, "current index " + list.currentIndex + " of "
                   + list.count + " rows");
            keyClick(Qt.Key_Return);
            if (activated.count > 0)
                verify(activated.signalArguments[0][0] < list.count, "activated(" + activated.signalArguments[0][0]
                       + ") on a shelf of " + list.count);
        }

        function test_emptiedWhileFocusedDoesNotActivate() {
            const list = shelf.list;
            list.forceActiveFocus(Qt.TabFocusReason);
            keyClick(Qt.Key_Right);
            const activated = spy(shelf, "activated");
            manyModel.clear();
            keyClick(Qt.Key_Return);
            compare(activated.count, 0, "Enter on an emptied shelf reported row " + (activated.count > 0
                                                                                     ? activated.signalArguments[0][0] :
                                                                                       ""));
        }

        // ------------------------------------------------------------------ 1024 px
        function test_longTitleAndSeeAllFit() {
            const title = findChild(shelf, "shelfTitle");
            verify(title.truncated, "the long title is elided");
            compare(title.elide, Text.ElideRight);
            const link = shelf.seeAllLink;
            verify(link.visible);
            const linkPos = link.mapToItem(shelf, 0, 0);
            verify(linkPos.x + link.width <= shelf.width - shelf.gutter + 0.5, "See all leaves the shelf (" + (linkPos.x
                                                                                                               + link.width)
                   + ")");
            verify(linkPos.x >= title.x + title.width);
            LanguageManager.setLanguage("tr");
            wait(0);
            const trPos = link.mapToItem(shelf, 0, 0);
            verify(trPos.x + link.width <= shelf.width - shelf.gutter + 0.5, "Tümünü gör leaves the shelf");
        }

        // ------------------------------------------------------------------ card shelf
        function test_cardShelfKeyboard() {
            const list = cards.list;
            const activated = spy(cards, "activated");
            const menu = spy(cards, "contextMenuRequested");
            list.forceActiveFocus(Qt.TabFocusReason);
            verify(list.currentItem.showFocus);
            keyClick(Qt.Key_End);
            compare(list.currentIndex, cardModel.count - 1);
            tryCompare(list, "contentX", cards.maxContentX);
            keyClick(Qt.Key_Space);
            compare(activated.count, 1);
            compare(activated.signalArguments[0][0], cardModel.count - 1);
            keyClick(Qt.Key_Menu);
            compare(menu.count, 1);
            compare(menu.signalArguments[0][1], list.currentItem);
            keyClick(Qt.Key_Home);
            compare(list.currentIndex, 0);
            tryCompare(list, "contentX", cards.minContentX);
        }
    }
}
