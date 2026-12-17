// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "Error.h"
#include "repositories/MediaFileRepository.h" // ParsedKind, UnmatchedReason

#include <QList>
#include <QString>
#include <QStringList>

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
    qint64 addedAt = 0;    // newest file of the item
    bool watched = false;  // movie: one of its files watched; series: every episode file on disk watched
    double progress = 0.0; // 0-1, 0 when watched. Movie: furthest saved position of an unwatched file;
                           // series: share of its episode files that are watched (US-017 "N/M")
    // Pending series only: the files' series_group_key (pending movies are keyed by title + year).
    QString groupKey;
    QList<qint64> folderIds; // folders holding the item's present files, ascending (availability)
    bool available = true;   // one of them is online; set by Home, the queries do not know it

    friend bool operator==(const ShelfItem &, const ShelfItem &) = default;
};

// One poster of a browsing grid (Movies / Series; T-017).
struct GridItem
{
    ShelfItem item;
    qint64 lastFileId = 0; // newest file id (tie-break of "Recently added")
    friend bool operator==(const GridItem &, const GridItem &) = default;
};

// A genre shelf of Home (US-028): its newest items.
struct GenreShelf
{
    int genreId = 0;   // TMDB genre id (movies and series share ids)
    QString name;      // in the interface language
    int itemCount = 0; // all items of the genre, not only `items`
    QList<ShelfItem> items;
    friend bool operator==(const GenreShelf &, const GenreShelf &) = default;
};

// A file to play for a shelf item (value type).
struct PlayableFile
{
    qint64 fileId = 0;
    qint64 folderId = 0;
    QString relPath; // relative to the folder

    friend bool operator==(const PlayableFile &, const PlayableFile &) = default;
};

// A "Continue watching" card (US-018): a movie stopped half-way, or a series with the episode it goes on with.
struct ContinueItem
{
    ShelfItem::Kind kind = ShelfItem::Kind::Movie;
    qint64 itemId = 0; // movies.id / series.id
    QString title;
    std::optional<int> year;
    QString overview;
    QString backdropFile; // relative to images/
    QString stillFile;    // of the episode
    PlayableFile file;
    int season = 0; // movies: 0
    int episode = 0;
    bool upNext = false;    // the episode after a watched one: starts from the beginning
    double positionS = 0.0; // where it goes on; 0 for upNext
    double durationS = 0.0; // 0 = unknown, and for upNext
    qint64 activity = 0;    // last watched, epoch seconds

    friend bool operator==(const ContinueItem &, const ContinueItem &) = default;
};

// A file on disk without a match (S-07, US-019).
struct UnmatchedFile
{
    PlayableFile file;
    ParsedKind parsedKind = ParsedKind::Unknown;
    UnmatchedReason reason = UnmatchedReason::None;
    bool isExtra = false;
    double savedPosition = 0.0; // seconds, if it was left half-way

    friend bool operator==(const UnmatchedFile &, const UnmatchedFile &) = default;
};

// Movie detail page data (S-04, US-007).
struct MovieDetail
{
    qint64 movieId = 0;
    QString title;
    QString originalTitle;
    std::optional<int> year;
    std::optional<int> runtimeMin;
    std::optional<double> rating;
    QString overview;
    QString posterFile; // relative to images/
    QString backdropFile;
    QStringList genres; // in TMDB order, names in the interface language
    // The file "Play" opens: the largest present file, those in a preferred (online) folder first; nullopt = none on
    // disk.
    std::optional<PlayableFile> file;
    std::optional<double> positionS; // saved position of `file`
    std::optional<double> durationS;
    bool watched = false; // one of the movie's present files is watched

    friend bool operator==(const MovieDetail &, const MovieDetail &) = default;
};

// A season of a series with episode files on disk.
struct SeasonInfo
{
    int season = 0;       // 0 = specials
    int episodeCount = 0; // episode files on disk
    int watchedCount = 0;

    friend bool operator==(const SeasonInfo &, const SeasonInfo &) = default;
};

// Series detail page data (S-05, US-008).
struct SeriesDetail
{
    qint64 seriesId = 0;
    QString title;
    QString originalTitle;
    std::optional<int> firstAirYear;
    std::optional<int> lastAirYear;
    QString overview;
    QString posterFile;
    QString backdropFile;
    QStringList genres;
    QList<SeasonInfo> seasons; // seasons on disk, ascending, season 0 ("specials") last
    QList<qint64> folderIds;   // folders holding its episode files

    friend bool operator==(const SeriesDetail &, const SeriesDetail &) = default;
};

// One episode file of a season (EpisodeListModel row).
struct EpisodeRow
{
    qint64 fileId = 0;
    qint64 folderId = 0;
    int season = 0;
    int episode = 0;
    QString title;
    QString overview;
    QString stillFile; // relative to images/
    std::optional<int> runtimeMin;
    bool watched = false;
    double progress = 0.0; // 0-1 saved position, 0 when watched
    QString relPath;       // relative to the folder
    std::optional<double> positionS;
    std::optional<double> durationS;

    // Where "Resume" starts, in seconds; 0 = nothing to resume.
    [[nodiscard]] double resumePosition() const { return watched ? 0.0 : positionS.value_or(0.0); }

