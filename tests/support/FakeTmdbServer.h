// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QElapsedTimer>
#include <QHostAddress>
#include <QHttpServer>
#include <QList>
#include <QObject>
#include <QString>
#include <QUrl>
#include <QUrlQuery>

#include <chrono>
#include <memory>
#include <optional>

class QHttpServerRequest;
class QHttpServerResponder;

// Fake TMDB API v3 + image server on QHttpServer (ADR-004, T-013). Used by the network tests and by the
// `fake_services` demo executable. Not linked into the application.
//
// - API under /tmdb/3/...: answers from tests/fixtures/tmdb/routes.json (path + query items -> fixture file; the
//   `query` text is compared case and punctuation insensitively, other request items are ignored, the route with the
//   most matching items wins; a request without `language` is answered in en-US, as TMDB does). Unknown searches answer
//   an empty result page, other unknown paths TMDB's 404 body. Every API request needs a key (api_key query item or
//   Authorization: Bearer), else 401.
// - Images under /tmdb-img/<size>/<file>: small solid-colour PNG fixtures (images/{poster,backdrop,still}.png chosen
//   by the file name), whatever the extension of the requested name. No key needed.
// - Modes (setMode()) script failures of the API: InvalidKey (401 for every API request), RateLimitOnce/Twice (the
//   first 1/2 API requests after setMode() answer 429 with Retry-After, then Normal), ServerError (500), Slow (each
//   API answer is delayed by slowDelay(), longer than the client timeout in tests), Empty (every search answers no
//   results; details still served).
// - Every request is recorded (requests()) with its arrival time, for header, rate and retry checks.
class FakeTmdbServer : public QObject
{
    Q_OBJECT

public:
    enum class Mode { Normal, InvalidKey, RateLimitOnce, RateLimitTwice, ServerError, Slow, Empty };
    Q_ENUM(Mode)

    struct RecordedRequest
    {
        QString path; // full path, e.g. "/tmdb/3/search/movie"
        QUrlQuery query;
        QByteArray userAgent;
        QByteArray authorization;
        qint64 receivedMs = 0; // since the server object was created
        int status = 0;        // status code answered (0 while a Slow answer is pending)
    };

    // `fixturesDir`: directory with routes.json, the JSON fixtures and images/ (default: the source tree's
    // tests/fixtures/tmdb).
    explicit FakeTmdbServer(QString fixturesDir = defaultFixturesDir(), QObject *parent = nullptr);
    ~FakeTmdbServer() override;

    FakeTmdbServer(const FakeTmdbServer &) = delete;
    FakeTmdbServer &operator=(const FakeTmdbServer &) = delete;
    FakeTmdbServer(FakeTmdbServer &&) = delete;
    FakeTmdbServer &operator=(FakeTmdbServer &&) = delete;

    // Loads routes.json and listens; port 0 picks a free port. False (with a warning) on failure.
    bool listen(quint16 port = 0, const QHostAddress &address = QHostAddress::LocalHost);
    [[nodiscard]] quint16 port() const { return m_port; }
    [[nodiscard]] QUrl rootUrl() const;      // http://127.0.0.1:<port>/
    [[nodiscard]] QUrl apiBaseUrl() const;   // http://127.0.0.1:<port>/tmdb/3
    [[nodiscard]] QUrl imageBaseUrl() const; // http://127.0.0.1:<port>/tmdb-img/

    void setMode(Mode mode); // also restarts the RateLimitOnce/Twice count
    [[nodiscard]] Mode mode() const { return m_mode; }
    // The next `count` API requests answer 429 (what RateLimitOnce/Twice set to 1/2), whatever the mode.
    void setRateLimitedRequests(int count) { m_rateLimitRemaining = count; }
    // Retry-After header value sent with 429 (seconds); nullopt: no header (client backs off exponentially).
    void setRetryAfter(std::optional<int> seconds) { m_retryAfter = seconds; }
    void setSlowDelay(std::chrono::milliseconds delay) { m_slowDelay = delay; }
    [[nodiscard]] std::chrono::milliseconds slowDelay() const { return m_slowDelay; }
    // If set, only this key (api_key or Bearer token) is accepted; others get 401.
    void setExpectedKey(const QString &key) { m_expectedKey = key; }

    [[nodiscard]] QList<RecordedRequest> requests() const { return m_requests; }
    [[nodiscard]] qsizetype requestCount() const { return m_requests.size(); }
    // Requests whose path ends with `pathSuffix` (e.g. "/search/movie").
    [[nodiscard]] qsizetype requestCount(const QString &pathSuffix) const;
    void clearRequests() { m_requests.clear(); }
    [[nodiscard]] qint64 elapsedMs() const { return m_clock.elapsed(); }

    [[nodiscard]] static QString defaultFixturesDir();
    // The text form both sides of a `query` comparison are reduced to ("2001: A Space Odyssey" -> "2001 a space
    // odyssey").
    [[nodiscard]] static QString normalizeQueryText(const QString &text);

private:
    struct Route
    {
        QString path;
        QList<std::pair<QString, QString>> query;
        QString file;
    };

    void handle(const QHttpServerRequest &request, QHttpServerResponder &responder);
    void handleApi(const QString &apiPath, const QHttpServerRequest &request, QHttpServerResponder &responder,
                   qsizetype recordIndex);
    void handleImage(const QString &imagePath, QHttpServerResponder &responder, qsizetype recordIndex);
    void respond(QHttpServerResponder &responder, qsizetype recordIndex, int status, const QByteArray &body,
                 const QByteArray &contentType = "application/json;charset=utf-8",
                 std::optional<int> retryAfter = std::nullopt);
    [[nodiscard]] const Route *findRoute(const QString &apiPath, const QUrlQuery &query) const;
    [[nodiscard]] bool loadRoutes();

    QString m_fixturesDir;
    QHttpServer m_server;
    quint16 m_port = 0;
    QList<Route> m_routes;
    Mode m_mode = Mode::Normal;
    int m_rateLimitRemaining = 0;
    std::optional<int> m_retryAfter = 1;
    std::chrono::milliseconds m_slowDelay{2'000};
    QString m_expectedKey;
    QList<RecordedRequest> m_requests;
    QElapsedTimer m_clock;
    // Slow answers waiting for their timer; released before m_server in the destructor (a responder must not outlive
    // the server's sockets).
    QList<std::shared_ptr<QHttpServerResponder>> m_pending;
};
