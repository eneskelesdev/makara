// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>
#include <QtTypes>

// What "Play" / "Resume" / "Start over" ask for (Router::play). Until PlaybackSession (T-022 / T-026) resolves the file
// and its saved position from `fileId`, the caller fills in filePath and startSeconds.
struct PlayRequest
{
    enum class Mode : quint8 {
        Start,  // from the beginning
        Resume, // from the saved position
    };

    qint64 fileId = 0;
    Mode mode = Mode::Start;
    QString filePath;          // absolute path
    double startSeconds = 0.0; // Resume: the saved position; 0 for Start

    friend bool operator==(const PlayRequest &, const PlayRequest &) = default;
};
