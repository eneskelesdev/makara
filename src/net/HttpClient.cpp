// SPDX-License-Identifier: GPL-3.0-or-later
#include "HttpClient.h"

#include "AppInfo.h"
#include "NetLog.h"
#include "RateLimiter.h"
#include "Redact.h"

#include <QJsonParseError>
#include <QLocale>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPromise>
#include <QTimeZone>
#include <QTimer>
#include <QUrlQuery>

#include <algorithm>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

struct HttpClient::Call
{
    HttpRequest request;
    RateLimiter *limiter = nullptr;
    QPromise<Result> promise;
    int attempts = 0;
    QString loggedUrl; // redacted, with the method: "GET https://..."
};

namespace {

QString networkErrorName(QNetworkReply::NetworkError error)
{
    return QString::fromLatin1(QMetaEnum::fromType<QNetworkReply::NetworkError>().valueToKey(error));
}

ErrorCode classifyNetworkError(QNetworkReply::NetworkError error)
{
    switch (error) {
    case QNetworkReply::TimeoutError:
    case QNetworkReply::OperationCanceledError: // what setTransferTimeout() reports; this client never aborts itself
        return ErrorCode::Timeout;
    case QNetworkReply::ConnectionRefusedError:
    case QNetworkReply::RemoteHostClosedError:
    case QNetworkReply::HostNotFoundError:
    case QNetworkReply::SslHandshakeFailedError:
    case QNetworkReply::TemporaryNetworkFailureError:
    case QNetworkReply::NetworkSessionFailedError:
    case QNetworkReply::BackgroundRequestNotAllowedError:
    case QNetworkReply::UnknownNetworkError:
    case QNetworkReply::ProxyConnectionRefusedError:
    case QNetworkReply::ProxyConnectionClosedError:
    case QNetworkReply::ProxyNotFoundError:
    case QNetworkReply::ProxyTimeoutError:
    case QNetworkReply::ProxyAuthenticationRequiredError:
    case QNetworkReply::UnknownProxyError:
        return ErrorCode::Offline;
    default:
        return ErrorCode::ServerError;
    }
}

// HTTP-date (RFC 9110 IMF-fixdate, e.g. "Thu, 10 Dec 2026 12:00:07 GMT"); invalid QDateTime if it is not one.
QDateTime httpDate(const QByteArray &value)
{
    const QString text = QString::fromLatin1(value).trimmed();
    QDateTime at = QDateTime::fromString(text, Qt::RFC2822Date);
    if (!at.isValid() && text.endsWith(u" GMT"_s)) {
        at = QLocale::c().toDateTime(text.chopped(4), u"ddd, dd MMM yyyy HH:mm:ss"_s);
        at.setTimeZone(QTimeZone::UTC);
    }
    return at;
}

} // namespace

HttpClient::HttpClient(QNetworkAccessManager &network, Options options, QObject *parent)
    : QObject(parent)
    , m_network(network)
    , m_options(std::move(options))
{
    if (m_options.userAgent.isEmpty()) {
        m_options.userAgent = defaultUserAgent();
    }
    m_options.maxRetries = std::max(0, m_options.maxRetries);
}

HttpClient::~HttpClient() = default;

QByteArray HttpClient::defaultUserAgent()
{
    return QByteArrayLiteral("Makara/") + QByteArray(AppInfo::kVersion.data(), AppInfo::kVersion.size()) +
           QByteArrayLiteral(" (Linux; +GPL-3.0)");
}

ErrorCode HttpClient::classifyStatus(int status)
{
    switch (status) {
    case 401:
    case 403:
        return ErrorCode::Unauthorized;
    case 404:
        return ErrorCode::NotFound;
    case 429:
        return ErrorCode::RateLimited;
    default:
        return ErrorCode::ServerError;
    }
}

