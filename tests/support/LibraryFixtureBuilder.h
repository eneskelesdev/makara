// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>

#include <optional>

class Database;

// Writes library rows straight into a test database (library_folders, movies, series, episodes, media_files): shelf
// and model tests describe exactly the rows they need, perf tests fill a large library in one transaction. Every
// method returns the new row id, or 0 after a database error (logged with qWarning). TMDB ids are the next free ones.
class LibraryFixtureBuilder
{
public:
    struct File
    {
        qint64 folderId = 0;
        QString relPath;
        qint64 addedAt = 0;
        QString matchState = QStringLiteral("pending"); // pending | matched | unmatched
        QString parsedKind = QStringLiteral("movie");   // movie | episode | unknown
        QString parsedTitle;
        std::optional<int> parsedYear;
        std::optional<int> parsedSeason;
        std::optional<int> parsedEpisode;
        QString seriesGroupKey;
        std::optional<qint64> movieId;
        std::optional<qint64> episodeId;
        std::optional<qint64> sizeBytes;
        bool isExtra = false;
        bool missing = false; // presence 'missing'
    };

    explicit LibraryFixtureBuilder(Database &database);

    // Path-mode folder (FolderService::refresh() picks it up).
    qint64 addFolder(const QString &absPath);
    qint64 addMovie(const QString &title, std::optional<int> year, const QString &posterFile = {},
                    const QString &backdropFile = {}, const QString &overview = {});
    qint64 addSeries(const QString &title, std::optional<int> firstAirYear, const QString &posterFile = {},
                     const QString &backdropFile = {}, const QString &overview = {});
    qint64 addEpisode(qint64 seriesId, int season, int episode);
    qint64 addFile(const File &file);

    // A matched library of `movies` movies (one file each) and `series` series whose episodes take the remaining
    // `files` files, with posters and backdrops named after the item ("posters/m12.jpg"); file i is added at
    // `baseTime + i`. One transaction. Returns false after a database error.
    bool buildMatchedLibrary(qint64 folderId, int movies, int series, int files, qint64 baseTime);

private:
    Database &m_database;
};
