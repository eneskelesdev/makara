// SPDX-License-Identifier: GPL-3.0-or-later
#include "ContinueWatching.h"

#include "ProgressPolicy.h"

#include <QPair>
#include <QSet>

#include <algorithm>
#include <tuple>

namespace {

QPair<int, int> numberOf(const ContinueWatching::Episode &episode)
{
    return {episode.season, episode.episode};
}

// A second file of a watched episode is watched, too.
QSet<QPair<int, int>> watchedNumbers(const QList<ContinueWatching::Episode> &episodes)
{
    QSet<QPair<int, int>> watched;
    for (const ContinueWatching::Episode &episode : episodes) {
        if (episode.watched) {
            watched.insert(numberOf(episode));
        }
    }
    return watched;
}

// The first unwatched episode after the one at `from`; -1 = none.
qsizetype nextUnwatched(const QList<ContinueWatching::Episode> &episodes, const QSet<QPair<int, int>> &watched,
                        qsizetype from, const QList<qint64> &preferredFolders)
{
    qsizetype next = -1;
    for (qsizetype i = 0; i < episodes.size(); ++i) {
        const ContinueWatching::Episode &episode = episodes.at(i);
        if (numberOf(episode) <= numberOf(episodes.at(from)) || watched.contains(numberOf(episode))) {
            continue;
        }
        const bool earlier = next < 0 || numberOf(episode) < numberOf(episodes.at(next));
        const bool betterFile = next >= 0 && numberOf(episode) == numberOf(episodes.at(next)) &&
                                preferredFolders.contains(episode.folderId) &&
                                !preferredFolders.contains(episodes.at(next).folderId);
        if (earlier || betterFile) {
            next = i;
        }
    }
    return next;
}

} // namespace

bool ContinueWatching::isHalfWatched(bool watched, std::optional<double> positionS, std::optional<double> durationS)
{
    return !watched && positionS &&
           ProgressPolicy::actionFor(*positionS, durationS.value_or(0.0)) == ProgressPolicy::Action::Save;
}

std::optional<ContinueWatching::Target> ContinueWatching::target(const QList<Episode> &episodes,
                                                                 const QList<qint64> &preferredFolders)
{
    const QSet<QPair<int, int>> watched = watchedNumbers(episodes);
    const auto isWatched = [&](const Episode &episode) { return watched.contains(numberOf(episode)); };
    const auto isHalf = [&](const Episode &episode) {
        return isHalfWatched(isWatched(episode), episode.positionS, episode.durationS);
    };
    // A season marked at once has one time: the later episode wins.
    const auto later = [&](qsizetype a, qsizetype b) {
        const auto key = [&](qsizetype i) {
            const Episode &episode = episodes.at(i);
            return std::tuple(episode.activity, episode.season, episode.episode);
        };
        return b < 0 || key(a) > key(b);
    };

    qsizetype last = -1;     // watched last
    qsizetype lastHalf = -1; // left half-way last
    for (qsizetype i = 0; i < episodes.size(); ++i) {
        const Episode &episode = episodes.at(i);
        const bool half = isHalf(episode);
        if (half && later(i, lastHalf)) {
            lastHalf = i;
        }
        if ((half || (episode.watched && episode.season > 0)) && later(i, last)) {
            last = i;
        }
    }
    if (last < 0) {
        return std::nullopt;
    }
    const qint64 activity = episodes.at(last).activity;
    if (last == lastHalf) {
        return Target{.index = last, .resume = true, .activity = activity};
    }

    qsizetype next = nextUnwatched(episodes, watched, last, preferredFolders);
    if (next < 0) {
        next = lastHalf;
    }
    if (next < 0) {
        return std::nullopt;
    }
    return Target{.index = next, .resume = isHalf(episodes.at(next)), .activity = activity};
}

std::optional<qsizetype> ContinueWatching::after(const QList<Episode> &episodes, qint64 fileId,
                                                 const QList<qint64> &preferredFolders)
{
    const auto finished = std::ranges::find(episodes, fileId, &Episode::fileId);
    if (finished == episodes.cend() || finished->season <= 0) {
        return std::nullopt;
    }
    const qsizetype next =
        nextUnwatched(episodes, watchedNumbers(episodes), finished - episodes.cbegin(), preferredFolders);
    return next < 0 ? std::nullopt : std::optional(next);
}
