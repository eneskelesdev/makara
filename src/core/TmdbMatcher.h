// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QString>
#include <QStringList>

#include <initializer_list>
#include <optional>
#include <utility>

// Pure decision rules of TMDB matching (US-004, ADR-004; used by MatchService). No network, no database: the inputs
// are plain values taken from TMDB answers, so every rule is unit tested with the JSON fixtures.
namespace TmdbMatcher {

// One search result (movie: title / original_title / release year; TV: name / original_name / first air year).
struct Candidate
{
    int id = 0;
    QString title;
    QString originalTitle;
    std::optional<int> year;
    QStringList originCountries; // TV only (ISO 3166-1: "US", "GB")
    int voteCount = 0;
    double popularity = 0.0;
};

enum class Outcome {
    Match,     // exactly one strong candidate: `id`
    Ambiguous, // several strong candidates and nothing to tell them apart: Unmatched / ambiguous
    NoResult,  // no strong candidate (or none with the given year): Unmatched / no_result
};

struct Decision
{
    Outcome outcome = Outcome::NoResult;
    int id = 0;           // TMDB id for Match
    QList<int> tied = {}; // Ambiguous: TMDB ids of the strong candidates

    friend bool operator==(const Decision &, const Decision &) = default;
};

// Chooses the TMDB record for a parsed title (US-004 "yanlış eşleştirmek yerine sormak").
//
// A candidate is strong when its title or original title equals the query after TextNormalize::foldKey() (case,
// accent, Turkish I and punctuation insensitive: "2001 A Space Odyssey" == "2001: A Space Odyssey"), or after
// titleKey() ("Jacobs Ladder" == "Jacob's Ladder", "Part 3" == "Part III"); among several, those equal after foldKey()
// win. Only when no candidate is strong that way, a query ending in a country tag ("The Office US", "... UK") also
// accepts candidates whose title equals the query without the tag and whose origin countries contain that country (or
// are unknown). Partial titles never count ("Inception" != "Inception: The Cobol Job").
//
// - `year` given: only strong candidates of exactly that year (±0) count; one -> Match, several -> the one that is far
//   better known than all others (at least 10 times the votes, or the popularity when votes are few), else Ambiguous;
//   none -> NoResult (a number taken for a year, "Blade Runner 2049.mkv" -> "Blade Runner" / 2049, never matches 1982).
// - no year: one strong candidate -> Match, several -> Ambiguous, none -> NoResult.
// An empty or blank query is NoResult.
[[nodiscard]] Decision choose(const QString &query, std::optional<int> year, const QList<Candidate> &candidates);

// TextNormalize::foldKey() for comparing titles: apostrophes join ("Jacob's" -> "jacobs", not "jacob s") and Roman
// numerals II..X after the first word become digits ("The Godfather Part III" -> "the godfather part 3").
[[nodiscard]] QString titleKey(const QString &title);

// One entry of a TMDB `images.posters` / `images.backdrops` list.
struct ImageOption
{
    QString filePath;
    QString language; // ISO 639-1; empty = no text (iso_639_1 null)
};

// Poster / backdrop preference (US-004): the first image in `language` ("tr", "en"), else the first one without
// language (no text), else the first English one, else `defaultPath` (the record's poster_path / backdrop_path).
// Order within one language is TMDB's (best voted first). Empty when there is nothing at all.
[[nodiscard]] QString pickImage(const QList<ImageOption> &images, const QString &language, const QString &defaultPath);

// The first value that is not blank (text field fallback: interface language -> English -> original title).
// Empty if all are blank.
[[nodiscard]] QString firstNonBlank(std::initializer_list<QString> values);

struct EpisodeNumber
{
    int season = 0;
    int episode = 0;

    friend bool operator==(const EpisodeNumber &, const EpisodeNumber &) = default;
};

// Maps an absolute episode number (a parse that assumed season 1: "Ezel/Ezel 45. Bölüm.mkv") to (season, episode)
// with the series' season list: pairs of (season number, episode count); specials (season 0) are skipped, seasons
// are taken in number order. nullopt if `absolute` < 1 or beyond the last listed episode.
[[nodiscard]] std::optional<EpisodeNumber> mapAbsoluteEpisode(int absolute, QList<std::pair<int, int>> seasons);

} // namespace TmdbMatcher
