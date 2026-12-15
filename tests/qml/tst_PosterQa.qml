// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import Makara
import MakaraTest

// QA for T-018 (US-005, US-017, US-021, NFR-11): Poster and ContinueCard edge cases the developer's tests leave out.
// Accessible names of every state combination in both languages, progress boundaries, the 2 px accent focus ring,
// reduced motion (no scale, opacity still animated; switched while hovered), compact sizes with Turkish badges that
// must fit inside the poster / card, long titles elided inside the face, the card's empty / boundary values.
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

    TestCase {
        id: testCase

        function poster(properties) {
            return createTemporaryObject(posterComponent, root, properties || {});
        }

        function card(properties) {
            return createTemporaryObject(cardComponent, root, properties || {});
        }

        function child(item, name) {
            const found = findChild(item, name);
            verify(found !== null, "no " + name);
            return found;
        }

        function leave() {
            mouseMove(root, 1, 1);
        }

        // `inner` lies inside `outer` (both mapped to root), with `margin` kept free.
        function inside(inner, outer, margin) {
            const a = inner.mapToItem(root, 0, 0);
            const b = outer.mapToItem(root, 0, 0);
            return a.x >= b.x + margin - 0.5 && a.y >= b.y + margin - 0.5 && a.x + inner.width <= b.x + outer.width
                    - margin + 0.5 && a.y + inner.height <= b.y + outer.height - margin + 0.5;
        }

        name: "PosterQa"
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

        // ------------------------------------------------------------------ accessible names
        function test_accessibleNames_data() {
            return [
                        {
                            tag: "watched en",
                            lang: "en",
                            props: {
                                watched: true
                            },
                            name: "Yörünge 7, Watched"
                        },
                        {
                            tag: "watched tr",
                            lang: "tr",
                            props: {
                                watched: true
                            },
                            name: "Yörünge 7, İzlendi"
                        },
                        {
                            tag: "awaiting tr",
                            lang: "tr",
                            props: {
                                matchPending: true
                            },
                            name: "Yörünge 7, Eşleşme bekliyor"
                        },
                        {
                            tag: "offline + watched tr",
                            lang: "tr",
                            props: {
                                available: false,
                                watched: true
                            },
                            name: "Yörünge 7, Bağlı değil, İzlendi"
                        },
                        {
                            tag: "offline + awaiting en",
                            lang: "en",
                            props: {
                                available: false,
                                matchPending: true
                            },
                            name: "Yörünge 7, Not connected, Awaiting match"
                        },
                        {
                            tag: "offline + progress tr",
                            lang: "tr",
                            props: {
                                available: false,
                                progress: 0.3
                            },
                            name: "Yörünge 7, Bağlı değil, %30 izlendi"
                        },
                        {
                            tag: "watched hides progress",
                            lang: "en",
                            props: {
                                watched: true,
                                progress: 0.5
                            },
                            name: "Yörünge 7, Watched"
                        },
                        {
                            tag: "progress over 1 clamps",
                            lang: "en",
                            props: {
                                progress: 1.7
                            },
                            name: "Yörünge 7, 100% watched"
                        },
                        {
                            tag: "negative progress ignored",
                            lang: "en",
                            props: {
                                progress: -0.2
                            },
                            name: "Yörünge 7"
                        },
                        {
                            tag: "tiny progress rounds to 0",
                            lang: "en",
                            props: {
                                progress: 0.001
                            },
                            name: "Yörünge 7, 0% watched"
                        }
                    ];
        }

        function test_accessibleNames(data) {
            LanguageManager.setLanguage(data.lang);
            const p = poster(data.props);
            compare(p.Accessible.name, data.name);
            compare(p.Accessible.role, Accessible.Button);
        }

        function test_accessibleNameFollowsLanguageAndStateChanges() {
            const p = poster();
            compare(p.Accessible.name, "Yörünge 7");
            p.available = false;
            compare(p.Accessible.name, "Yörünge 7, Not connected");
            LanguageManager.setLanguage("tr");
            compare(p.Accessible.name, "Yörünge 7, Bağlı değil");
            compare(child(p, "offlineBadge").text, "Bağlı değil");
            p.available = true;
            compare(p.Accessible.name, "Yörünge 7");
            verify(!child(p, "offlineVeil").visible);
            verify(!child(p, "offlineBadge").visible);
        }

        function test_progressBoundaries() {
            const p = poster({
                                 "progress": 1.7
                             });
            const line = child(p, "posterProgress");
            verify(line.visible);
            compare(line.clampedValue, 1);
            p.progress = 0;
            verify(!line.visible, "no line at 0");
            p.progress = -0.5;
            verify(!line.visible, "no line below 0");
            p.progress = 0.5;
            verify(line.visible);
            // Inside the face, 8 px from the sides and the bottom.
            verify(inside(line, p, Theme.posterBadgeInset - 0.5));
            p.watched = true;
            verify(!line.visible);
            verify(child(p, "watchedDot").visible);
        }

        // ------------------------------------------------------------------ focus ring
        function test_focusRingIsTwoPixelAccent() {
            const p = poster({
                                 "showFocus": true
                             });
            const ring = child(p, "focusRing");
            verify(ring.visible);
            compare(Theme.focusRingWidth, 2);
            const outer = ring.children[0];
            compare(outer.border.width, 2);
            verify(Qt.colorEqual(outer.border.color, Theme.colorAccent));
            // Outside the poster face.
            verify(ring.width > p.width && ring.height > p.height);
            // Hover alone is not focus.
            p.showFocus = false;
            mouseMove(p, p.width / 2, p.height / 2);
            verify(p.hovered);
            verify(!ring.visible);
        }

        function test_hoverShadowOnlyOnHover() {
            const p = poster();
            const shadow = child(p, "posterShadow");
            p.showFocus = true;
            verify(!shadow.active, "keyboard focus alone has no hover shadow");
            p.showFocus = false;
            mouseMove(p, 10, 10);
            verify(shadow.active);
            compare(shadow.item.level, 1);
        }

        // ------------------------------------------------------------------ reduced motion
        function test_reducedMotionCaptionStillFades() {
            Motion.reduced = true;
            const p = poster();
            const caption = child(p, "posterCaption");
            const frame = child(p, "posterFrame");
            mouseMove(p, p.width / 2, p.height / 2);
            // Opacity is still animated (only the scale goes).
            verify(caption.opacity < 1, "caption jumped although only the scale should stop");
            tryCompare(caption, "opacity", 1);
            compare(frame.scale, 1);
        }

        function test_reducedMotionSwitchedWhileHovered() {
            const p = poster();
            const frame = child(p, "posterFrame");
            mouseMove(p, p.width / 2, p.height / 2);
            tryCompare(frame, "scale", Theme.posterHoverScale);
            Motion.reduced = true;
            tryCompare(frame, "scale", 1);
            // Let a running Behavior animation end before switching back.
            wait(Theme.motionBase * 2);
            verify(p.hovered);
            Motion.reduced = false;
            tryCompare(frame, "scale", Theme.posterHoverScale);
        }

        function test_reducedMotionCard() {
            Motion.reduced = true;
            const c = card({
                               "minutesLeft": 5
                           });
            const frame = child(c, "cardFrame");
            const hint = child(c, "playHint");
            mouseMove(c, c.width / 2, c.height / 2);
            verify(hint.opacity < 1, "play hint jumped although only the scale should stop");
            tryCompare(hint, "opacity", 1);
            wait(Theme.motionBase * 2);
            compare(frame.scale, 1, "card scales with reduced motion");
        }

        // ------------------------------------------------------------------ fit at compact sizes (TR is longest)
        function test_compactBadgesFit_data() {
            return [
                        {
                            tag: "en",
                            lang: "en"
                        },
                        {
                            tag: "tr",
                            lang: "tr"
                        }
                    ];
        }

        function test_compactBadgesFit(data) {
            LanguageManager.setLanguage(data.lang);
            const p = poster({
                                 "available": false,
                                 "matchPending": true,
                                 "progress": 0.4,
                                 "kind": "series"
                             });
            compare(p.width, 148);
            const offline = child(p, "offlineBadge");
            verify(inside(offline, p, Theme.posterBadgeInset - 0.5), data.tag + ": offline badge leaves the poster ("
                   + offline.width + ")");
            const awaiting = child(p, "awaitingBadge");
            verify(awaiting.visible);
            verify(inside(awaiting, p, 0), data.tag + ": awaiting badge leaves the poster (" + awaiting.width + ")");
            // The offline badge sits above the progress line, not on it.
            const line = child(p, "posterProgress");
            verify(offline.mapToItem(root, 0, 0).y + offline.height <= line.mapToItem(root, 0, 0).y, data.tag
                   + ": badge overlaps the progress line");
            // Card: offline badge, title and subtitle inside 264 x 149.
            const c = card({
                               "available": false,
                               "season": 12,
                               "episode": 24,
                               "minutesLeft": 118,
                               "progress": 0.3
                           });
            compare(c.width, 264);
            compare(c.height, 149);
            waitForRendering(c);
            verify(inside(child(c, "offlineBadge"), c, Theme.posterBadgeInset - 0.5), data.tag + ": card badge");
            const subtitle = child(c, "cardSubtitle");
            verify(!subtitle.truncated, data.tag + ": card subtitle cut off: " + subtitle.text);
            const s = subtitle.mapToItem(root, 0, 0);
            const cp = c.mapToItem(root, 0, 0);
            verify(inside(subtitle, c, 0), data.tag + ": subtitle " + JSON.stringify(s) + " " + subtitle.width + "x"
                   + subtitle.height + " card " + JSON.stringify(cp) + " " + c.width + "x" + c.height);
        }

        function test_longTitlesAreElidedInside() {
            const longTitle = "The Extraordinarily Long and Winding Title of a Film That Never Seems to End";
            // Unscaled (no hover / focus) so the geometry compares 1:1; truncation does not depend on visibility.
            const p = poster({
                                 "title": longTitle
                             });
            waitForRendering(p);
            const caption = child(p, "captionTitle");
            verify(caption.truncated);
            compare(caption.elide, Text.ElideRight);
            verify(inside(caption, p, 0));
            const placeholderTitle = child(p, "placeholderTitle");
            verify(inside(placeholderTitle, p, 0));
            verify(placeholderTitle.lineCount <= Theme.placeholderTitleMaxLines);
            compare(p.Accessible.name, longTitle);
            const c = card({
                               "title": longTitle,
                               "minutesLeft": 3
                           });
            waitForRendering(c);
            const cardTitle = child(c, "cardTitle");
            verify(cardTitle.truncated);
            compare(cardTitle.elide, Text.ElideRight);
            verify(inside(cardTitle, c, 0));
        }

        function test_yearZeroHidesTheYear() {
            const p = poster({
                                 "year": 0,
                                 "showFocus": true
                             });
            verify(!child(p, "captionYear").visible);
        }

        // ------------------------------------------------------------------ card values
        function test_cardBoundaries() {
            const c = card();
            // No progress: no line; nothing watched yet.
            verify(!child(c, "cardProgress").visible);
            compare(c.subtitle, "0 min left");
            c.progress = 1;
            verify(child(c, "cardProgress").visible);
            // Up next wins over minutes.
            c.season = 3;
            c.episode = 1;
            c.upNext = true;
            c.minutesLeft = 40;
            compare(c.subtitle, "Up next: S3 E1");
            LanguageManager.setLanguage("tr");
            compare(c.subtitle, "Sıradaki: S3 B1");
            c.available = false;
            compare(c.Accessible.name, "Kuzey Işığı, Sıradaki: S3 B1, Bağlı değil");
            compare(c.Accessible.role, Accessible.Button);
            // Keyboard focus: the accessible focus follows.
            c.showFocus = true;
            verify(c.Accessible.focused);
        }

        function test_cardHoverShadowAndScale() {
            const c = card();
            const shadow = child(c, "cardShadow");
            verify(!shadow.active);
            mouseMove(c, c.width / 2, c.height / 2);
            verify(shadow.active);
            compare(shadow.item.level, 1);
            tryCompare(child(c, "cardFrame"), "scale", Theme.posterHoverScale);
            compare(c.z, 1);
            leave();
            tryCompare(child(c, "cardFrame"), "scale", 1);
        }

        function test_cardSkeletonWhileLoadingAndUnreadableImage() {
            const c = card({
                               "imageUrl": "file://" + TestEnv.path("images/missing-still.png")
                           });
            tryCompare(c.image, "status", Image.Error);
            verify(!c.imageShown);
            verify(child(c, "cardFallback").visible, "an unreadable still falls back to the gradient");
            verify(!child(c, "cardSkeleton").visible);
        }
    }
}
