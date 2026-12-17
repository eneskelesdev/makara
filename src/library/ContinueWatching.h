// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "library/LibraryQueries.h"

#include <QList>
#include <QString>
#include <QtTypes>

#include <optional>

// The rule of "Continue watching" for a series (US-018): which episode is next. Pure; the queries that use it are
// LibraryQueries::continueWatching() and nextEpisode().
namespace ContinueWatching {

// An episode file on disk.
struct Episode
{
    qint64 fileId = 0;
    qint64 folderId = 0;
    int season = 0;
    int episode = 0;
    bool watched = false;
    std::optional<double> positionS;
    std::optional<double> durationS;
    qint64 activity = 0; // last played or marked as watched, epoch seconds; 0 = never
};

struct Target
{
    qsizetype index = 0; // into the list
    bool resume = false; // stopped half-way; otherwise the episode after a watched one
    qint64 activity = 0; // when the series was last watched
};

// Stopped between 30 s and 90 % (ProgressPolicy).
[[nodiscard]] bool isHalfWatched(bool watched, std::optional<double> positionS, std::optional<double> durationS);

// The episode the series goes on with, from what was watched last: that episode if it was left half-way, otherwise
// the next unwatched one on disk (same season, then later seasons). With nothing after it, an episode left half-way
// earlier. nullopt: nothing was watched, or everything after it was. Specials (season 0) count only when left
// half-way. `preferredFolders`: of several files of the next episode, one in such a folder is taken.
[[nodiscard]] std::optional<Target> target(const QList<Episode> &episodes, const QList<qint64> &preferredFolders = {});

// The episode that follows the one just finished (US-031): the next unwatched one on disk by the rule above, whatever
// was watched last. nullopt after a special or the last one, and for an unknown file.
[[nodiscard]] std::optional<qsizetype> after(const QList<Episode> &episodes, qint64 fileId,
                                             const QList<qint64> &preferredFolders = {});

} // namespace ContinueWatching
