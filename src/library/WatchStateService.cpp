// SPDX-License-Identifier: GPL-3.0-or-later
#include "WatchStateService.h"

#include "DbLog.h"

WatchStateService::WatchStateService(Database &database, const Clock &clock, QObject *parent)
    : QObject(parent)
    , m_states(database, clock)
{}

WatchStateService::~WatchStateService() = default;

bool WatchStateService::markFile(qint64 fileId, bool watched)
{
    return finish(m_states.markFile(fileId, watched));
}

bool WatchStateService::markMovie(qint64 movieId, bool watched)
{
    return finish(m_states.markMovie(movieId, watched));
}

bool WatchStateService::markSeason(qint64 seriesId, int season)
{
    return finish(m_states.markSeasonWatched(seriesId, season));
}

bool WatchStateService::finish(const std::expected<void, Error> &result)
{
    if (!result) {
        qCWarning(lcDb) << "cannot store the watched mark:" << result.error().detail;
        return false;
    }
    emit changed();
    return true;
}
