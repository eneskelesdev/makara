// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "Error.h"
#include "TmdbTypes.h"

#include <QFuture>
#include <QJsonDocument>
#include <QObject>
#include <QString>
#include <QUrl>

#include <expected>
#include <optional>

class HttpClient;
class RateLimiter;

// TMDB API v3 client (ADR-004; US-001 key check, US-004 matching, US-020 search). Every call is asynchronous and
// returns QFuture<std::expected<T, Error>> (errors: HttpClient's classification, ParseError for an unexpected answer,
// Unauthorized without a key: no request is sent then). Requests go through one RateLimiter: at most 20 per second.
//
// Base URLs are injected (Endpoints): production https://api.themoviedb.org/3 and https://image.tmdb.org/t/p/;
// MAKARA_TMDB_BASE_URL / MAKARA_TMDB_IMAGE_BASE_URL point them to a fake server (tests, `fake_services` demo).
//
// Authentication: a key starting with "eyJ" is a v4 read access token, sent as `Authorization: Bearer`; any other key
// is a v3 API key, sent as the `api_key` query parameter. The key is never logged in full (HttpClient masks it).
//
// `language` arguments take the app language ("tr", "en") or a full TMDB tag ("tr-TR"); see languageTag().
// Main thread only.
class TmdbClient : public QObject
{
    Q_OBJECT

public:
    struct Endpoints
    {
        QUrl apiBase;   // e.g. https://api.themoviedb.org/3 (no trailing slash needed)
        QUrl imageBase; // e.g. https://image.tmdb.org/t/p/

        [[nodiscard]] static Endpoints production();
        // production(), overridden by MAKARA_TMDB_BASE_URL / MAKARA_TMDB_IMAGE_BASE_URL when set.
        [[nodiscard]] static Endpoints fromEnvironment();
    };

    template <typename T>
    using Result = std::expected<T, Error>;

    static constexpr int kMaxRequestsPerSecond = 20;

    // `maxRequestsPerSecond`: only tests with thousands of requests raise it.
    TmdbClient(HttpClient &http, Endpoints endpoints, QObject *parent = nullptr,
               int maxRequestsPerSecond = kMaxRequestsPerSecond);
    ~TmdbClient() override;

    TmdbClient(const TmdbClient &) = delete;
    TmdbClient &operator=(const TmdbClient &) = delete;
    TmdbClient(TmdbClient &&) = delete;
    TmdbClient &operator=(TmdbClient &&) = delete;

    void setApiKey(const QString &key);
    [[nodiscard]] QString apiKey() const { return m_apiKey; }
    [[nodiscard]] bool hasApiKey() const { return !m_apiKey.isEmpty(); }
    [[nodiscard]] const Endpoints &endpoints() const { return m_endpoints; }
    [[nodiscard]] RateLimiter &rateLimiter() const { return *m_limiter; }

    // GET /authentication. Valid on success; Invalid for 401/403 or no key; NetworkUnavailable for anything else.
    [[nodiscard]] QFuture<TmdbKeyStatus> validateKey();
    // The same check for a candidate key (Settings > TMDB, T-014) without changing apiKey(): requests in flight and
    // later calls keep using the current key.
    [[nodiscard]] QFuture<TmdbKeyStatus> validateKey(const QString &key);

    // GET /search/movie (query, year, language, include_adult=false).
    [[nodiscard]] QFuture<Result<TmdbSearchPage>> searchMovie(const QString &query, std::optional<int> year,
                                                              const QString &language);
    // GET /search/tv (query, first_air_date_year, language, include_adult=false).
    [[nodiscard]] QFuture<Result<TmdbSearchPage>> searchTv(const QString &query, std::optional<int> firstAirYear,
                                                           const QString &language);
    // GET /movie/{id} with append_to_response=images and include_image_language (imageLanguages()).
    [[nodiscard]] QFuture<Result<TmdbMovieDetails>> movieDetails(int id, const QString &language);
    // GET /tv/{id} with append_to_response=images and include_image_language.
    [[nodiscard]] QFuture<Result<TmdbTvDetails>> tvDetails(int id, const QString &language);
    // GET /tv/{tvId}/season/{season}.
    [[nodiscard]] QFuture<Result<TmdbSeasonDetails>> seasonDetails(int tvId, int season, const QString &language);
    // GET /genre/movie/list or /genre/tv/list.
    [[nodiscard]] QFuture<Result<QList<TmdbGenre>>> genreList(TmdbMediaKind kind, const QString &language);

    // imageBase + size + path, e.g. imageUrl("/abc.jpg", "w500") -> https://image.tmdb.org/t/p/w500/abc.jpg.
    // Empty URL for an empty path.
    [[nodiscard]] QUrl imageUrl(const QString &filePath, const QString &size) const;

    // "tr" -> "tr-TR", "en" -> "en-US"; a tag with a region ("de-DE") is kept; empty -> "en-US".
    [[nodiscard]] static QString languageTag(const QString &language);
    // include_image_language: "<lang>,null,en" without duplicates ("tr" -> "tr,null,en", "en" -> "en,null").
    [[nodiscard]] static QString imageLanguages(const QString &language);
    // True for a v4 read access token (sent as Authorization: Bearer).
    [[nodiscard]] static bool isBearerToken(const QString &key);

private:
    // Query parameters as plain (unencoded) name/value pairs; getJson() percent-encodes every value exactly once.
    using QueryItems = QList<std::pair<QString, QString>>;

    [[nodiscard]] QFuture<std::expected<QJsonDocument, Error>> getJson(const QString &path, QueryItems query);
    [[nodiscard]] QFuture<std::expected<QJsonDocument, Error>> getJson(const QString &path, QueryItems query,
                                                                       const QString &key);
    template <typename T, typename Parse>
    [[nodiscard]] QFuture<Result<T>> fetch(const QString &path, QueryItems query, Parse parse);

    HttpClient &m_http;
    Endpoints m_endpoints;
    QString m_apiKey;
    RateLimiter *m_limiter; // child
};
