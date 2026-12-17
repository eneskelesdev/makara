// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "Error.h"

#include <QByteArray>
#include <QDateTime>
#include <QFuture>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>

#include <chrono>
#include <expected>
#include <optional>

class HttpClient;
class RateLimiter;
struct HttpRequest;
struct HttpResponse;

struct OpenSubtitlesCredentials
{
    QString apiKey;
    QString username;
    QString password;

    friend bool operator==(const OpenSubtitlesCredentials &, const OpenSubtitlesCredentials &) = default;
};

// The signed-in account's daily downloads.
struct OpenSubtitlesAccount
{
    int allowedDownloads = 0;
    std::optional<int> remainingDownloads; // nullopt: the service did not tell
};

// What to search for: any combination of the file hash and either the matched TMDB title or a text.
struct OpenSubtitlesQuery
{
    QString movieHash;               // OsHash
    std::optional<int> tmdbId;       // a movie
    std::optional<int> parentTmdbId; // a series, with season and episode
    std::optional<int> season;
    std::optional<int> episode;
    QString text; // for an unmatched file
};

struct OpenSubtitlesResult
{
    qint64 fileId = 0;
    QString language; // as the service names it: "tr", "en", "pt-BR"
    QString release;  // release name; may be empty
    QString fileName; // may be empty
    int downloadCount = 0;
    bool hashMatch = false; // made for exactly this video file

    friend bool operator==(const OpenSubtitlesResult &, const OpenSubtitlesResult &) = default;
};

struct OpenSubtitlesDownload
{
    QString fileName;
    QByteArray data;
    std::optional<int> remainingDownloads;
    std::optional<QDateTime> resetAt; // UTC
};

struct OpenSubtitlesError
{
    enum class Kind {
        Service,            // `error.code` tells: no connection, timeout, server error, unexpected answer, ...
        InvalidCredentials, // user name or password refused
        InvalidApiKey,
        NotSignedIn,   // no login yet, or the session has ended: login() again
        QuotaExceeded, // no downloads left today; `resetAt` if the service told
    };

    Kind kind = Kind::Service;
    Error error;
    std::optional<QDateTime> resetAt; // UTC
};

// OpenSubtitles REST API v1 client (ADR-004, ADR-007; US-026, US-027). Asynchronous like TmdbClient. Every request
// carries `Api-Key` and `User-Agent: Makara v<version>` (the form the service asks for); at most one request per
// second. API key, user name, password, session token and download link never appear in a log line or Error::detail.
//
// The session (API key + token) is kept in memory only. The subtitle file itself is fetched without the key and the
// token, and only from an OpenSubtitles address (or the configured server).
// Main thread only.
class OpenSubtitlesClient : public QObject
{
    Q_OBJECT

public:
    template <typename T>
    using Result = std::expected<T, OpenSubtitlesError>;

    // `rateWindow`: one request per window; only tests shorten it.
    OpenSubtitlesClient(HttpClient &http, const QUrl &apiBase, QObject *parent = nullptr,
                        std::chrono::milliseconds rateWindow = std::chrono::seconds(1));
    ~OpenSubtitlesClient() override;

    OpenSubtitlesClient(const OpenSubtitlesClient &) = delete;
    OpenSubtitlesClient &operator=(const OpenSubtitlesClient &) = delete;
    OpenSubtitlesClient(OpenSubtitlesClient &&) = delete;
    OpenSubtitlesClient &operator=(OpenSubtitlesClient &&) = delete;

    // https://api.opensubtitles.com/api/v1
    [[nodiscard]] static QUrl productionBase();
    // productionBase(), overridden by MAKARA_OPENSUBTITLES_BASE_URL when set.
    [[nodiscard]] static QUrl baseFromEnvironment();
    // The server for the rest of a session: the login answer may name another one (VIP accounts). Only an
    // opensubtitles.com host is accepted, and only if `current` is one too; else `current`.
    [[nodiscard]] static QUrl sessionBase(const QUrl &current, const QString &host);

    // POST /login, then GET /infos/user for the remaining downloads. The session changes only on success, so details
    // can be tested without losing the current session. Of overlapping calls the last one started wins.
    [[nodiscard]] QFuture<Result<OpenSubtitlesAccount>> login(const OpenSubtitlesCredentials &credentials);
    // Forgets key and token.
    void signOut();
    [[nodiscard]] bool isSignedIn() const { return !m_session.token.isEmpty(); }

    // GET /subtitles (first page). `languages`: ISO 639-1 codes; empty: all. Needs login().
    [[nodiscard]] QFuture<Result<QList<OpenSubtitlesResult>>> search(const OpenSubtitlesQuery &query,
                                                                     const QStringList &languages);
    // POST /download (counts against the daily downloads), then the file from the returned link.
    [[nodiscard]] QFuture<Result<OpenSubtitlesDownload>> download(qint64 fileId);

private:
    struct Session
    {
        QUrl base;
        QString apiKey;
        QString token;
    };

    [[nodiscard]] static HttpRequest requestFor(const Session &session, const QString &path);
    [[nodiscard]] QFuture<Result<OpenSubtitlesAccount>> finishLogin(const Session &session, quint64 number,
                                                                    OpenSubtitlesAccount account);
    [[nodiscard]] QFuture<Result<OpenSubtitlesDownload>> fetchFile(const QUrl &link, OpenSubtitlesDownload download);
    [[nodiscard]] bool isAllowedLink(const QUrl &link) const;

    HttpClient &m_http;
    QUrl m_apiBase;
    RateLimiter *m_limiter; // child
    Session m_session;
    quint64 m_loginNumber = 0;
};
