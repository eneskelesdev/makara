// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts
import Makara

// "Up next" (s06-player .next-card, US-031): the episode that starts when the countdown of NextEpisode is over, "Play
// now" and "Cancel". Takes the keyboard when it appears.
FocusScope {
    id: card

    // Without a profile (T-052) there is no NextEpisode.
    readonly property bool wanted: Player.persistent && NextEpisode.waiting
    readonly property string headline: {
        if (!card.wanted)
            return "";
        const number = n => String(n).padStart(2, "0");
        //% "Up next: S%1 E%2"
        const next = qsTrId("next_ep").arg(number(NextEpisode.season)).arg(number(NextEpisode.episode));
        // i18n-allow: separator of the player's title line, the same in TR and EN
        return NextEpisode.title === "" ? next : next + " – " + NextEpisode.title;
    }

    onWantedChanged: {
        if (card.wanted)
            playButton.forceActiveFocus(Qt.TabFocusReason);
    }
    visible: card.wanted
    implicitWidth: Theme.nextCardWidth
    implicitHeight: layout.implicitHeight + 2 * Theme.space4
    Accessible.role: Accessible.Dialog
    Accessible.name: card.headline

    Rectangle {
        anchors.fill: parent
        radius: Theme.radiusMd
        color: Theme.colorOsdBg
        border.width: Theme.borderWidth
        border.color: Theme.colorPlayerBorder
    }

    RowLayout {
        id: layout

        anchors.fill: parent
        anchors.margins: Theme.space4
        spacing: Theme.nextCardGap

        Rectangle {
            Layout.alignment: Qt.AlignTop
            implicitWidth: Theme.nextCardThumbWidth
            implicitHeight: Math.round(Theme.nextCardThumbWidth * Theme.landscapeRatio)
            color: Theme.colorBgSurface2

            AppIcon {
                anchors.centerIn: parent
                visible: still.status !== Image.Ready
                name: "tv"
                size: Theme.placeholderIconSize
                color: Theme.colorTextTertiary
            }

            Image {
                id: still

                objectName: "nextStill"
                anchors.fill: parent
                source: card.wanted ? NextEpisode.stillUrl : ""
                asynchronous: true
                fillMode: Image.PreserveAspectCrop
                sourceSize.width: width
                sourceSize.height: height
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: Theme.space1

            AppText {
                objectName: "nextCountdown"
                Layout.fillWidth: true
                text: {
                    Fmt.revision;
                    //% "Starting in %1 s"
                    return qsTrId("next_in").arg(Fmt.count(card.wanted ? NextEpisode.secondsLeft : 0));
                }
                color: Theme.colorTextTertiary
                font.pixelSize: Theme.typeCaptionSize
            }

            AppText {
                objectName: "nextHeadline"
                Layout.fillWidth: true
                text: card.headline
                font.weight: Theme.fontWeightSemibold
                wrapMode: Text.Wrap
                maximumLineCount: 2
                elide: Text.ElideRight
            }

            Flow {
                Layout.fillWidth: true
                Layout.topMargin: Theme.space2
                spacing: Theme.space2

                AppButton {
                    id: playButton

                    objectName: "nextPlay"
                    focus: true
                    size: "sm"
                    variant: "primary"
                    iconName: "play"
                    //% "Play now"
                    text: qsTrId("play_now")
                    onClicked: NextEpisode.playNow()
                }

                AppButton {
                    objectName: "nextCancel"
                    size: "sm"
                    variant: "ghost"
                    //% "Cancel"
                    text: qsTrId("cancel")
                    onClicked: NextEpisode.cancel()
                }
            }
        }
    }
}
