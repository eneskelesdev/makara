// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>
#include <QtTypes>

// What "Play" / "Resume" / "Start over" ask for (Router::play). The caller fills in filePath (its folder's current
// path) and startSeconds; PlaybackSession restores the tracks and the subtitle delay of `fileId` in both modes.
struct PlayRequest
{
    enum class Mode : quint8 {
        Start,  // from the beginning
        Resume, // from the saved position
    };

    qint64 fileId = 0; // 0: not a library file
    Mode mode = Mode::Start;
    QString filePath{};        // absolute path
    double startSeconds = 0.0; // Resume: the saved position; 0 for Start
    QString title{};           // shown in the player (LibraryQueries::playTitle); empty: the file name

    friend bool operator==(const PlayRequest &, const PlayRequest &) = default;
};
