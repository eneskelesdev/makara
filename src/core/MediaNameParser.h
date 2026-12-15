// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>
#include <QStringList>
#include <QStringView>
#include <QtTypes>

#include <optional>

// What a library file is, guessed from its path alone (US-003). Pure and reentrant: ScanService calls it on a worker
// thread. Kind::Unknown means "do not guess" (US-004: a file in Unmatched beats a wrong match).
struct ParsedMedia
{
    // Same order as ParsedKind of the data layer (media_files.parsed_kind).
    enum class Kind { Movie, Episode, Unknown };

    Kind kind = Kind::Unknown;
    QString title;              // display title: movie name or series name; empty for Unknown
    std::optional<int> year;    // movie year, or the series year if the path carries one
    std::optional<int> season;  // episodes only; 0 = specials
    std::optional<int> episode; // episodes only; the first one of a multi-episode file
    QString seriesGroupKey;     // episodes only, see seriesGroupKey()
    // Episodes only: true when the season was not in the path (no season folder, no SxxEyy, no "N. Sezon") and 1 was
    // assumed ("Ezel/Ezel 45. Bölüm.mkv"). Such numbers are often absolute; T-015 maps them with the TMDB season list.
    bool seasonAssumed = false;

    friend bool operator==(const ParsedMedia &, const ParsedMedia &) = default;
};

// Version of the parse rules below. Raise it with every change that alters what parseMediaPath() or isExtra() returns
// for some path: ScanService then parses the files of each folder (library_folders.parser_version) again on its next
// scan, unchanged files included, so existing libraries get the new results (T-051).
//   1: a parenthesised year after a quality tag is kept ("Ultra 4K (2019)", T-051).
inline constexpr int kMediaNameParserVersion = 1;

// Parses a path relative to the library folder ('/' separators, e.g. "Dark/Season 2/Dark - S02E05.mkv"). Patterns,
// in this order (first hit wins):
//   1. SxxEyy / sxey in the file name ("S01E01E02" -> episode 1),
//   2. NxNN in the file name ("2x03"),
//   3. a season folder ("Season 2", "Sezon 1", "S01", "1. Sezon", "Specials" = 0) holding a file with an episode
//      marker ("Bölüm 04", "Episode 4", "E04", "4. Bölüm", or a leading number "04 - Pilot") or
//      a trailing number after the name ("Ezel - 01"). If the file name starts with the series (root folder) name,
//      the episode number is looked for after it ("24/Season 1/24 - 01.mkv" -> 1); a leading number counts only
//      otherwise ("01 - Pilot").
//   3b. no season folder: "Bölüm N" / "Episode N" / "N. Bölüm" in a file inside its series folder (the folder name
//      equals the name before the marker, or that name is empty); season from "N. Sezon" / "Season N" before the
//      marker, else 1.
//   4. a movie: the last year 1900-2099 of the file name with a non-empty name before it; if the file name has no
//      year, a parent folder in the "Name (Year)" form; if neither has a year, a file named exactly like its parent
//      folder (movie without a year), unless the name is generic (Videos, Downloads, Yeni Klasör, ...), has fewer
//      than 2 letters, is a number, or reads as an episode/season ("Bölüm 9").
//   A quality tag cuts the name (see cleanMediaTitle()), but the first parenthesised year after it is kept when the
//   part before the tag has no year: "Filmler/Ultra 4K (2019)/Ultra 4K (2019).mkv" -> Movie "Ultra" 2019 (file name
//   first, then the "Name (Year)" folder; the same holds for a series root folder, "Planet Earth II 4K (2016)"). A
//   bare number after the tag is no year ("Film 1080p 2019").
// Rules 3 and 3b search the file name without brackets and without anything from the first quality tag on, and a
// number glued to letters ("1080p") is never an episode. Rule 3b does not apply when a year follows the episode
// number (a movie of a collection: "Star Wars/Star.Wars.Episode.5.The.Empire.Strikes.Back.1980.mkv"). A series name
// taken from a generic/category folder ("Videos/S01E01.mkv") gives Unknown.
// A file named like its own folder never becomes an episode through rules 3/3b ("Episode 50 (2017)/Episode 50
// (2017).mkv" is a movie; "Filmler/Sezon 1/Sezon 1.mkv" is Unknown).
// A season marker repeated before the episode marker ("Dizi Adı 1. Sezon 5. Bölüm", "Show - Season 1 - Episode 5")
// is not part of the series name. Extras (isExtra()) are Unknown.
// The series name is the file name part before the episode pattern, or the series root folder name if that part is
// empty. Anything else is Unknown.
[[nodiscard]] ParsedMedia parseMediaPath(const QString &relPath);

// Display title from a raw name fragment: dots (only when the fragment has no spaces) and underscores become spaces,
// [..] / {..} groups and everything from the first quality tag on (1080p, x264, BluRay, WEB-DL, HDR, ...) are dropped,
// separators at the ends are trimmed, and an all lower case name gets capital word initials ("the office us" ->
// "The Office US"; US, UK, USA, NZ and Roman numerals in upper case). Names with any capital letter are kept as is.
[[nodiscard]] QString cleanMediaTitle(QStringView raw);

// Other titles to search TMDB for when a movie's parsed title finds nothing (T-053), best first, without `title`
// itself: the title without an edition at its end ("Leon the Professional Extended", "Alien Director's Cut"), the names
// of the parent folders that carry the same year ("Jacob's Ladder (1990)"; none for a movie without a year), and each
// of these with a number 2..10 written in Roman numerals ("The Godfather Part 3" -> "The Godfather Part III").
[[nodiscard]] QStringList alternativeMovieTitles(const QString &relPath, const QString &title, std::optional<int> year);

// Groups the episodes of one series: TextNormalize::foldKey(seriesTitle), plus "|" and the series root folder path
// (relative to the library folder) when the series has its own folder. The folded name never contains "|".
[[nodiscard]] QString seriesGroupKey(QStringView seriesTitle, QStringView seriesRootPath);

// Bonus material that is not a library item (ScanService keeps it out of the library, like samples). True for
//   - a file under a folder named Extras, Featurettes, Trailers, Behind The Scenes, Deleted Scenes, Interviews,
//     Sample(s), Ekstralar, Fragman(lar), Kamera Arkası (case and accent insensitive) that sits inside a title folder:
//     not directly in the library root, not under a generic/category folder ("Filmler", "Diziler", ...), and not
//     itself the title ("Diziler/Extras/Season 1/Extras - S01E01.mkv", "Filmler/Kamera Arkası/Kamera Arkası.mkv");
//   - a file name ending in a Plex extra suffix ("-trailer", "-featurette", "-behindthescenes", "-deleted",
//     "-deletedscene", "-interview", "-scene", "-short", "-other", optional number) whose part before the suffix
//     carries a year or equals a folder's title ("Inception (2010)-trailer"; "Big-Short/Big-Short.mkv" is no extra).
// parseMediaPath() returns Unknown for these.
[[nodiscard]] bool isExtra(QStringView relPath);

// Video file extensions taken by the scan (US-003), case insensitive: mkv, mp4, m4v, avi, mov, webm, ts, m2ts, wmv.
[[nodiscard]] bool isVideoFile(QStringView fileName);

// Sample clips are skipped: "sample" anywhere in the file name (case insensitive) and smaller than 150 MiB.
inline constexpr qint64 kSampleMaxBytes = 150LL * 1024 * 1024;
[[nodiscard]] bool isSample(QStringView fileName, qint64 sizeBytes);
