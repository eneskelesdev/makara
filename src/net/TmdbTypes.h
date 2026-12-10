// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QString>
#include <QStringList>

#include <optional>

// Value types of the TMDB API v3 answers the app uses (ADR-004, T-013). Only the fields Makara needs; a JSON null or
// missing field becomes an empty string / 0 / std::nullopt. Image paths are TMDB file paths ("/abc.jpg"); turn them
// into URLs with TmdbClient::imageUrl().

enum class TmdbMediaKind { Movie, Tv };

// validateKey() result (US-001): the key works, TMDB rejected it, or it could not be checked (no network, timeout,
// server error, rate limit).
enum class TmdbKeyStatus { Valid, Invalid, NetworkUnavailable };

struct TmdbGenre
{
    int id = 0;
    QString name;

    friend bool operator==(const TmdbGenre &, const TmdbGenre &) = default;
};

struct TmdbImage
{
    QString filePath;
    QString language; // ISO 639-1 ("tr", "en"); empty for an image without text (JSON null)
    int width = 0;
    int height = 0;
    double voteAverage = 0.0;
};

struct TmdbImages
{
    QList<TmdbImage> posters;
    QList<TmdbImage> backdrops;
};

// One entry of /search/movie or /search/tv.
struct TmdbSearchResult
{
    int id = 0;
    QString title;         // movie `title`, TV `name`
    QString originalTitle; // movie `original_title`, TV `original_name`
    QString originalLanguage;
    QString date; // movie `release_date`, TV `first_air_date` ("YYYY-MM-DD"; may be empty)
    std::optional<int> year;
    QString overview;
    QString posterPath;
    QString backdropPath;
    QList<int> genreIds;
    double popularity = 0.0;
    double voteAverage = 0.0;
    int voteCount = 0;
    QStringList originCountries; // TV `origin_country` (ISO 3166-1, e.g. "US"); empty for movies
};

struct TmdbSearchPage
{
    int page = 1;
    int totalPages = 0;
    int totalResults = 0;
    QList<TmdbSearchResult> results;
};

struct TmdbMovieDetails
{
    int id = 0;
    QString title;
    QString originalTitle;
    QString originalLanguage;
    QString overview;
    QString tagline;
    QString releaseDate;
    std::optional<int> year;
    std::optional<int> runtime; // minutes; null / 0 -> nullopt
    double voteAverage = 0.0;
    int voteCount = 0;
    QString posterPath;
    QString backdropPath;
    QList<TmdbGenre> genres;
    TmdbImages images; // append_to_response=images
};

struct TmdbSeasonSummary
{
    int id = 0;
    int seasonNumber = 0; // 0: specials
    QString name;
    QString overview;
    QString airDate;
    int episodeCount = 0;
    QString posterPath;
};

struct TmdbTvDetails
{
    int id = 0;
    QString name;
    QString originalName;
    QString originalLanguage;
    QString overview;
    QString tagline;
    QString firstAirDate;
    std::optional<int> year;
    QString lastAirDate; // "YYYY-MM-DD"; empty while no episode has aired / unknown
    std::optional<int> lastAirYear;
    QList<int> episodeRunTime; // minutes
    int numberOfSeasons = 0;
    int numberOfEpisodes = 0;
    double voteAverage = 0.0;
    int voteCount = 0;
    QString posterPath;
    QString backdropPath;
    QList<TmdbGenre> genres;
    QList<TmdbSeasonSummary> seasons;
    TmdbImages images; // append_to_response=images
};

struct TmdbEpisode
{
    int id = 0;
    int seasonNumber = 0;
    int episodeNumber = 0;
    QString name;
    QString overview;
    QString airDate;
    std::optional<int> runtime;
    QString stillPath;
    double voteAverage = 0.0;
};

struct TmdbSeasonDetails
{
    int id = 0;
    int seasonNumber = 0;
    QString name;
    QString overview;
    QString airDate;
    QString posterPath;
    QList<TmdbEpisode> episodes;
};
