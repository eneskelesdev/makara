// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts
import Makara

// "Resume or start over?" for an episode with a saved position (s05-series "ep-choice", US-016). Open with ask().
AppDialog {
    id: dialog

    property real fileId: 0
    property int season: 0
    property int episode: 0
    property string episodeTitle: ""
    // Seconds.
    property real position: 0

    signal chosen(real fileId, bool resume)

    function ask(fileId: real, season: int, episode: int, episodeTitle: string, position: real) {
        dialog.fileId = fileId;
        dialog.season = season;
        dialog.episode = episode;
        dialog.episodeTitle = episodeTitle;
        dialog.position = position;
        dialog.open();
    }

    width: Math.min(Theme.dialogWidthChoice, (dialog.parent ? dialog.parent.width : Theme.dialogWidthChoice) - 2
                    * Theme.space6)
    title: {
        Fmt.revision;
        if (dialog.episodeTitle === "") {
            //% "S%1 E%2"
            return qsTrId("cw_ep").arg(Fmt.count(dialog.season)).arg(Fmt.count(dialog.episode));
        }
        //% "S%1 E%2 · %3"
        return qsTrId("season_ep_title").arg(Fmt.count(dialog.season)).arg(Fmt.count(dialog.episode)).arg(
                    dialog.episodeTitle);
    }
    //% "Resume (%1)"
    acceptText: qsTrId("resume_at").arg(Fmt.clock(dialog.position))
    acceptIconName: "play"
    acceptFocused: true
    //% "Start over"
    alternativeText: qsTrId("start_over")
    alternativeIconName: "rotate-ccw"
    onAccepted: dialog.chosen(dialog.fileId, true)
    onAlternative: dialog.chosen(dialog.fileId, false)

    AppText {
        objectName: "choiceText"
        Layout.fillWidth: true
        //% "You stopped this episode at %1."
        text: qsTrId("ep_choice_text").arg(Fmt.clock(dialog.position))
        color: Theme.colorTextSecondary
        wrapMode: Text.Wrap
    }
}
