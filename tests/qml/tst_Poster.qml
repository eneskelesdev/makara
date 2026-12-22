// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import Makara
import MakaraTest

// T-018 (US-005, US-017, US-021, NFR-11): every Poster state of s10-components (default, hover, keyboard focus,
// watched, partly watched, not connected with and without progress, placeholder, awaiting match, loading), the reduced
// motion variant, the "Continue watching" card (sizes, second line in both languages, play hint, offline) and the
// context menu (items, separator, keyboard, triggered action).
Item {
    id: root

    width: 1024
    height: 640

    Component {
        id: posterComponent

        Poster {
            x: 100
            y: 100
            width: Theme.posterWidthSm
            title: "Yörünge 7"
            year: 2019
        }
    }

    Component {
        id: cardComponent

        ContinueCard {
            x: 100
            y: 100
            width: Theme.landscapeCardWidthSm
            title: "Kuzey Işığı"
        }
    }

    Component {
        id: menuComponent

        ContextMenu {
            actions: [
                {
                    "id": "details",
                    "iconName": "info",
                    "text": qsTrId("details")
                },
                {
                    "id": "watched",
                    "iconName": "check",
                    "text": qsTrId("mark_watched")
                },
                {
                    "separator": true
                },
                {
                    "id": "remove",
                    "iconName": "eye-off",
                    "text": qsTrId("remove_from_row"),
                    "danger": true
                }
            ]
        }
    }

    Component {
        id: spyComponent

        SignalSpy {}
    }

    TestCase {
        id: testCase

        function poster(properties) {
            return createTemporaryObject(posterComponent, root, properties || {});
        }

        function child(item, name) {
            const found = findChild(item, name);
            verify(found !== null, "no " + name);
            return found;
        }

        function spy(target, signalName) {
            return createTemporaryObject(spyComponent, root, {
                                             "target": target,
                                             "signalName": signalName
                                         });
        }

        // Moves the mouse away from everything (no hover left over).
        function leave() {
            mouseMove(root, 1, 1);
        }

        name: "Poster"
        when: windowShown

        function init() {
            LanguageManager.setLanguage("en");
            Motion.reduced = false;
            leave();
        }

        function cleanupTestCase() {
            Motion.reduced = false;
            LanguageManager.setLanguage("system");
        }

        // ------------------------------------------------------------------ Poster
        function test_default() {
            const p = poster();
            compare(p.width, Theme.posterWidthSm);
            compare(p.height, Theme.posterWidthSm * Theme.posterRatio);
            verify(p.placeholderShown);
            verify(!child(p, "offlineVeil").visible);
            verify(!child(p, "offlineBadge").visible);
            verify(!child(p, "watchedDot").visible);
            verify(!child(p, "posterProgress").visible);
            verify(!child(p, "awaitingBadge").visible);
            verify(!child(p, "posterCaption").visible);
            verify(!child(p, "focusRing").visible);
            compare(child(p, "posterFrame").scale, 1);
            compare(p.Accessible.name, "Yörünge 7");
            compare(p.Accessible.role, Accessible.Button);
        }

        function test_hoverScalesShadowsAndShowsTheCaption() {
            const p = poster();
            const frame = child(p, "posterFrame");
            const shadow = child(p, "posterShadow");
            verify(!shadow.active);
            mouseMove(p, p.width / 2, p.height / 2);
            verify(p.hovered);
            tryCompare(frame, "scale", Theme.posterHoverScale);
            verify(shadow.active, "shadow-1 while hovered");
            compare(shadow.item.level, 1);
            const caption = child(p, "posterCaption");
            tryCompare(caption, "opacity", 1);
            verify(caption.visible);
            compare(child(p, "captionTitle").text, "Yörünge 7");
            compare(child(p, "captionYear").text, "2019");
            verify(!child(p, "focusRing").visible, "hover is not keyboard focus");
            // The hovered poster is drawn above its neighbors.
            compare(p.z, 1);
            leave();
            tryCompare(frame, "scale", 1);
            tryCompare(caption, "visible", false);
            verify(!shadow.active);
        }

        function test_hoverScaleIsAnimated() {
            const p = poster();
            const frame = child(p, "posterFrame");
            mouseMove(p, p.width / 2, p.height / 2);
            // Behavior (200 ms OutCubic): not there at once, there within the duration (with slack for a busy machine).
            verify(frame.scale < Theme.posterHoverScale, "the scale jumped");
            tryCompare(frame, "scale", Theme.posterHoverScale, Theme.motionBase * 10);
        }

        function test_keyboardFocusShowsTheRing() {
            const p = poster({
                                 "showFocus": true
                             });
            verify(child(p, "focusRing").visible);
            verify(p.Accessible.focused);
            tryCompare(child(p, "posterFrame"), "scale", Theme.posterHoverScale);
            tryCompare(child(p, "posterCaption"), "opacity", 1);
            p.showFocus = false;
            verify(!child(p, "focusRing").visible);
        }

        function test_reducedMotionKeepsOnlyOpacity() {
            Motion.reduced = true;
            const p = poster();
            const frame = child(p, "posterFrame");
            mouseMove(p, p.width / 2, p.height / 2);
            tryCompare(child(p, "posterCaption"), "opacity", 1);
            wait(Theme.motionBase * 2);
            compare(frame.scale, 1, "no scale with reduced motion");
            p.showFocus = true;
            wait(Theme.motionBase * 2);
            compare(frame.scale, 1);
            verify(child(p, "focusRing").visible);
        }

        function test_watched() {
            const p = poster({
                                 "watched": true,
                                 "progress": 0.5
                             });
            verify(child(p, "watchedDot").visible);
            verify(!child(p, "posterProgress").visible, "a watched poster has no progress line");
            compare(p.Accessible.name, "Yörünge 7, " + qsTrId("watched"));
        }

        function test_partlyWatched() {
            const p = poster({
                                 "progress": 0.42
                             });
            const line = child(p, "posterProgress");
            verify(line.visible);
            compare(line.value, 0.42);
            verify(Qt.colorEqual(line.trackColor, Theme.colorPosterProgressTrack));
            compare(line.height, Theme.progressHeight);
            verify(!child(p, "watchedDot").visible);
            compare(p.Accessible.name, "Yörünge 7, 42% watched");
            LanguageManager.setLanguage("tr");
            compare(p.Accessible.name, "Yörünge 7, %42 izlendi");
        }

        function test_notConnected() {
            const p = poster({
                                 "available": false
                             });
            const veil = child(p, "offlineVeil");
            verify(veil.visible);
            verify(Qt.colorEqual(veil.color, Theme.colorOfflineVeil));
            compare(veil.width, p.width);
            compare(veil.height, p.height);
            const badge = child(p, "offlineBadge");
            verify(badge.visible);
            compare(badge.text, qsTrId("not_connected"));
            compare(badge.iconName, "unplug");
            compare(badge.variant, "offline");
            // Bottom left, 8 px in.
            const corner = badge.mapToItem(p, 0, 0);
            compare(corner.x, Theme.posterBadgeInset);
            compare(corner.y + badge.height, p.height - Theme.posterBadgeInset);
            compare(p.Accessible.name, "Yörünge 7, Not connected");
            LanguageManager.setLanguage("tr");
            compare(badge.text, "Bağlı değil");
            compare(p.Accessible.name, "Yörünge 7, Bağlı değil");
        }

        function test_notConnectedWithProgress() {
            const p = poster({
                                 "available": false,
                                 "progress": 0.3
                             });
            const badge = child(p, "offlineBadge");
            verify(child(p, "posterProgress").visible);
            // The badge moves up above the progress line.
            compare(badge.mapToItem(p, 0, 0).y + badge.height, p.height - Theme.posterOfflineBadgeRaised);
            compare(p.Accessible.name, "Yörünge 7, Not connected, 30% watched");
        }

        function test_placeholderAndAwaitingMatch() {
            const p = poster({
                                 "kind": "series",
                                 "matchPending": true
                             });
            verify(p.placeholderShown);
            verify(child(p, "posterPlaceholder").visible);
            verify(!p.image.visible);
            const badge = child(p, "awaitingBadge");
            verify(badge.visible);
            compare(badge.text, qsTrId("awaiting_match"));
            compare(badge.iconName, "clock");
            compare(p.Accessible.name, "Yörünge 7, Awaiting match");
            // No hand cursor: a pending poster opens nothing.
            compare(child(p, "posterMouseArea").cursorShape, Qt.ArrowCursor);
            p.matchPending = false;
            verify(!badge.visible);
            compare(child(p, "posterMouseArea").cursorShape, Qt.PointingHandCursor);
        }

        function test_loadingSkeletonThenImage() {
            const url = TestEnv.writeImage("posters/loading.png");
            const p = poster({
                                 "posterUrl": url
                             });
            const skeleton = child(p, "posterSkeleton");
            if (p.image.status === Image.Loading) {
                verify(p.loading);
                verify(skeleton.visible, "skeleton while the image loads");
                verify(skeleton.running);
            }
            tryCompare(p.image, "status", Image.Ready);
            verify(!p.loading);
            verify(!skeleton.visible);
            verify(!p.placeholderShown);
            verify(p.image.visible);
            // An unreadable image: placeholder, no skeleton.
            p.posterUrl = "file://" + TestEnv.path("images/none.png");
            tryCompare(p.image, "status", Image.Error);
            verify(p.placeholderShown);
            verify(!skeleton.visible);
        }

        function test_clicks() {
            const p = poster();
            const activated = spy(p, "activated");
            const menu = spy(p, "contextMenuRequested");
            mouseClick(p);
            compare(activated.count, 1);
            mouseClick(p, 20, 30, Qt.RightButton);
            compare(activated.count, 1);
            compare(menu.count, 1);
            compare(menu.signalArguments[0][0], 20);
            compare(menu.signalArguments[0][1], 30);
        }

        // ------------------------------------------------------------------ ContinueCard
        function test_cardSizes() {
            const card = createTemporaryObject(cardComponent, root);
            compare(card.width, 264);
            compare(card.height, 149);
            card.width = Theme.landscapeCardWidth;
            compare(card.width, 300);
            compare(card.height, 169);
        }

        function test_cardSecondLine_data() {
            return [
                        {
                            "tag": "episode en",
                            "language": "en",
                            "props": {
                                "season": 2,
                                "episode": 5,
                                "minutesLeft": 18
                            },
                            "text": "S2 E5 · 18 min left"
                        },
                        {
                            "tag": "episode tr",
                            "language": "tr",
                            "props": {
                                "season": 2,
                                "episode": 5,
                                "minutesLeft": 18
                            },
                            "text": "S2 B5 · 18 dk kaldı"
                        },
                        {
                            "tag": "up next en",
                            "language": "en",
                            "props": {
                                "season": 3,
                                "episode": 1,
                                "upNext": true
                            },
                            "text": "Up next: S3 E1"
                        },
                        {
                            "tag": "up next tr",
                            "language": "tr",
                            "props": {
                                "season": 3,
                                "episode": 1,
                                "upNext": true
                            },
                            "text": "Sıradaki: S3 B1"
                        },
                        {
                            "tag": "movie en",
                            "language": "en",
                            "props": {
                                "minutesLeft": 52
                            },
                            "text": "52 min left"
                        },
                        {
                            "tag": "movie tr",
                            "language": "tr",
                            "props": {
                                "minutesLeft": 52
                            },
                            "text": "52 dk kaldı"
                        }
                    ];
        }

        function test_cardSecondLine(data) {
            LanguageManager.setLanguage(data.language);
            const card = createTemporaryObject(cardComponent, root, data.props);
            compare(card.subtitle, data.text);
            compare(child(card, "cardSubtitle").text, data.text);
            compare(child(card, "cardTitle").text, "Kuzey Işığı");
            compare(card.Accessible.name, "Kuzey Işığı, " + data.text);
        }

        function test_cardStates() {
            const card = createTemporaryObject(cardComponent, root, {
                                                   "minutesLeft": 10,
                                                   "progress": 0.6
                                               });
            // No still: the surface-2 -> base gradient.
            verify(child(card, "cardFallback").visible);
            const line = child(card, "cardProgress");
            verify(line.visible);
            compare(line.value, 0.6);
            compare(line.width, card.width);
            compare(line.radius, 0);
            verify(!child(card, "offlineVeil").visible);
            verify(!child(card, "offlineBadge").visible);
            const hint = child(card, "playHint");
            verify(!hint.visible);
            mouseMove(card, card.width / 2, card.height / 2);
            tryCompare(hint, "opacity", 1);
            tryCompare(child(card, "cardFrame"), "scale", Theme.posterHoverScale);
            leave();
            tryCompare(hint, "visible", false);
            // Keyboard focus: ring and play hint, no scale (proto.css .land-item:focus-visible).
            card.showFocus = true;
            verify(child(card, "focusRing").visible);
            tryCompare(hint, "opacity", 1);
            compare(child(card, "cardFrame").scale, 1);
            card.showFocus = false;
            card.available = false;
            verify(child(card, "offlineVeil").visible);
            const badge = child(card, "offlineBadge");
            verify(badge.visible);
            compare(badge.text, qsTrId("not_connected"));
            // Left of the "…" button, which is top right.
            const more = card.moreButton.mapToItem(card, 0, 0);
            compare(more.x + card.moreButton.width, card.width - Theme.posterBadgeInset);
            compare(more.y, Theme.posterBadgeInset);
            const corner = badge.mapToItem(card, 0, 0);
            compare(corner.x + badge.width, more.x - Theme.space2);
            verify(corner.y >= Theme.posterBadgeInset);
            compare(card.Accessible.name, "Kuzey Işığı, 10 min left, Not connected");
            // A still image replaces the gradient.
            card.imageUrl = TestEnv.writeImage("stills/kuzey.png");
            tryCompare(card.image, "status", Image.Ready);
            verify(card.imageShown);
            verify(!child(card, "cardFallback").visible);
        }

        function test_cardClicks() {
            const card = createTemporaryObject(cardComponent, root);
            const activated = spy(card, "activated");
            const menu = spy(card, "contextMenuRequested");
            mouseClick(card);
            compare(activated.count, 1);
            // The menu is on the "…" button, not on a right click.
            mouseClick(card, 10, 10, Qt.RightButton);
            compare(menu.count, 0);
            mouseClick(card.moreButton);
            compare(menu.count, 1);
            compare(activated.count, 1);
            verify(card.hovered);
        }

        // ------------------------------------------------------------------ ContextMenu
        function test_contextMenu() {
            const menu = createTemporaryObject(menuComponent, root);
            compare(menu.title, qsTrId("ctx_menu"));
            compare(menu.count, 4);
            compare(menu.itemAt(0).objectName, "menuItem_details");
            compare(menu.itemAt(0).text, qsTrId("details"));
            compare(menu.itemAt(2).objectName, "menuSeparator");
            const remove = menu.itemAt(3);
            verify(remove.danger);
            verify(Qt.colorEqual(remove.foreground, Theme.colorDanger));
            verify(menu.width >= Theme.menuMinWidth);
            compare(menu.itemAt(0).height, Theme.menuItemHeight);
            const triggered = spy(menu, "triggered");
            menu.popup(root, 200, 200);
            tryCompare(menu, "opened", true);
            // Keyboard: Down twice -> "Mark as watched", Return triggers and closes.
            keyClick(Qt.Key_Down);
            keyClick(Qt.Key_Down);
            compare(menu.currentIndex, 1);
            keyClick(Qt.Key_Return);
            compare(triggered.count, 1);
            compare(triggered.signalArguments[0][0], "watched");
            tryCompare(menu, "visible", false);
            // Mouse: the danger item.
            menu.popup(root, 200, 200);
            tryCompare(menu, "opened", true);
            mouseClick(menu.itemAt(3));
            compare(triggered.count, 2);
            compare(triggered.signalArguments[1][0], "remove");
            tryCompare(menu, "visible", false);
            // Esc closes without an action.
            menu.popup(root, 200, 200);
            tryCompare(menu, "opened", true);
            keyClick(Qt.Key_Escape);
            tryCompare(menu, "visible", false);
            compare(triggered.count, 2);
            // New actions rebuild the items.
            menu.actions = [
                        {
                            "id": "only",
                            "text": qsTrId("details")
                        }
                    ];
            compare(menu.count, 1);
            compare(menu.itemAt(0).actionId, "only");
        }
    }
}