    friend bool operator==(const EpisodeRow &, const EpisodeRow &) = default;
};

// Read-only queries of the browsing screens (architecture: SQL in one place; T-016 starts it with Home, T-017 adds
// grids and details). Main thread only (Database).
//
// Shelf / grid items (US-005, US-006): one per matched movie, one per matched series (all its episodes together), and
// while matching is pending one per parsed movie (title + year) or per series group (series_group_key), shown with
// the parsed title and a placeholder poster (US-004). A pending file whose parsed movie title + year or
// series_group_key equals that of a matched file joins that file's movie / series (no second "pending" poster for a
// new file of a known item). Never shown: unmatched files, extras, missing files (presence 'missing', US-030).
class LibraryQueries
{
public:
    explicit LibraryQueries(Database &database);

    // "Recently added": the `limit` newest items by their newest file's added_at (a series by its latest episode),
    // ties by the newest file id.
    [[nodiscard]] std::expected<QList<ShelfItem>, Error> recentlyAdded(int limit) const;
    // Number of shelf items in the library (same rules as recentlyAdded without a limit).
    [[nodiscard]] std::expected<int, Error> shelfItemCount() const;
    // Every unmatched file on disk (extras included, last), by folder and path.
    [[nodiscard]] std::expected<QList<UnmatchedFile>, Error> unmatchedFiles() const;
    // Their number without the extras.
    [[nodiscard]] std::expected<int, Error> unmatchedCount() const;
    // What "Play" opens for the item: a movie's largest file (then the oldest row), a series' first episode (lowest
    // season, then episode; season 0 "specials" last). nullopt if the item has no present file.
    // `preferredFolders` (the online ones): of several files of that movie / episode, one in such a folder is taken.
    [[nodiscard]] std::expected<std::optional<PlayableFile>, Error>
    firstPlayable(const ShelfItem &item, const QList<qint64> &preferredFolders = {}) const;
    // Title line of the player (US-009): "Film", "Dizi – S01E02 – Bölüm adı" (without an episode title only the first
    // two), the parsed title while matching is pending; empty for an unknown or unparsed file.
    [[nodiscard]] std::expected<QString, Error> playTitle(qint64 fileId) const;

    // Every movie (kind Movie) or every series (kind Series) of the library, matched and pending, unordered (the
    // models sort with the interface language's collation).
    [[nodiscard]] std::expected<QList<GridItem>, Error> gridItems(ShelfItem::Kind kind) const;
    // Genres of matched movies and series together (pending items have none). genreShelves(): the genres with at least
    // `minItems` items, most items first (ties by name), each with its `limitItems` newest items. genreItems(): every
    // item of a genre, unordered. genreName(): empty for an unknown id.
    [[nodiscard]] std::expected<QList<GenreShelf>, Error> genreShelves(int limitShelves = 8, int limitItems = 20,
                                                                       int minItems = 3) const;
    [[nodiscard]] std::expected<QList<GridItem>, Error> genreItems(int genreId) const;
    // Movies and series, pending ones included, whose title or original title contains `text` (TextNormalize::fold: no
    // difference between cases, accents and Turkish letters); unordered, empty for a blank text (US-029).
    [[nodiscard]] std::expected<QList<GridItem>, Error> searchItems(const QString &text) const;
    [[nodiscard]] std::expected<QString, Error> genreName(int genreId) const;
    // nullopt if there is no such movie / series.
    // `preferredFolders`: folders whose files are played first (the online ones).
    [[nodiscard]] std::expected<std::optional<MovieDetail>, Error>
    movieDetail(qint64 movieId, const QList<qint64> &preferredFolders = {}) const;
    [[nodiscard]] std::expected<std::optional<SeriesDetail>, Error> seriesDetail(qint64 seriesId) const;
    // The season's episode files on disk (matched, present, no extras) by episode number, then file id.
    [[nodiscard]] std::expected<QList<EpisodeRow>, Error> episodes(qint64 seriesId, int season) const;
    // The episode file the series' "Play" opens: the one "Continue watching" goes on with (ContinueWatching::target,
    // also for a series removed from that shelf); without one the first unwatched (specials after every regular
    // season), or the first one (watched) when everything is watched; nullopt without episode files.
    [[nodiscard]] std::expected<std::optional<EpisodeRow>, Error>
    nextEpisode(qint64 seriesId, const QList<qint64> &preferredFolders = {}) const;
    // The episode file that follows the finished one (ContinueWatching::after); nullopt if there is none or `fileId` is
    // not a matched episode.
    [[nodiscard]] std::expected<std::optional<EpisodeRow>, Error>
    episodeAfter(qint64 fileId, const QList<qint64> &preferredFolders = {}) const;

    // "Continue watching": matched movies stopped between 30 s and 90 % and series with a half-watched or next episode
    // (ContinueWatching::target), last watched first. A series removed from the shelf comes back once something of it
    // is watched later.
    [[nodiscard]] std::expected<QList<ContinueItem>, Error>
    continueWatching(int limit, const QList<qint64> &preferredFolders = {}) const;

private:
    // Fills in what the card shows; false if the row is gone.
    [[nodiscard]] std::expected<bool, Error> describe(ContinueItem &item) const;

    Database &m_database;
};
