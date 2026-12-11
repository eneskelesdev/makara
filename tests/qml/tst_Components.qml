// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import Makara

// T-008: shared components (S-10): AppButton, IconButton, Badge, Banner, Toast, AppDialog, ProgressLine, Spinner,
// Skeleton, and the keyboard-only focus ring.
Item {
    id: root

    width: 1024
    height: 640

    Component {
        id: buttonComponent

        AppButton {
            //% "Play"
            text: qsTrId("play")
        }
    }

    Component {
        id: iconButtonComponent

        IconButton {
            iconName: "x"
            //% "Close"
            text: qsTrId("close")
        }
    }

    Component {
        id: badgeComponent

        Badge {}
    }

    Component {
        id: bannerComponent

        Banner {
            width: root.width
            //% "Search library"
            text: qsTrId("search_label")
        }
    }

    Component {
        id: toastComponent

        Toast {}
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
        id: progressComponent

        ProgressLine {
            width: 200
        }
    }

    Component {
        id: spinnerComponent

        Spinner {}
    }

    Component {
        id: skeletonComponent

        Skeleton {
            width: 120
            height: 14
        }
    }

    Component {
        id: spyComponent

        SignalSpy {}
    }

    TestCase {
        id: testCase

        function spy(target, signalName) {
            return createTemporaryObject(spyComponent, testCase, {
                                             target: target,
                                             signalName: signalName
                                         });
        }

        function ring(item) {
            const found = findChild(item, "focusRing");
            verify(found !== null, "no focus ring");
            return found;
        }

        function button(properties) {
            const created = createTemporaryObject(buttonComponent, root, properties || {});
            verify(created !== null);
            return created;
        }

        name: "Components"
        when: windowShown

        // ------------------------------------------------------------------ AppButton
        function test_buttonClicksWithMouseAndKeys() {
            const b = button();
            const clicked = spy(b, "clicked");
            mouseClick(b);
            compare(clicked.count, 1);
            b.forceActiveFocus();
            keyClick(Qt.Key_Space);
            keyClick(Qt.Key_Return);
            keyClick(Qt.Key_Enter);
            compare(clicked.count, 4);
            compare(b.Accessible.name, b.text);
        }

        function test_disabledButtonDoesNotClick() {
            const b = button({
                                 enabled: false
                             });
            const clicked = spy(b, "clicked");
            mouseClick(b);
            b.forceActiveFocus();
            keyClick(Qt.Key_Space);
            b.activate();
            compare(clicked.count, 0);
            verify(!b.activeFocus, "a disabled button takes no focus");
            compare(b.opacity, Theme.opacityDisabled);
        }

        function test_loadingButtonIsNotClickable() {
            const b = button({
                                 loading: true
                             });
            const clicked = spy(b, "clicked");
            mouseClick(b);
            b.forceActiveFocus();
            keyClick(Qt.Key_Space);
            keyClick(Qt.Key_Return);
            compare(clicked.count, 0);
            compare(b.opacity, 1, "loading is not dimmed");
            verify(findChild(b, "buttonSpinner").visible);
            verify(findChild(b, "buttonSpinner").running);
            b.loading = false;
            mouseClick(b);
            compare(clicked.count, 1);
            verify(!findChild(b, "buttonSpinner").visible);
        }

        function test_buttonScalesWhilePressed() {
            const b = button();
            mousePress(b);
            tryCompare(b, "scale", Theme.pressScale);
            mouseRelease(b);
            tryCompare(b, "scale", 1);
        }

        function test_buttonSizesAndVariants() {
            compare(button({
                               size: "sm"
                           }).height, Theme.controlHeightSm);
            compare(button().height, Theme.controlHeight);
            compare(button({
                               size: "lg"
                           }).height, Theme.controlHeightLg);
            const primary = button({
                                       variant: "primary"
                                   });
            verify(Qt.colorEqual(primary.background.color, Theme.colorAccent));
            verify(Qt.colorEqual(primary.foreground, Theme.colorTextOnAccent));
            const danger = button({
                                      variant: "danger"
                                  });
            verify(Qt.colorEqual(danger.foreground, Theme.colorDanger));
            compare(danger.background.border.width, Theme.borderWidth);
            for (const variant of ["secondary", "outline", "ghost"])
                verify(Qt.colorEqual(button({
                                                variant: variant
                                            }).foreground, Theme.colorTextPrimary), variant);
        }

        // ------------------------------------------------------------------ focus ring
        function test_focusRingOnlyForKeyboardFocus() {
            const first = button({
                                     x: 20,
                                     y: 20
                                 });
            const second = button({
                                      x: 200,
                                      y: 20
                                  });
            first.forceActiveFocus(); // programmatic (not keyboard): no ring
            verify(first.activeFocus);
            verify(!ring(first).visible, "ring shown without keyboard focus");

            keyClick(Qt.Key_Tab);
            verify(second.activeFocus, "Tab moves to the next button");
            verify(ring(second).visible, "ring hidden after Tab");
            verify(!ring(first).visible);
            compare(ring(second).width, second.width + 2 * (Theme.focusRingWidth + Theme.focusRingOffset));

            keyClick(Qt.Key_Backtab);
            verify(first.activeFocus);
            verify(ring(first).visible);

            second.forceActiveFocus(Qt.MouseFocusReason);
            verify(!ring(second).visible, "ring shown for mouse focus");
        }

        function test_iconButtonFocusRingAndName() {
            const before = button({
                                      x: 20,
                                      y: 20
                                  });
            const ib = createTemporaryObject(iconButtonComponent, root, {
                                                 x: 200,
                                                 y: 20
                                             });
            compare(ib.width, Theme.iconButtonSize);
            compare(ib.Accessible.name, ib.text);
            verify(ib.text !== "");
            before.forceActiveFocus();
            keyClick(Qt.Key_Tab);
            verify(ib.activeFocus);
            verify(ring(ib).visible);
            const clicked = spy(ib, "clicked");
            keyClick(Qt.Key_Space);
            compare(clicked.count, 1);
            // The tool tip carries the same text (shown on hover / keyboard focus).
            compare(findChild(ib, "toolTip").text, ib.text);
        }

        // ------------------------------------------------------------------ Badge
        function test_badge() {
            const badge = createTemporaryObject(badgeComponent, root, {
                                                    //% "Not connected"
                                                    text: qsTrId("not_connected"),
                                                    variant: "offline"
                                                });
            compare(badge.height, Theme.badgeHeight);
            verify(Qt.colorEqual(badge.color, Theme.colorOfflineBg));
            const label = findChild(badge, "badgeText");
            compare(label.text, badge.text);
            compare(label.font.capitalization, Font.MixedCase); // never upper-cased (Turkish İ/ı)
            compare(label.font.pixelSize, Theme.typeBadgeSize);

            const count = createTemporaryObject(badgeComponent, root, {
                                                    text: Fmt.count(3),
                                                    variant: "count"
                                                });
            verify(Qt.colorEqual(count.color, Theme.colorAccent));
            compare(count.width, Theme.badgeHeight); // round at one digit
            compare(count.radius, count.height / 2);
        }

        // ------------------------------------------------------------------ Banner
        function test_bannerCloseAndAction() {
            const banner = createTemporaryObject(bannerComponent, root, {
                                                     closable: true,
                                                     kind: "warning",
                                                     //% "Go to Settings"
                                                     actionText: qsTrId("go_settings")
                                                 });
            verify(banner.height >= Theme.bannerHeight);
            compare(banner.iconName, "triangle-alert");
            const dismissed = spy(banner, "dismissed");
            const action = spy(banner, "actionTriggered");
            const close = findChild(banner, "bannerClose");
            verify(close.visible);
            compare(close.Accessible.name, close.text);
            mouseClick(close);
            compare(dismissed.count, 1);
            mouseClick(findChild(banner, "bannerAction"));
            compare(action.count, 1);
            compare(banner.Accessible.role, Accessible.StatusBar);

            const plain = createTemporaryObject(bannerComponent, root, {
                                                    kind: "error"
                                                });
            verify(!findChild(plain, "bannerClose").visible);
            verify(!findChild(plain, "bannerAction").visible);
            compare(plain.iconName, "circle-x");
        }

        // ------------------------------------------------------------------ Toast
        function test_toastDefaultDurationIsFiveSeconds() {
            const toast = createTemporaryObject(toastComponent, root);
            compare(toast.duration, 5000);
            compare(toast.duration, Theme.toastDuration);
            verify(!toast.visible);
        }

        function test_toastClosesAfterItsDuration() {
            const toast = createTemporaryObject(toastComponent, root, {
                                                    duration: 150
                                                });
            const closed = spy(toast, "closed");
            //% "Close"
            toast.show("close", "success");
            verify(toast.visible);
            compare(toast.kind, "success");
            // Bottom center of its parent.
            compare(toast.x + toast.width / 2, root.width / 2);
            compare(toast.y + toast.height, root.height - Theme.toastBottomOffset);
            tryCompare(toast, "visible", false, 2000);
            compare(closed.count, 1);
        }

        function test_toastStopsWhileHovered() {
            const toast = createTemporaryObject(toastComponent, root, {
                                                    duration: 150
                                                });
            //% "Close"
            toast.show("close", "error");
            mouseMove(toast, toast.width / 2, toast.height / 2);
            tryCompare(toast, "countingDown", false);
            wait(400);
            verify(toast.visible, "closed while hovered");
            mouseMove(root, 5, 5);
            tryCompare(toast, "visible", false, 2000);
        }

        // T-010 (T-008 review): a new message while the pointer rests on the toast does not start the countdown.
        function test_toastShownAgainWhileHoveredKeepsWaiting() {
            const toast = createTemporaryObject(toastComponent, root, {
                                                    duration: 150
                                                });
            //% "Close"
            toast.show("close", "error");
            mouseMove(toast, toast.width / 2, toast.height / 2);
            tryCompare(toast, "countingDown", false);
            //% "OK"
            toast.show("ok", "success");
            verify(!toast.countingDown, "countdown started under the pointer");
            wait(400);
            verify(toast.visible, "closed while hovered");
            compare(toast.text, qsTrId("ok"));
            mouseMove(root, 5, 5);
            tryCompare(toast, "countingDown", true);
            tryCompare(toast, "visible", false, 2000);
        }

        // T-016 review: the arguments are put in at once; one that contains "%2" (a folder path) does not swallow
        // the next one, and an unused placeholder stays.
        function test_toastArgumentsAreSubstitutedTogether() {
            const toast = createTemporaryObject(toastComponent, root);
            //% "%1 / %2 files"
            toast.showMessage("scan_progress", "error", ["/media/%2 Arşiv/%1", "9"], "/media/%2 Arşiv");
            compare(toast.text, "/media/%2 Arşiv/%1 / 9 files");
            compare(toast.detail, "/media/%2 Arşiv");
            toast.showMessage("scan_progress", "error", ["7"], "");
            compare(toast.text, "7 / %2 files");
            toast.close();
        }

        // ------------------------------------------------------------------ AppDialog
        function openDialog(properties) {
            const dialog = createTemporaryObject(dialogComponent, root, properties || {});
            verify(dialog !== null);
            dialog.open();
            tryCompare(dialog, "opened", true);
            return dialog;
        }

        function test_dialogEscapeRejects() {
            const dialog = openDialog();
            const rejected = spy(dialog, "rejected");
            const accepted = spy(dialog, "accepted");
            keyClick(Qt.Key_Escape);
            tryCompare(dialog, "visible", false);
            compare(rejected.count, 1);
            compare(accepted.count, 0);
        }

        function test_dialogAcceptAndRejectButtons() {
            const dialog = openDialog();
            const rejected = spy(dialog, "rejected");
            const accepted = spy(dialog, "accepted");
            mouseClick(dialog.acceptButton);
            tryCompare(dialog, "visible", false);
            compare(accepted.count, 1);
            compare(rejected.count, 0);

            dialog.open();
            tryCompare(dialog, "opened", true);
            mouseClick(dialog.rejectButton);
            tryCompare(dialog, "visible", false);
            compare(rejected.count, 1);
            compare(accepted.count, 1);
            compare(dialog.rejectButton.text, qsTrId("cancel"));
        }

        function test_dialogWidthAndScrim() {
            const dialog = openDialog();
            compare(dialog.width, Theme.dialogWidth);
            verify(dialog.height > 2 * Theme.space6 + Theme.controlHeight, "dialog has no height");
            compare(dialog.background.height, dialog.height);
            verify(dialog.modal);
            dialog.close();
        }

        // First focus on the safe action, Tab stays inside, focus returns to the opener on close.
        function test_dialogFocus() {
            const opener = button({
                                      x: 20,
                                      y: 20
                                  });
            opener.forceActiveFocus();
            const dialog = openDialog({
                                          acceptVariant: "danger"
                                      });
            verify(dialog.rejectButton.activeFocus, "first focus is not on Cancel");
            keyClick(Qt.Key_Tab);
            verify(dialog.acceptButton.activeFocus);
            verify(ring(dialog.acceptButton).visible);
            keyClick(Qt.Key_Tab);
            verify(dialog.rejectButton.activeFocus, "Tab left the dialog");
            keyClick(Qt.Key_Backtab);
            verify(dialog.acceptButton.activeFocus);
            verify(!opener.activeFocus);
            keyClick(Qt.Key_Escape);
            tryCompare(dialog, "visible", false);
            verify(opener.activeFocus, "focus did not return to the opener");
        }

        function test_dialogWithoutRejectFocusesAccept() {
            const dialog = openDialog({
                                          rejectVisible: false
                                      });
            verify(dialog.acceptButton.activeFocus);
            const rejected = spy(dialog, "rejected");
            keyClick(Qt.Key_Escape);
            tryCompare(dialog, "visible", false);
            compare(rejected.count, 1);
        }

        // ------------------------------------------------------------------ ProgressLine, Spinner, Skeleton
        function test_progressLine() {
            const line = createTemporaryObject(progressComponent, root, {
                                                   value: 0.25
                                               });
            compare(line.height, Theme.progressHeight);
            const fill = findChild(line, "progressFill");
            compare(fill.width, 50);
            line.value = 2;
            compare(fill.width, 200);
            line.value = -1;
            compare(fill.width, 0);
            compare(line.Accessible.role, Accessible.ProgressBar);
        }

        function test_spinner() {
            const spinner = createTemporaryObject(spinnerComponent, root);
            compare(spinner.width, Theme.spinnerSize);
            verify(spinner.running);
            spinner.large = true;
            compare(spinner.width, Theme.spinnerSizeLg);
            spinner.visible = false;
            verify(!spinner.running);
        }

        function test_skeletonPulses() {
            const skeleton = createTemporaryObject(skeletonComponent, root);
            verify(skeleton.running);
            verify(Qt.colorEqual(skeleton.color, Theme.colorBgSurface3));
            // 1 -> 0.5 -> 1, 1200 ms each way, forever (OpacityAnimators write the property only when stopped).
            compare(Theme.motionSkeleton, 1200);
            verify(skeleton.pulse.loops < 0, "pulse is not infinite"); // Animation.Infinite is stored as -1
            compare(skeleton.pulse.animations.length, 2);
            for (const step of skeleton.pulse.animations)
                compare(step.duration, Theme.motionSkeleton);
            compare(skeleton.pulse.animations[0].from, 1);
            compare(skeleton.pulse.animations[0].to, Theme.skeletonOpacityMin);
            compare(skeleton.pulse.animations[1].to, 1);
            skeleton.visible = false;
            verify(!skeleton.running);
            compare(skeleton.opacity, 1);
        }
    }
}
