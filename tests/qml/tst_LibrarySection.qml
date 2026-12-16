// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import Makara
import MakaraTest

// T-009: Settings > Library (S-08) on the fake service graph (TestAppContext: temporary database, FakeVolumeSource,
// real scratch directories through TestEnv): add / duplicate / unreadable errors, rows (disk name, path, state,
// "identified by path" badge, "mounted at a new path" note), details with the UUID, state updates on volume changes,
// remove confirmation (focus on Cancel, Esc keeps everything, archive untouched).
Item {
    id: root

    width: 1024
    height: 640

    LibrarySection {
        id: section

        width: root.width
    }

    TestCase {
        id: testCase

        readonly property string uuid: "7C1E4B2A-93F0-4D6E-B8A1-2F5C90D13E77"

        function fileUrl(path) {
            return "file://" + path;
        }

        function repeater() {
            return findChild(section, "folderRepeater");
        }

        function rowAt(index) {
            return repeater().itemAt(index);
        }

        function part(row, name) {
            return findChild(row, name);
        }

        function addOk(path) {
            section.addFolderUrl(fileUrl(path));
            compare(section.errorText, "");
            settle();
        }

        // Rows get their height once their layouts are polished (next frame); clicks need the final positions.
        function settle() {
            tryVerify(() => {
                          for (let i = 0; i < repeater().count; ++i) {
                              if (rowAt(i).height < Theme.listRowIconSize)
                              return false;
                          }
                          return true;
                      });
            waitForRendering(section);
        }

        function init() {
            if (section.removeDialog.opened)
                section.removeDialog.close();
            if (section.temporaryDialog.opened)
                section.temporaryDialog.close();
            TestEnv.setTemporaryPath("");
            TestEnv.clearLibrary();
            TestEnv.clearVolumes();
            section.errorText = "";
            section.expandedFolderId = -1;
        }

        function cleanupTestCase() {
            TestEnv.clearLibrary();
        }

        name: "LibrarySection"
        when: windowShown

        function test_addFolderShowsRow() {
            TestEnv.mount(uuid, TestEnv.path("arsiv"), "ARSIV");
            const dir = TestEnv.makeDir("arsiv/Filmler");
            addOk(dir);
            compare(repeater().count, 1);
            const row = rowAt(0);
            compare(part(row, "folderName").text, "Filmler");
            compare(part(row, "diskName").text, "ARSIV");
            compare(part(row, "statusText").text, qsTrId("st_online"));
            compare(part(row, "folderPath").text, dir);
            compare(part(row, "folderPath").font.family, Theme.fontFamilyMono);
            verify(!part(row, "byPathBadge").visible);
            verify(!part(row, "movedNote").visible);
            verify(!section.addButton.loading);
        }

        function test_duplicateAndNestedShowError() {
            TestEnv.mount(uuid, TestEnv.path("arsiv"), "ARSIV");
            const dir = TestEnv.makeDir("arsiv/Filmler");
            const sub = TestEnv.makeDir("arsiv/Filmler/Dram");
            addOk(dir);
            for (const path of [dir, sub, TestEnv.path("arsiv")]) {
                section.addFolderUrl(fileUrl(path));
                compare(section.errorText, qsTrId("err_folder_dup"));
                verify(findChild(section, "addError").visible);
                compare(findChild(section, "addErrorText").text, qsTrId("err_folder_dup"));
                compare(repeater().count, 1);
            }
            // The same disk at another path, the same folder chosen again.
            TestEnv.unmount(TestEnv.path("arsiv"));
            TestEnv.mount(uuid, TestEnv.path("arsiv2"), "ARSIV");
            section.addFolderUrl(fileUrl(TestEnv.makeDir("arsiv2/Filmler")));
            compare(section.errorText, qsTrId("err_folder_dup"));
            compare(repeater().count, 1);
        }

        function test_unreadableFolderShowsError() {
            section.addFolderUrl(fileUrl(TestEnv.path("yok/Filmler")));
            compare(section.errorText, qsTrId("err_folder_read"));
            compare(repeater().count, 0);
            if (TestEnv.ignoresPermissions())
                return;
            const locked = TestEnv.makeDir("kilitli");
            verify(TestEnv.setReadable(locked, false));
            section.addFolderUrl(fileUrl(locked));
            TestEnv.setReadable(locked, true);
            compare(section.errorText, qsTrId("err_folder_read"));
            compare(repeater().count, 0);
        }

        // T-050: a location that does not last is asked about first; Cancel (focused) and Esc add nothing.
        function test_temporaryLocationAsksFirst() {
            const dialog = section.temporaryDialog;
            const dir = TestEnv.makeDir("gecici/Filmler");
            TestEnv.setTemporaryPath(TestEnv.path("gecici"));
            section.errorText = "old";

            section.addFolderUrl(fileUrl(dir));
            tryCompare(dialog, "opened", true);
            compare(section.errorText, "");
            compare(repeater().count, 0);
            verify(dialog.rejectButton.activeFocus);
            keyClick(Qt.Key_Return);
            tryCompare(dialog, "visible", false);
            compare(repeater().count, 0);

            section.addFolderUrl(fileUrl(dir));
            tryCompare(dialog, "opened", true);
            keyClick(Qt.Key_Escape);
            tryCompare(dialog, "visible", false);
            compare(repeater().count, 0);

            section.addFolderUrl(fileUrl(dir));
            tryCompare(dialog, "opened", true);
            keyClick(Qt.Key_Tab);
            verify(dialog.acceptButton.activeFocus);
            keyClick(Qt.Key_Return);
            tryCompare(dialog, "visible", false);
            compare(section.errorText, "");
            compare(repeater().count, 1);
            compare(part(rowAt(0), "folderPath").text, dir);

            // Already in the library: the error, no question.
            section.addFolderUrl(fileUrl(dir));
            verify(!dialog.visible);
            compare(section.errorText, qsTrId("err_folder_dup"));
        }

        function test_normalDiskDoesNotAsk() {
            TestEnv.setTemporaryPath(TestEnv.path("gecici"));
            TestEnv.mount(uuid, TestEnv.path("arsiv"), "ARSIV");
            section.addFolderUrl(fileUrl(TestEnv.makeDir("arsiv/Filmler")));
            verify(!section.temporaryDialog.visible);
            compare(repeater().count, 1);
        }

        function test_fiveFolders() {
            TestEnv.mount(uuid, TestEnv.path("arsiv"), "ARSIV");
            for (const name of ["A", "B", "C", "D", "E"])
                addOk(TestEnv.makeDir("arsiv/" + name));
            compare(repeater().count, 5);
            compare(part(rowAt(4), "folderName").text, "E");
            settle();
            verify(findChild(section, "folderList").height >= 5 * Theme.listRowIconSize);
        }

        function test_pathModeBadge() {
            // No listed file system holds the folder: identified by path.
            const dir = TestEnv.makeDir("paylasim/Belgeseller");
            addOk(dir);
            const row = rowAt(0);
            verify(part(row, "byPathBadge").visible);
            compare(part(row, "byPathBadge").text, qsTrId("by_path"));
            compare(part(row, "diskName").text, dir);
        }

        function test_statusFollowsVolumes() {
            TestEnv.mount(uuid, TestEnv.path("arsiv"), "ARSIV");
            const dir = TestEnv.makeDir("arsiv/Filmler");
            const moved = TestEnv.makeDir("arsiv2/Filmler");
            addOk(dir);
            const spy = signalSpy.createObject(testCase, {
                                                   target: Folders,
                                                   signalName: "statusChanged"
                                               });

            verify(TestEnv.unmount(TestEnv.path("arsiv")));
            compare(part(rowAt(0), "statusText").text, qsTrId("st_offline"));
            compare(part(rowAt(0), "diskName").text, "ARSIV");
            compare(spy.count, 1);

            TestEnv.mount(uuid, TestEnv.path("arsiv2"), "ARSIV");
            const row = rowAt(0);
            compare(part(row, "statusText").text, qsTrId("st_online"));
            compare(part(row, "folderPath").text, moved);
            verify(part(row, "movedNote").visible);
            compare(part(row, "movedNote").text, qsTrId("path_updated").arg(dir));
            compare(spy.count, 2);

            verify(TestEnv.unmount(TestEnv.path("arsiv2")));
            TestEnv.mount("2222-BBBB", TestEnv.path("arsiv"), "BASKA");
            compare(part(rowAt(0), "statusText").text, qsTrId("st_offline"));
            verify(!part(rowAt(0), "movedNote").visible);
            compare(spy.count, 3);
            spy.destroy();
        }

        function test_duplicateUuidWarning() {
            TestEnv.mount(uuid, TestEnv.path("arsiv"), "ARSIV");
            addOk(TestEnv.makeDir("arsiv/Filmler"));
            verify(!findChild(section, "duplicateNote").visible);
            TestEnv.mount(uuid.toLowerCase(), TestEnv.path("klon"), "ARSIV");
            // FakeVolumeSource derives the device from the UUID string: another spelling is another device.
            compare(part(rowAt(0), "statusText").text, qsTrId("st_dup"));
            verify(findChild(section, "duplicateNote").visible);
        }

        function test_detailsShowUuidOnlyThere() {
            TestEnv.mount(uuid, TestEnv.path("arsiv"), "ARSIV");
            addOk(TestEnv.makeDir("arsiv/Filmler"));
            const row = rowAt(0);
            const details = part(row, "folderDetails");
            verify(!details.visible);
            for (const name of ["folderName", "diskName", "folderPath", "statusText", "itemCount"])
                verify(part(row, name).text.indexOf(uuid) < 0);

            const button = part(row, "detailsButton");
            mouseClick(button);
            verify(details.visible);
            verify(button.highlighted);
            compare(part(row, "detailUuid").value, uuid);
            compare(part(row, "detailLabel").value, "ARSIV");
            compare(part(row, "detailRelPath").value, "/Filmler");
            compare(part(row, "detailMountPoint").value, TestEnv.path("arsiv"));
            compare(part(row, "detailLastScan").value, qsTrId("never_scanned"));
            mouseClick(button);
            verify(!details.visible);
        }

        function test_removeCancelKeepsEverything() {
            TestEnv.mount(uuid, TestEnv.path("arsiv"), "ARSIV");
            addOk(TestEnv.makeDir("arsiv/Filmler"));
            verify(TestEnv.addMediaFiles(rowAt(0).folderId, 3));
            compare(part(rowAt(0), "itemCount").text, qsTrId("item_count", 3));
            settle();

            mouseClick(part(rowAt(0), "removeButton"));
            const dialog = section.removeDialog;
            tryCompare(dialog, "opened", true);
            compare(dialog.title, qsTrId("dlg_remove_title").arg("Filmler"));
            compare(dialog.acceptVariant, "danger");
            tryVerify(() => dialog.rejectButton.activeFocus);
            keyClick(Qt.Key_Escape);
            tryCompare(dialog, "visible", false);
            compare(repeater().count, 1);

            mouseClick(part(rowAt(0), "removeButton"));
            tryCompare(dialog, "opened", true);
            mouseClick(dialog.rejectButton);
            tryCompare(dialog, "visible", false);
            compare(repeater().count, 1);
            compare(part(rowAt(0), "itemCount").text, qsTrId("item_count", 3));
        }

        function test_removeConfirmedDeletesRecordsOnly() {
            TestEnv.mount(uuid, TestEnv.path("arsiv"), "ARSIV");
            const dir = TestEnv.makeDir("arsiv/Filmler");
            TestEnv.makeFile("arsiv/Filmler/Film (2020).mkv");
            addOk(dir);
            addOk(TestEnv.makeDir("arsiv/Diziler"));
            const before = TestEnv.listTree(TestEnv.path("arsiv"));
            // Offline folders can be removed too.
            verify(TestEnv.unmount(TestEnv.path("arsiv")));
            settle();

            mouseClick(part(rowAt(0), "removeButton"));
            const dialog = section.removeDialog;
            tryCompare(dialog, "opened", true);
            mouseClick(dialog.acceptButton);
            tryCompare(dialog, "visible", false);
            compare(section.errorText, "");
            compare(repeater().count, 1);
            compare(part(rowAt(0), "folderName").text, "Diziler");
            compare(TestEnv.listTree(TestEnv.path("arsiv")), before);
        }

        function test_settingsPageHostsTheSection() {
            const page = settingsPage.createObject(root, {
                                                       width: root.width,
                                                       height: root.height
                                                   });
            verify(page.librarySection);
            verify(page.librarySection.width <= Theme.settingsContentMaxWidth);
            page.destroy();
        }
    }

    Component {
        id: signalSpy

        SignalSpy {}
    }

    Component {
        id: settingsPage

        SettingsPage {}
    }
}