std::chrono::milliseconds HttpClient::retryDelay(const QByteArray &retryAfter, int retry, const Options &options,
                                                 const QDateTime &now)
{
    // Inputs are clamped before any multiplication (a huge Retry-After must not overflow): no wait exceeds
    // maxRetryDelay, and with retryAfterUnit >= 1 ms a clamped value still scales to at least that cap.
    const qint64 capMs = std::max<qint64>(0, options.maxRetryDelay.count());
    const auto scale = [&options, capMs](qint64 secondsTimes1000) {
        return std::chrono::milliseconds(std::min(secondsTimes1000, capMs * 1000) * options.retryAfterUnit.count() /
                                         1000);
    };
    std::chrono::milliseconds delay{-1};
    const QByteArray value = retryAfter.trimmed();
    if (!value.isEmpty()) {
        bool ok = false;
        const qint64 seconds = value.toLongLong(&ok);
        if (ok && seconds >= 0) {
            delay = scale(std::min(seconds, capMs) * 1000);
        } else {
            const QDateTime at = httpDate(value);
            if (at.isValid()) {
                delay = scale(std::max<qint64>(0, now.msecsTo(at)));
            }
        }
    }
    if (delay < 0ms) {
        const int exponent = std::clamp(retry - 1, 0, 16);
        delay = options.backoffBase * (qint64{1} << exponent);
    }
    return std::clamp(delay, 0ms, options.maxRetryDelay);
}

QFuture<HttpClient::Result> HttpClient::get(HttpRequest request, RateLimiter *limiter)
{
    request.jsonBody.reset();
    return send(std::move(request), limiter);
}

QFuture<HttpClient::Result> HttpClient::send(HttpRequest request, RateLimiter *limiter)
{
    auto call = std::make_shared<Call>();
    call->request = std::move(request);
    call->limiter = limiter;

    // Secrets carried by the request itself.
    const QUrlQuery query(call->request.url);
    const QString apiKey = query.queryItemValue(QStringLiteral("api_key"), QUrl::FullyDecoded);
    if (!apiKey.isEmpty()) {
        call->request.secrets.append(apiKey);
    }
    for (const auto &[name, value] : std::as_const(call->request.headers)) {
        if (name.compare("Authorization", Qt::CaseInsensitive) == 0) {
            const QString text = QString::fromLatin1(value);
            call->request.secrets.append(text);
            if (const qsizetype space = text.indexOf(u' '); space > 0) {
                call->request.secrets.append(text.mid(space + 1)); // the token without "Bearer "
            }
        }
    }
    call->loggedUrl = (call->request.jsonBody ? u"POST "_s : u"GET "_s) +
                      scrubSecrets(redactUrl(call->request.url), call->request.secrets);

    call->promise.start();
    QFuture<Result> future = call->promise.future();
    start(call);
    return future;
}

QFuture<HttpClient::JsonResult> HttpClient::getJson(HttpRequest request, RateLimiter *limiter)
{
    const QString logged = redactUrl(request.url);
    const QStringList secrets = request.secrets;
    return get(std::move(request), limiter).then(this, [logged, secrets](const Result &result) -> JsonResult {
        if (!result) {
            return std::unexpected(result.error());
        }
        QJsonParseError parseError;
        QJsonDocument document = QJsonDocument::fromJson(result->body, &parseError);
        if (parseError.error != QJsonParseError::NoError || document.isNull()) {
            Error error{.code = ErrorCode::ParseError,
                        .detail = scrubSecrets(QStringLiteral("GET %1: invalid JSON (%2 at offset %3)")
                                                   .arg(logged, parseError.errorString())
                                                   .arg(parseError.offset),
                                               secrets)};
            qCWarning(lcNet).noquote() << error.detail;
            return std::unexpected(std::move(error));
        }
        return document;
    });
}

void HttpClient::start(const std::shared_ptr<Call> &call)
{
    if (call->limiter) {
        call->limiter->acquire(this, [this, call] { send(call); });
    } else {
        send(call);
    }
}

