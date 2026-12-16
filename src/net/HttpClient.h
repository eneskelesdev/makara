// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "Error.h"

#include <QByteArray>
#include <QDateTime>
#include <QFuture>
#include <QJsonDocument>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>

#include <chrono>
#include <expected>
#include <memory>
#include <optional>
#include <utility>

class QNetworkAccessManager;
class QNetworkReply;
class RateLimiter;

// Which redirects (3xx) a request follows.
enum class HttpRedirects {
    Never,      // a 3xx answer is a ServerError
    SameOrigin, // only to the same scheme, host and port: no header reaches another server
};

struct HttpRequest
{
    QUrl url;
    QList<std::pair<QByteArray, QByteArray>> headers; // raw headers besides User-Agent (e.g. Authorization)
    // Values that must never reach a log line or Error::detail (redactSecret() is shown instead). The value of an
    // `api_key` query item and of an Authorization header are added automatically.
    QStringList secrets;
    // Set: POST with this body (as application/json); else GET.
    std::optional<QByteArray> jsonBody = std::nullopt;
    HttpRedirects redirects = HttpRedirects::Never; // GET only
    // true: an answer with an error status is a HttpResponse too, for services that explain the error in the body.
    // Still an Error: 429 after every retry, a redirect that is not followed, and no answer at all.
    bool errorStatusIsResponse = false;
};

struct HttpResponse
{
    int status = 0; // HTTP status code (2xx, or any other one with HttpRequest::errorStatusIsResponse)
    QByteArray body;
    int attempts = 1; // 1 + the number of 429 retries it took
};

// Thin QNetworkAccessManager wrapper of the network layer (ADR-004). GET, and POST of JSON (OpenSubtitles).
//
// - Every request carries `User-Agent: Makara/<version> (Linux; +GPL-3.0)` (no personal data; a User-Agent in
//   HttpRequest::headers replaces it) and a transfer timeout
//   (Options::timeout, 10 s by default).
// - Failures are classified (ErrorCode): Offline (no connection), Timeout, Unauthorized (401/403), NotFound (404),
//   RateLimited (429 after every retry), ServerError (5xx / other non-2xx), ParseError (getJson: not JSON).
// - Redirects to another server are never followed (no request, and no Authorization header, reaches it): such a 3xx
//   answer is a ServerError. Redirects within the same server only with HttpRequest::redirects.
// - HTTP 429: waits for Retry-After (seconds or HTTP date; capped by Options::maxRetryDelay), or without that header
//   backs off exponentially (backoffBase * 1, 2, 4, 8, 16), and retries at most Options::maxRetries times. The caller
//   sees only the final result.
// - An optional RateLimiter paces every attempt (retries included).
// - Logs go to makara.net (debug: every request; info: retries; warning: failures). URLs are logged with redactUrl()
//   and every text that may echo a secret goes through scrubSecrets(): no full key in any log or Error::detail.
//
// Asynchronous: results are delivered through QFuture, finished on the main thread's event loop. Pending requests are
// cancelled (their futures report isCanceled()) when the client is destroyed. Main thread only.
class HttpClient : public QObject
{
    Q_OBJECT

public:
    struct Options
    {
        std::chrono::milliseconds timeout{10'000};
        int maxRetries = 5;                              // 429 retries after the first attempt
        std::chrono::milliseconds backoffBase{1'000};    // first wait without Retry-After (then x2 each retry)
        std::chrono::milliseconds retryAfterUnit{1'000}; // length of one Retry-After second (tests shorten it)
        std::chrono::milliseconds maxRetryDelay{60'000}; // upper bound of any single wait
        QByteArray userAgent;                            // empty: defaultUserAgent()
    };

    using Result = std::expected<HttpResponse, Error>;
    using JsonResult = std::expected<QJsonDocument, Error>;

    HttpClient(QNetworkAccessManager &network, Options options, QObject *parent = nullptr);
    ~HttpClient() override;

    HttpClient(const HttpClient &) = delete;
    HttpClient &operator=(const HttpClient &) = delete;
    HttpClient(HttpClient &&) = delete;
    HttpClient &operator=(HttpClient &&) = delete;

    // Sends the request (POST if it has a jsonBody).
    [[nodiscard]] QFuture<Result> send(HttpRequest request, RateLimiter *limiter = nullptr);
    [[nodiscard]] QFuture<Result> get(HttpRequest request, RateLimiter *limiter = nullptr);
    // get() + JSON decoding; a body that is not a JSON object or array is ParseError.
    [[nodiscard]] QFuture<JsonResult> getJson(HttpRequest request, RateLimiter *limiter = nullptr);

    [[nodiscard]] const Options &options() const { return m_options; }

    // "Makara/<version> (Linux; +GPL-3.0)".
    [[nodiscard]] static QByteArray defaultUserAgent();
    // ErrorCode of a non-2xx HTTP status (401/403 Unauthorized, 404 NotFound, 429 RateLimited, else ServerError).
    [[nodiscard]] static ErrorCode classifyStatus(int status);
    // Wait before 429 retry number `retry` (1-based): Retry-After if usable, else backoffBase * 2^(retry-1); capped.
    // `now` is used for an HTTP-date Retry-After.
    [[nodiscard]] static std::chrono::milliseconds retryDelay(const QByteArray &retryAfter, int retry,
                                                              const Options &options, const QDateTime &now);

private:
    struct Call;

    void start(const std::shared_ptr<Call> &call);
    void send(const std::shared_ptr<Call> &call);
    void onFinished(const std::shared_ptr<Call> &call, QNetworkReply *reply);
    void fail(const std::shared_ptr<Call> &call, Error error);

    QNetworkAccessManager &m_network;
    Options m_options;
};
