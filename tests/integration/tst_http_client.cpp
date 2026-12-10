// SPDX-License-Identifier: GPL-3.0-or-later
// T-013: HttpClient against the fake TMDB server: User-Agent, timeout, error classification (Offline, Timeout,
// Unauthorized, NotFound, RateLimited, ServerError, ParseError), 429 retries (Retry-After and exponential backoff),
// secret masking in logs and error details, redirects not followed.
#include "FakeTmdbServer.h"
#include "FutureWait.h"
#include "LogCapture.h"
#include "ScriptedHttpServer.h"
#include "net/HttpClient.h"
#include "net/RateLimiter.h"

#include <QLoggingCategory>
#include <QNetworkAccessManager>
#include <QTcpServer>
#include <QtTest>

#include <memory>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {

HttpRequest requestFor(const QUrl &url)
{
    return HttpRequest{.url = url, .headers = {}, .secrets = {}};
}

constexpr auto kKey = "test-key-0000";

// Short waits so the retry tests stay fast; everything else as in production.
HttpClient::Options fastOptions()
{
    HttpClient::Options options;
    options.timeout = 3s;
    options.backoffBase = 20ms;
    options.retryAfterUnit = 40ms;
    return options;
}

// A port nothing listens on (connection refused -> Offline).
quint16 closedPort()
{
    QTcpServer probe;
    if (!probe.listen(QHostAddress::LocalHost, 0)) {
        return 1;
    }
    const quint16 port = probe.serverPort();
    probe.close();
    return port;
}

} // namespace

class TestHttpClient : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<FakeTmdbServer> m_server;
    std::unique_ptr<QNetworkAccessManager> m_network;
    std::unique_ptr<HttpClient> m_http;

    QUrl api(const QString &path, bool withKey = true) const
    {
        QUrl url(m_server->apiBaseUrl().toString() + path);
        if (withKey) {
            url.setQuery(u"api_key=%1"_s.arg(QLatin1StringView(kKey)));
        }
        return url;
    }

    HttpClient::Result get(const QUrl &url, HttpClient *client = nullptr)
    {
        const auto result = awaitResult((client ? client : m_http.get())->get(requestFor(url)));
        if (!result) {
            qWarning("request did not finish");
            return std::unexpected(Error{.code = ErrorCode::Unknown, .detail = u"no result"_s});
        }
        return *result;
    }