void HttpClient::send(const std::shared_ptr<Call> &call)
{
    if (call->promise.isCanceled()) {
        call->promise.finish();
        return;
    }
    ++call->attempts;
    QNetworkRequest request(call->request.url);
    request.setHeader(QNetworkRequest::UserAgentHeader, m_options.userAgent);
    for (const auto &[name, value] : std::as_const(call->request.headers)) {
        request.setRawHeader(name, value);
    }
    request.setTransferTimeout(static_cast<int>(m_options.timeout.count()));
    // Redirects are never followed: a Location elsewhere would carry the Authorization header (or the request
    // itself) to a server other than the configured one. A 3xx answer fails as ServerError (see onFinished()).
    const bool sameOrigin = call->request.redirects == HttpRedirects::SameOrigin && !call->request.jsonBody;
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, sameOrigin
                                                                       ? QNetworkRequest::SameOriginRedirectPolicy
                                                                       : QNetworkRequest::ManualRedirectPolicy);
    qCDebug(lcNet).noquote() << call->loggedUrl << "attempt" << call->attempts;

    QNetworkReply *reply = nullptr;
    if (call->request.jsonBody) {
        request.setHeader(QNetworkRequest::ContentTypeHeader, QByteArrayLiteral("application/json"));
        reply = m_network.post(request, *call->request.jsonBody);
    } else {
        reply = m_network.get(request);
    }
    reply->setParent(this); // destroyed (and aborted) with the client at the latest
    connect(reply, &QNetworkReply::finished, this, [this, call, reply] {
        reply->deleteLater();
        onFinished(call, reply);
    });
}

void HttpClient::onFinished(const std::shared_ptr<Call> &call, QNetworkReply *reply)
{
    const QVariant statusAttribute = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute);
    const int status = statusAttribute.isValid() ? statusAttribute.toInt() : 0;

    if (status >= 200 && status < 300 && reply->error() == QNetworkReply::NoError) {
        qCDebug(lcNet).noquote() << call->loggedUrl << "->" << status;
        call->promise.addResult(HttpResponse{.status = status, .body = reply->readAll(), .attempts = call->attempts});
        call->promise.finish();
        return;
    }

    if (status == 429 && call->attempts <= m_options.maxRetries) {
        const int retry = call->attempts;
        const auto delay =
            retryDelay(reply->rawHeader("Retry-After"), retry, m_options, QDateTime::currentDateTimeUtc());
        qCInfo(lcNet).noquote() << call->loggedUrl << "-> 429, retry" << retry << "of" << m_options.maxRetries << "in"
                                << delay.count() << "ms";
        QTimer::singleShot(delay, this, [this, call] { start(call); });
        return;
    }

    // A status line arrived but the body did not (timeout, dropped connection while reading a 2xx answer): that is a
    // network failure, not a server answer.
    if (status > 0 && !(status >= 200 && status < 300)) {
        const bool redirect = status >= 300 && status < 400;
        if (call->request.errorStatusIsResponse && !redirect && status != 429) {
            qCInfo(lcNet).noquote() << call->loggedUrl << "->" << status;
            call->promise.addResult(
                HttpResponse{.status = status, .body = reply->readAll(), .attempts = call->attempts});
            call->promise.finish();
            return;
        }
        fail(call, Error{.code = classifyStatus(status),
                         .detail = QStringLiteral("%1 -> HTTP %2%3")
                                       .arg(call->loggedUrl)
                                       .arg(status)
                                       .arg(redirect ? u" (redirect not followed)"_s : QString())});
        return;
    }

    const QNetworkReply::NetworkError networkError = reply->error();
    fail(call,
         Error{.code = classifyNetworkError(networkError),
               .detail = scrubSecrets(QStringLiteral("%1 -> %2: %3")
                                          .arg(call->loggedUrl, networkErrorName(networkError), reply->errorString()),
                                      call->request.secrets)});
}

void HttpClient::fail(const std::shared_ptr<Call> &call, Error error)
{
    if (error.code == ErrorCode::NotFound) {
        qCInfo(lcNet).noquote() << error.detail;
    } else {
        qCWarning(lcNet).noquote() << errorCodeName(error.code).data() << error.detail;
    }
    call->promise.addResult(std::unexpected(std::move(error)));
    call->promise.finish();
}
