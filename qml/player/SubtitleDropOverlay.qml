// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Makara

// Accepts subtitle files dragged onto the player (US-015).
FileDropArea {
    function accepts(file: url): bool {
        return Player.isSubtitleFile(file);
    }

    objectName: "subtitleDrop"
    //% "Drop to load subtitles"
    text: qsTrId("drop_sub")
    hint: ".srt · .ass · .ssa · .vtt" // i18n-allow: file suffixes
}
