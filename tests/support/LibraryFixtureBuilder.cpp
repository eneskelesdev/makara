// SPDX-License-Identifier: GPL-3.0-or-later
#include "LibraryFixtureBuilder.h"

#include "Database.h"

#include <QSqlQuery>
#include <QVariant>
#include <QtDebug>

#include <initializer_list>

using namespace Qt::StringLiterals;

namespace {

QVariant text(const QString &value)
{
    return value.isEmpty() ? QVariant() : QVariant(value);
}

template <typename T>
QVariant optional(const std::optional<T> &value)
{
    return value ? QVariant::fromValue(*value) : QVariant();
}

qint64 insert(Database &database, const QString &sql, std::initializer_list<QVariant> values)
{
    auto query = database.prepare(sql);
    if (!query) {
        qWarning() << "LibraryFixtureBuilder:" << query.error().detail;
        return 0;
    }
    for (const QVariant &value : values) {
        query->addBindValue(value);
    }
    if (auto done = Database::exec(*query); !done) {
        qWarning() << "LibraryFixtureBuilder:" << done.error().detail;
        return 0;
    }
    return query->lastInsertId().toLongLong();
}

} // namespace

LibraryFixtureBuilder::LibraryFixtureBuilder(Database &database)
    : m_database(database)
{}

qint64 LibraryFixtureBuilder::addFolder(const QString &absPath)
{
    return insert(m_database,
                  u"INSERT INTO library_folders (identity_mode, volume_uuid, rel_path, last_abs_path, added_at) "
                  u"VALUES ('path', NULL, ?, ?, 1)"_s,
                  {absPath, absPath});
}

qint64 LibraryFixtureBuilder::addMovie(const QString &title, std::optional<int> year, const QString &posterFile,
                                       const QString &backdropFile, const QString &overview)
{
    return insert(m_database,
                  u"INSERT INTO movies (tmdb_id, title, year, overview, poster_file, backdrop_file, meta_language) "
                  u"VALUES ((SELECT COALESCE(MAX(tmdb_id), 0) + 1 FROM movies), ?, ?, ?, ?, ?, 'en')"_s,
                  {title, optional(year), text(overview), text(posterFile), text(backdropFile)});
}

qint64 LibraryFixtureBuilder::addSeries(const QString &title, std::optional<int> firstAirYear,
                                        const QString &posterFile, const QString &backdropFile, const QString &overview)
{
    return insert(m_database,
                  u"INSERT INTO series (tmdb_id, title, first_air_year, overview, poster_file, backdrop_file, "
                  u"meta_language) VALUES ((SELECT COALESCE(MAX(tmdb_id), 0) + 1 FROM series), ?, ?, ?, ?, ?, 'en')"_s,
                  {title, optional(firstAirYear), text(overview), text(posterFile), text(backdropFile)});
}

qint64 LibraryFixtureBuilder::addEpisode(qint64 seriesId, int season, int episode)
{
    return insert(m_database, u"INSERT INTO episodes (series_id, season, episode) VALUES (?, ?, ?)"_s,
                  {seriesId, season, episode});
}

qint64 LibraryFixtureBuilder::addFile(const File &file)
{
    const bool unmatched = file.matchState == u"unmatched"_s;
    return insert(m_database,
                  u"INSERT INTO media_files (folder_id, rel_path, size_bytes, added_at, presence, parsed_kind, "
                  u"parsed_title, parsed_year, parsed_season, parsed_episode, series_group_key, match_state, "
                  u"unmatched_reason, movie_id, episode_id, is_extra) "
                  u"VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"_s,
                  {file.folderId, file.relPath, optional(file.sizeBytes), file.addedAt,
                   file.missing ? u"missing"_s : u"present"_s, file.parsedKind, text(file.parsedTitle),
                   optional(file.parsedYear), optional(file.parsedSeason), optional(file.parsedEpisode),
                   text(file.seriesGroupKey), file.matchState, unmatched ? QVariant(u"no_result"_s) : QVariant(),
                   optional(file.movieId), optional(file.episodeId), file.isExtra ? 1 : 0});
}

bool LibraryFixtureBuilder::buildMatchedLibrary(qint64 folderId, int movies, int series, int files, qint64 baseTime)
{
    const auto done = m_database.transaction([&]() -> std::expected<void, Error> {
        const auto failed = [] { return std::unexpected(Error{.code = ErrorCode::DatabaseQueryFailed}); };
        int fileIndex = 0;
        for (int i = 0; i < movies; ++i, ++fileIndex) {
            const QString name = u"m%1"_s.arg(i);
            const qint64 movie = addMovie(u"Movie %1"_s.arg(i), 1950 + (i % 70), u"posters/%1.jpg"_s.arg(name),
                                          u"backdrops/%1.jpg"_s.arg(name), u"Overview of movie %1."_s.arg(i));
            if (movie == 0 || addFile({.folderId = folderId,
                                       .relPath = u"Movies/%1.mkv"_s.arg(name),
                                       .addedAt = baseTime + fileIndex,
                                       .matchState = u"matched"_s,
                                       .parsedKind = u"movie"_s,
                                       .parsedTitle = u"Movie %1"_s.arg(i),
                                       .movieId = movie,
                                       .sizeBytes = 1'000'000}) == 0) {
                return failed();
            }
        }
        const int episodeFiles = qMax(0, files - movies);
        for (int s = 0; s < series; ++s) {
            const QString name = u"s%1"_s.arg(s);
            const qint64 show = addSeries(u"Series %1"_s.arg(s), 1990 + (s % 30), u"posters/%1.jpg"_s.arg(name),
                                          u"backdrops/%1.jpg"_s.arg(name), u"Overview of series %1."_s.arg(s));
            if (show == 0) {
                return failed();
            }
            const int count = episodeFiles / qMax(1, series) + (s < episodeFiles % qMax(1, series) ? 1 : 0);
            for (int e = 1; e <= count; ++e, ++fileIndex) {
                const qint64 episode = addEpisode(show, 1, e);
                if (episode == 0 || addFile({.folderId = folderId,
                                             .relPath = u"Series/%1/S01E%2.mkv"_s.arg(name).arg(e),
                                             .addedAt = baseTime + fileIndex,
                                             .matchState = u"matched"_s,
                                             .parsedKind = u"episode"_s,
                                             .parsedTitle = u"Series %1"_s.arg(s),
                                             .parsedSeason = 1,
                                             .parsedEpisode = e,
                                             .seriesGroupKey = name,
                                             .episodeId = episode}) == 0) {
                    return failed();
                }
            }
        }
        return {};
    });
    return done.has_value();
}
