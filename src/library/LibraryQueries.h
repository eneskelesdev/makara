// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "Error.h"

#include <QList>
#include <QString>

#include <expected>
#include <optional>

class Database;

// One poster of a shelf: a movie or a series of the library (value type).
struct ShelfItem
{
    enum class Kind { Movie, Series };

    Kind kind = Kind::Movie;
    // movies.id / series.id; 0 while the item is pending (not matched yet: no detail page).
    qint64 itemId = 0;
    bool pending = false;
    QString title; // metadata title; the parsed title while pending
    std::optional<int> year;
    QString overview;
    QString posterFile; // relative to images/ ("posters/abc.jpg"); empty = none (placeholder poster)
    QString backdropFile;
    qint64 addedAt = 0; // newest file of the item
    // Pending series only: the files' series_group_key (pending movies are keyed by title + year).
    QString groupKey;

    friend bool operator==(const ShelfItem &, const ShelfItem &) = default;
};

// A file to play for a shelf item (value type).
struct PlayableFile
{
    qint64 fileId = 0;
    qint64 folderId = 0;
    QString relPath; // relative to the folder

    friend bool operator==(const PlayableFile &, const PlayableFile &) = default;
};

// Read-only queries of the browsing screens (architecture: SQL in one place; T-016 starts it with Home, T-017 adds
// grids, details and the other shelves). Main thread only (Database).
//
// Shelf items (US-005): one per matched movie, one per matched series (all its episodes together), and while
// matching is pending one per parsed movie (title + year) or per series group (series_group_key), shown with the
// parsed title and a placeholder poster (US-004). Never on a shelf: unmatched files, extras, missing files
// (presence 'missing', US-030).
class LibraryQueries
{
public:
    explicit LibraryQueries(Database &database);

    // "Recently added": the `limit` newest items by their newest file's added_at (a series by its latest episode),
    // ties by the newest file id.
    [[nodiscard]] std::expected<QList<ShelfItem>, Error> recentlyAdded(int limit) const;
    // Number of shelf items in the library (same rules as recentlyAdded without a limit).
    [[nodiscard]] std::expected<int, Error> shelfItemCount() const;
    // What "Play" opens for the item: a movie's largest file (then the oldest row), a series' first episode (lowest
    // season, then episode; season 0 "specials" last). nullopt if the item has no present file.
    [[nodiscard]] std::expected<std::optional<PlayableFile>, Error> firstPlayable(const ShelfItem &item) const;

private:
    Database &m_database;
};
