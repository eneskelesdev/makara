// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Makara

// Top bar status pill while the library is scanned (s02-home #scanning; US-003): "N / M files" (Fmt.count). While the
// folder is still being listed (total 0) it says which folder is scanned instead. Shows a `scanState`; the top bar
// shows it only while a scan runs.
StatusPill {
    id: pill

    property scanState scanState

    done: pill.scanState.done
    total: pill.scanState.total
    text: {
        Fmt.revision;
        if (!pill.counting)
            //% "Scanning %1"
            return qsTrId("scanning_folder").arg(pill.scanState.folderName);
        //% "%1 / %2 files"
        return qsTrId("scan_progress").arg(Fmt.count(pill.scanState.done)).arg(Fmt.count(pill.scanState.total));
    }
}