private slots:
    void init()
    {
        m_server = std::make_unique<FakeTmdbServer>();
        QVERIFY(m_server->listen());
        m_network = std::make_unique<QNetworkAccessManager>();
        m_http = std::make_unique<HttpClient>(*m_network, fastOptions());
    }

    void cleanup()
    {
        m_http.reset();
        m_network.reset();
        m_server.reset();
    }

    void defaultOptions()
    {
        const HttpClient::Options defaults;
        QCOMPARE(defaults.timeout, 10s);
        QCOMPARE(defaults.maxRetries, 5);
        QCOMPARE(defaults.backoffBase, 1s);
        QCOMPARE(defaults.retryAfterUnit, 1s);
        QNetworkAccessManager network;
        const HttpClient client(network, HttpClient::Options{});
        QCOMPARE(client.options().timeout, 10s);
        QCOMPARE(client.options().userAgent, HttpClient::defaultUserAgent());
    }

    void userAgentHasNoPersonalData()
    {
        const QByteArray agent = HttpClient::defaultUserAgent();
        QVERIFY2(QRegularExpression(u"^Makara/\\d+\\.\\d+\\.\\d+ \\(Linux; \\+GPL-3\\.0\\)$"_s)
                     .match(QString::fromLatin1(agent))
                     .hasMatch(),
                 agent.constData());
        const QByteArray user = qgetenv("USER");
        if (!user.isEmpty()) {
            QVERIFY(!agent.contains(user));
        }

        const auto result = get(api(u"/authentication"_s));
        QVERIFY(result);
        QCOMPARE(m_server->requests().size(), 1);
        QCOMPARE(m_server->requests().first().userAgent, agent);
    }

    void successReturnsBody()
    {
        const auto result = get(api(u"/authentication"_s));
        QVERIFY2(result, qPrintable(result ? QString() : result.error().detail));
        QCOMPARE(result->status, 200);
        QCOMPARE(result->attempts, 1);
        QVERIFY(result->body.contains("\"success\""));
    }

    void getJsonDecodes()
    {
        const auto result = awaitResult(m_http->getJson(requestFor(api(u"/genre/movie/list"_s))));
        QVERIFY(result);
        QVERIFY(result->has_value());
        QVERIFY((*result)->object().value(u"genres"_s).isArray());
    }

    void classifiesOffline()
    {
        const QUrl url(u"http://127.0.0.1:%1/tmdb/3/authentication"_s.arg(closedPort()));
        const auto result = get(url);
        QVERIFY(!result);
        QCOMPARE(result.error().code, ErrorCode::Offline);
    }

    void classifiesTimeout()
    {
        HttpClient::Options options = fastOptions();
        options.timeout = 200ms;
        HttpClient client(*m_network, options);
        m_server->setMode(FakeTmdbServer::Mode::Slow);
        m_server->setSlowDelay(1500ms);
        QElapsedTimer clock;
        clock.start();
        const auto result = get(api(u"/authentication"_s), &client);
        QVERIFY(!result);
        QCOMPARE(result.error().code, ErrorCode::Timeout);
        QVERIFY2(clock.elapsed() < 1400, "the client must give up before the slow answer arrives");
    }

    void classifiesUnauthorized()
    {
        m_server->setMode(FakeTmdbServer::Mode::InvalidKey);
        const auto result = get(api(u"/authentication"_s));
        QVERIFY(!result);
        QCOMPARE(result.error().code, ErrorCode::Unauthorized);
        // No key at all is the same for TMDB.
        m_server->setMode(FakeTmdbServer::Mode::Normal);
        const auto noKey = get(api(u"/authentication"_s, false));
        QVERIFY(!noKey);
        QCOMPARE(noKey.error().code, ErrorCode::Unauthorized);
    }

    void classifiesNotFound()
    {
        const auto result = get(api(u"/movie/999999999"_s));
        QVERIFY(!result);
        QCOMPARE(result.error().code, ErrorCode::NotFound);
    }

    void classifiesServerError()
    {
        m_server->setMode(FakeTmdbServer::Mode::ServerError);
        const auto result = get(api(u"/authentication"_s));
        QVERIFY(!result);
        QCOMPARE(result.error().code, ErrorCode::ServerError);
        QCOMPARE(m_server->requestCount(), 1); // 5xx is not retried
    }

    void classifiesParseError()
    {
        // An image is not JSON.
        const QUrl url(m_server->imageBaseUrl().toString() + u"w500/inception_poster_tr.jpg"_s);
        const auto plain = get(url);
        QVERIFY(plain);
        QVERIFY(plain->body.startsWith("\x89PNG"));
        const auto result = awaitResult(m_http->getJson(requestFor(url)));
        QVERIFY(result);
        QVERIFY(!result->has_value());
        QCOMPARE(result->error().code, ErrorCode::ParseError);
    }

    void classifiesRateLimitedAfterAllRetries()
    {
        m_server->setRateLimitedRequests(100);
        m_server->setRetryAfter(std::nullopt);
        const auto result = get(api(u"/authentication"_s));
        QVERIFY(!result);
        QCOMPARE(result.error().code, ErrorCode::RateLimited);
        QCOMPARE(m_server->requestCount(), 6); // first attempt + 5 retries
    }

    void classifyStatus()
    {
        QCOMPARE(HttpClient::classifyStatus(401), ErrorCode::Unauthorized);
        QCOMPARE(HttpClient::classifyStatus(403), ErrorCode::Unauthorized);
        QCOMPARE(HttpClient::classifyStatus(404), ErrorCode::NotFound);
        QCOMPARE(HttpClient::classifyStatus(429), ErrorCode::RateLimited);
        QCOMPARE(HttpClient::classifyStatus(500), ErrorCode::ServerError);
        QCOMPARE(HttpClient::classifyStatus(503), ErrorCode::ServerError);
        QCOMPARE(HttpClient::classifyStatus(422), ErrorCode::ServerError);
    }

    void retriesTwice429WithRetryAfter()
    {
        m_server->setMode(FakeTmdbServer::Mode::RateLimitTwice);
        m_server->setRetryAfter(1); // 1 "second" = retryAfterUnit (40 ms) here
        const auto result = get(api(u"/authentication"_s));
        QVERIFY2(result, qPrintable(result ? QString() : result.error().detail));
        QCOMPARE(result->status, 200);
        QCOMPARE(result->attempts, 3);
        const auto requests = m_server->requests();
        QCOMPARE(requests.size(), 3);
        QCOMPARE(requests[0].status, 429);
        QCOMPARE(requests[1].status, 429);
        QCOMPARE(requests[2].status, 200);
        QVERIFY(requests[1].receivedMs - requests[0].receivedMs >= 38);
        QVERIFY(requests[2].receivedMs - requests[1].receivedMs >= 38);
    }

    void retriesOnce429()
    {
        m_server->setMode(FakeTmdbServer::Mode::RateLimitOnce);
        const auto result = get(api(u"/authentication"_s));
        QVERIFY(result);
        QCOMPARE(result->attempts, 2);
    }

    void exponentialBackoffWithoutRetryAfter()
    {
        m_server->setRateLimitedRequests(3);
        m_server->setRetryAfter(std::nullopt);
        const auto result = get(api(u"/authentication"_s));
        QVERIFY(result);
        QCOMPARE(result->attempts, 4);
        const auto requests = m_server->requests();
        QCOMPARE(requests.size(), 4);
        // backoffBase 20 ms: waits of 20, 40, 80 ms (1-2-4-...).
        QVERIFY(requests[1].receivedMs - requests[0].receivedMs >= 19);
        QVERIFY(requests[2].receivedMs - requests[1].receivedMs >= 39);
        QVERIFY(requests[3].receivedMs - requests[2].receivedMs >= 79);
    }

    void retryDelayRules()
    {
        const HttpClient::Options production;
        const QDateTime now = QDateTime::fromString(u"2026-12-10T12:00:00Z"_s, Qt::ISODate);
        // Without Retry-After: 1-2-4-8-16 s.
        QCOMPARE(HttpClient::retryDelay({}, 1, production, now), 1s);
        QCOMPARE(HttpClient::retryDelay({}, 2, production, now), 2s);
        QCOMPARE(HttpClient::retryDelay({}, 3, production, now), 4s);
        QCOMPARE(HttpClient::retryDelay({}, 4, production, now), 8s);
        QCOMPARE(HttpClient::retryDelay({}, 5, production, now), 16s);
        QCOMPARE(HttpClient::retryDelay("garbage", 2, production, now), 2s);
        // Retry-After in seconds, or as an HTTP date.
        QCOMPARE(HttpClient::retryDelay("3", 1, production, now), 3s);
        QCOMPARE(HttpClient::retryDelay(" 0 ", 4, production, now), 0s);
        QCOMPARE(HttpClient::retryDelay("Thu, 10 Dec 2026 12:00:07 GMT", 1, production, now), 7s);
        QCOMPARE(HttpClient::retryDelay("Thu, 10 Dec 2026 11:00:00 GMT", 1, production, now), 0s); // in the past
        // Capped by maxRetryDelay.
        QCOMPARE(HttpClient::retryDelay("3600", 1, production, now), 60s);
        // Scaled by retryAfterUnit (tests).
        QCOMPARE(HttpClient::retryDelay("2", 1, fastOptions(), now), 80ms);
        // Huge values are clamped before scaling (no signed overflow): still the cap.
        QCOMPARE(HttpClient::retryDelay("9223372036854775807", 1, production, now), 60s);
        QCOMPARE(HttpClient::retryDelay("10000000000000", 1, production, now), 60s);
        QCOMPARE(HttpClient::retryDelay("Fri, 31 Dec 9999 23:59:59 GMT", 1, production, now), 60s);
        QCOMPARE(HttpClient::retryDelay("9223372036854775807", 1, fastOptions(), now), 60s);
    }

    // A redirect is never followed: the other server gets no request (and so no Authorization header).
    void redirectIsNotFollowed()
    {
        ScriptedHttpServer origin;
        ScriptedHttpServer other;
        QVERIFY(origin.listen());
        QVERIFY(other.listen());
        const QByteArray location = other.base() + "/elsewhere";
        origin.setHandler([location](const auto &, int) {
            return ScriptedHttpServer::Response{.action = ScriptedHttpServer::Response::Action::Respond,
                                                .status = 302,
                                                .headers = {{"Location", location}},
                                                .body = {}};
        });
        HttpRequest request = requestFor(QUrl(QString::fromLatin1(origin.base() + "/x")));
        request.headers.append(std::pair<QByteArray, QByteArray>("Authorization", "Bearer eyJ-test-token"));
        const auto result = awaitResult(m_http->get(request));
        QVERIFY(result);
        QVERIFY(!*result);
        QCOMPARE(result->error().code, ErrorCode::ServerError);
        QVERIFY2(result->error().detail.contains(u"redirect not followed"_s), qPrintable(result->error().detail));
        QCOMPARE(origin.requestCount(), 1);
        QTest::qWait(50);
        QCOMPARE(other.requestCount(), 0);
    }

    void rateLimiterPacesRequests()
    {
        RateLimiter limiter(2, 300ms);
        QList<QFuture<HttpClient::Result>> futures;
        for (int i = 0; i < 5; ++i) {
            futures.append(m_http->get(requestFor(api(u"/authentication"_s)), &limiter));
        }
        for (const auto &future : futures) {
            QVERIFY(waitForFuture(future));
            QVERIFY(future.result());
        }
        const auto requests = m_server->requests();
        QCOMPARE(requests.size(), 5);
        // Requests 3 and 5 had to wait for a window each.
        QVERIFY(requests[4].receivedMs - requests[0].receivedMs >= 2 * 300 - 5);
    }

    void secretsNeverLoggedOrInErrors()
    {
        QLoggingCategory::setFilterRules(u"makara.net.debug=true"_s);
        LogCapture capture;
        const QString key = QLatin1StringView(kKey);

        // Success, 404, 429 retries, offline (errorString() echoes the URL).
        QVERIFY(get(api(u"/authentication"_s)));
        const auto notFound = get(api(u"/movie/1"_s));
        m_server->setMode(FakeTmdbServer::Mode::RateLimitOnce);
        QVERIFY(get(api(u"/authentication"_s)));
        QUrl offline(u"http://127.0.0.1:%1/tmdb/3/authentication"_s.arg(closedPort()));
        offline.setQuery(u"api_key=%1"_s.arg(key));
        const auto offlineResult = get(offline);
        // A bearer token in a header.
        const QString token = u"eyJhbGciOiJIUzI1NiJ9.secret-token-payload.sig7890"_s;
        HttpRequest bearer{.url = api(u"/movie/2"_s, false),
                           .headers = {{"Authorization", "Bearer " + token.toUtf8()}},
                           .secrets = {}};
        const auto bearerResult = awaitResult(m_http->get(bearer));
        QLoggingCategory::setFilterRules(QString());

        QVERIFY(!notFound);
        QVERIFY(!offlineResult);
        QVERIFY(bearerResult && !bearerResult->has_value());
        for (const QString &detail :
             {notFound.error().detail, offlineResult.error().detail, bearerResult->error().detail}) {
            QVERIFY2(!detail.contains(key), qPrintable(detail));
            QVERIFY2(!detail.contains(token), qPrintable(detail));
        }
        QVERIFY(capture.size() > 0);
        for (const auto &message : capture.messages()) {
            QVERIFY2(!message.text.contains(key), qPrintable(message.text));
            QVERIFY2(!message.text.contains(token), qPrintable(message.text));
        }
        QVERIFY(capture.contains(u"api_key=…0000"_s));
    }

    void destroyingClientCancelsPending()
    {
        m_server->setMode(FakeTmdbServer::Mode::Slow);
        m_server->setSlowDelay(500ms);
        auto client = std::make_unique<HttpClient>(*m_network, fastOptions());
        const auto future = client->get(requestFor(api(u"/authentication"_s)));
        QTRY_COMPARE(m_server->requestCount(), 1);
        client.reset();
        QVERIFY(future.isFinished());
        QVERIFY(future.isCanceled());
    }
};

QTEST_GUILESS_MAIN(TestHttpClient)
#include "tst_http_client.moc"
