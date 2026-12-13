// SPDX-License-Identifier: GPL-3.0-or-later
// T-013 QA: HttpClient against a scripted raw HTTP server. Checks independently of the developer tests: every header
// sent (no personal data), error classification of each failure kind (refused, closed, unknown host, timeout, 401,
// 403, 404, 429, 5xx, empty body, non-JSON / scalar JSON), Retry-After variants (seconds, HTTP date, missing, invalid,
// negative, huge, overflowing), the retry limit, concurrent requests, caller cancellation, destruction with requests
// in every state, and that neither an api_key nor a Bearer token reaches a log line or Error::detail.
#include "FutureWait.h"
#include "LogCapture.h"
#include "ScriptedHttpServer.h"
#include "net/HttpClient.h"
#include "net/RateLimiter.h"

#include <QDir>
#include <QLoggingCategory>
#include <QNetworkAccessManager>
#include <QSysInfo>
#include <QTcpServer>
#include <QtTest>

#include <memory>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {

using Response = ScriptedHttpServer::Response;

const QString kKey = u"qa0123456789abcdef0123456789beef"_s; // v3-style key (32 hex)
const QString kToken = u"eyJhbGciOiJIUzI1NiJ9.eyJhdWQiOiJxYS1wYXlsb2FkIn0.qa-signature-tail-7a7a"_s;

HttpClient::Options fastOptions()
{
    HttpClient::Options options;
    options.timeout = 2s;
    options.backoffBase = 30ms;
    options.retryAfterUnit = 50ms;
    options.maxRetryDelay = 300ms;
    return options;
}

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

class TestHttpClientQa : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<ScriptedHttpServer> m_server;
    std::unique_ptr<QNetworkAccessManager> m_network;
    std::unique_ptr<HttpClient> m_http;

    QUrl url(const QString &pathAndQuery) const { return QUrl(QString::fromLatin1(m_server->base()) + pathAndQuery); }

    HttpClient::Result get(const QUrl &target, HttpClient *client = nullptr,
                           QList<std::pair<QByteArray, QByteArray>> headers = {})
    {
        HttpClient *c = client ? client : m_http.get();
        const auto result = awaitResult(c->get(HttpRequest{.url = target, .headers = headers, .secrets = {}}), 20'000);
        if (!result) {
            return std::unexpected(Error{.code = ErrorCode::Unknown, .detail = u"future did not finish"_s});
        }
        return *result;
    }

    HttpClient::JsonResult getJson(const QUrl &target)
    {
        const auto result = awaitResult(m_http->getJson(HttpRequest{.url = target, .headers = {}, .secrets = {}}));
        if (!result) {
            return std::unexpected(Error{.code = ErrorCode::Unknown, .detail = u"future did not finish"_s});
        }
        return *result;
    }

private slots:
    void init()
    {
        m_server = std::make_unique<ScriptedHttpServer>();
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

    // ------------------------------------------------------------------------------------------------ headers
    void everyHeaderIsFreeOfPersonalData()
    {
        m_server->setHandler([](const auto &, int) { return ScriptedHttpServer::json(200, "{}"); });
        QVERIFY(get(url(u"/x"_s)));
        QCOMPARE(m_server->requestCount(), 1);
        const auto &request = m_server->requests().first();
        QCOMPARE(request.method, QByteArray("GET"));
        QCOMPARE(request.header("User-Agent"), HttpClient::defaultUserAgent());
        QVERIFY(QRegularExpression(u"^Makara/\\d+\\.\\d+\\.\\d+ \\(Linux; \\+GPL-3\\.0\\)$"_s)
                    .match(QString::fromLatin1(request.header("User-Agent")))
                    .hasMatch());

        QStringList personal;
        for (const char *name : {"USER", "LOGNAME"}) {
            if (const QString value = qEnvironmentVariable(name); value.size() >= 3) {
                personal << value;
            }
        }
        if (const QString host = QSysInfo::machineHostName(); host.size() >= 3) {
            personal << host;
        }
        personal << QDir::homePath();
        for (const auto &[name, value] : request.headers) {
            qInfo("header sent: %s: %s", name.constData(), value.constData());
            for (const QString &item : std::as_const(personal)) {
                QVERIFY2(!QString::fromUtf8(value).contains(item, Qt::CaseInsensitive),
                         qPrintable(u"header %1 carries personal data"_s.arg(QString::fromLatin1(name))));
            }
            QVERIFY2(name.compare("Cookie", Qt::CaseInsensitive) != 0, "no cookies");
            QVERIFY2(name.compare("Referer", Qt::CaseInsensitive) != 0, "no referer");
        }
    }

    // ------------------------------------------------------------------------------------------------ classification
    void classifiesHttpStatus_data()
    {
        QTest::addColumn<int>("status");
        QTest::addColumn<int>("code");
        QTest::newRow("401") << 401 << int(ErrorCode::Unauthorized);
        QTest::newRow("403") << 403 << int(ErrorCode::Unauthorized);
        QTest::newRow("404") << 404 << int(ErrorCode::NotFound);
        QTest::newRow("500") << 500 << int(ErrorCode::ServerError);
        QTest::newRow("502") << 502 << int(ErrorCode::ServerError);
        QTest::newRow("503") << 503 << int(ErrorCode::ServerError);
        QTest::newRow("504") << 504 << int(ErrorCode::ServerError);
        QTest::newRow("422") << 422 << int(ErrorCode::ServerError);
    }

    void classifiesHttpStatus()
    {
        QFETCH(int, status);
        QFETCH(int, code);
        m_server->setHandler(
            [status](const auto &, int) { return ScriptedHttpServer::json(status, R"({"status_code":7})"); });
        const auto result = get(url(u"/x"_s));
        QVERIFY(!result);
        QCOMPARE(int(result.error().code), code);
        QCOMPARE(m_server->requestCount(), 1); // only 429 is retried
        // getJson keeps the HTTP classification (does not turn it into ParseError).
        const auto json = getJson(url(u"/x"_s));
        QVERIFY(!json);
        QCOMPARE(int(json.error().code), code);
    }

    void classifiesConnectionRefusedAsOffline()
    {
        const auto result = get(QUrl(u"http://127.0.0.1:%1/x"_s.arg(closedPort())));
        QVERIFY(!result);
        QCOMPARE(result.error().code, ErrorCode::Offline);
    }

    void classifiesUnknownHostAsOffline()
    {
        // The timeout is longer than a slow resolver's answer (this sandbox's resolver needs ~10 s for NXDOMAIN; the
        // transfer timeout also covers the lookup, so a shorter one would turn "no such host" into Timeout).
        HttpClient::Options options = fastOptions();
        options.timeout = 20s;
        HttpClient client(*m_network, options);
        const auto result = get(QUrl(u"http://makara-qa-host-does-not-exist.invalid/x"_s), &client);
        QVERIFY(!result);
        QCOMPARE(result.error().code, ErrorCode::Offline);
    }

    void classifiesClosedConnectionAsOffline()
    {
        m_server->setHandler([](const auto &, int) { return Response{.action = Response::Action::Close}; });
        const auto result = get(url(u"/x"_s));
        QVERIFY(!result);
        QVERIFY2(result.error().code == ErrorCode::Offline, errorCodeName(result.error().code).data());
    }

    // T-013 review minor, fixed in T-015: the status line (200) arrived, the body did not -> a network error, not
    // ServerError ("HTTP 200").
    void bodyCutAfterStatusLineIsOffline()
    {
        m_server->setHandler([](const auto &, int) {
            Response response = ScriptedHttpServer::json(200, R"({"results":)");
            response.contentLength = 4096;
            response.closeAfterWrite = true;
            return response;
        });
        const auto result = get(url(u"/x"_s));
        QVERIFY(!result);
        QVERIFY2(result.error().code == ErrorCode::Offline || result.error().code == ErrorCode::Timeout,
                 errorCodeName(result.error().code).data());
    }

    void classifiesHangAsTimeout()
    {
        m_server->setHandler([](const auto &, int) { return Response{.action = Response::Action::Hang}; });
        HttpClient::Options options = fastOptions();
        options.timeout = 300ms;
        HttpClient client(*m_network, options);
        QElapsedTimer clock;
        clock.start();
        const auto result = get(url(u"/x"_s), &client);
        QVERIFY(!result);
        QCOMPARE(result.error().code, ErrorCode::Timeout);
        QVERIFY2(clock.elapsed() >= 250 && clock.elapsed() < 3000, qPrintable(QString::number(clock.elapsed())));
        QCOMPARE(m_server->requestCount(), 1); // a timeout is not retried
    }

    void bodyProblemsAreParseErrors_data()
    {
        QTest::addColumn<QByteArray>("body");
        QTest::newRow("empty") << QByteArray();
        QTest::newRow("whitespace") << QByteArray("  \n");
        QTest::newRow("truncated") << QByteArray(R"({"results":[{"id":1)");
        QTest::newRow("html") << QByteArray("<html><body>Bad gateway</body></html>");
        QTest::newRow("null") << QByteArray("null");
        QTest::newRow("number") << QByteArray("42");
        QTest::newRow("string") << QByteArray(R"("text")");
    }

    void bodyProblemsAreParseErrors()
    {
        QFETCH(QByteArray, body);
        m_server->setHandler([body](const auto &, int) { return ScriptedHttpServer::json(200, body); });
        // get() itself is fine with any 2xx body...
        const auto plain = get(url(u"/x"_s));
        QVERIFY(plain);
        QCOMPARE(plain->body, body);
        // ...getJson() is not.
        const auto json = getJson(url(u"/x"_s));
        QVERIFY(!json);
        QCOMPARE(json.error().code, ErrorCode::ParseError);
    }

    // ------------------------------------------------------------------------------------------------ 429
    void retryAfterVariants_data()
    {
        QTest::addColumn<QByteArray>("retryAfter"); // "<none>": header absent
        QTest::addColumn<int>("minGapMs");
        QTest::addColumn<int>("maxGapMs");
        // fastOptions: 1 Retry-After second = 50 ms, backoffBase 30 ms, maxRetryDelay 300 ms.
        QTest::newRow("seconds 2") << QByteArray("2") << 95 << 1000;
        QTest::newRow("zero") << QByteArray("0") << 0 << 400;
        QTest::newRow("missing -> backoff") << QByteArray("<none>") << 28 << 600;
        QTest::newRow("garbage -> backoff") << QByteArray("soon") << 28 << 600;
        QTest::newRow("negative -> backoff") << QByteArray("-5") << 28 << 600;
        QTest::newRow("fraction -> backoff") << QByteArray("1.5") << 28 << 600;
        QTest::newRow("huge -> capped") << QByteArray("86400") << 290 << 1500;
        QTest::newRow("http date")
            << QDateTime::currentDateTimeUtc().addSecs(4).toString(u"ddd, dd MMM yyyy HH:mm:ss 'GMT'"_s).toLatin1()
            << 100 << 1500;
        QTest::newRow("http date in past") << QByteArray("Thu, 01 Jan 2015 00:00:00 GMT") << 0 << 400;
    }

    void retryAfterVariants()
    {
        QFETCH(QByteArray, retryAfter);
        QFETCH(int, minGapMs);
        QFETCH(int, maxGapMs);
        m_server->setHandler([retryAfter](const auto &, int index) {
            if (index == 0) {
                QList<std::pair<QByteArray, QByteArray>> headers;
                if (retryAfter != "<none>") {
                    headers.append({"Retry-After", retryAfter});
                }
                return ScriptedHttpServer::json(429, R"({"status_code":25})", headers);
            }
            return ScriptedHttpServer::json(200, R"({"ok":true})");
        });
        const auto result = get(url(u"/x"_s));
        QVERIFY2(result, qPrintable(result ? QString() : result.error().detail));
        QCOMPARE(result->attempts, 2);
        QCOMPARE(m_server->requestCount(), 2);
        const qint64 gap = m_server->requests()[1].receivedMs - m_server->requests()[0].receivedMs;
        QVERIFY2(gap >= minGapMs && gap <= maxGapMs, qPrintable(u"gap %1 ms"_s.arg(gap)));
    }

    // Retry-After values whose milliseconds do not fit in 64 bits must still give the capped wait, not an overflow
    // (an overflow could give 0 ms: an immediate retry storm against the server).
    void retryDelayDoesNotOverflow_data()
    {
        QTest::addColumn<QByteArray>("retryAfter");
        QTest::newRow("int64 max") << QByteArray("9223372036854775807");
        QTest::newRow("1e16 s") << QByteArray("10000000000000000");
        QTest::newRow("1e13 s") << QByteArray("10000000000000");
        QTest::newRow("year 9999 date") << QByteArray("Fri, 31 Dec 9999 23:59:59 GMT");
    }

    void retryDelayDoesNotOverflow()
    {
        QFETCH(QByteArray, retryAfter);
        const HttpClient::Options production;
        const QDateTime now = QDateTime::fromString(u"2026-12-10T12:00:00Z"_s, Qt::ISODate);
        QCOMPARE(HttpClient::retryDelay(retryAfter, 1, production, now), production.maxRetryDelay);
    }

    void exponentialBackoffSequence()
    {
        // Without Retry-After: 1-2-4-8-16 x backoffBase; production values checked through retryDelay(), real waits
        // through the server's arrival times (backoffBase 30 ms; cap raised so 16x is not capped).
        HttpClient::Options options = fastOptions();
        options.maxRetryDelay = 10s;
        HttpClient client(*m_network, options);
        m_server->setHandler([](const auto &, int index) {
            return index < 5 ? ScriptedHttpServer::json(429, "{}") : ScriptedHttpServer::json(200, "{}");
        });
        const auto result = get(url(u"/x"_s), &client);
        QVERIFY(result);
        QCOMPARE(result->attempts, 6);
        const auto &requests = m_server->requests();
        QCOMPARE(requests.size(), 6);
        const int expected[] = {30, 60, 120, 240, 480};
        for (int i = 0; i < 5; ++i) {
            const qint64 gap = requests[i + 1].receivedMs - requests[i].receivedMs;
            QVERIFY2(gap >= expected[i] - 2 && gap < expected[i] + 400,
                     qPrintable(u"retry %1: %2 ms"_s.arg(i + 1).arg(gap)));
        }
    }

    void atMostFiveRetries()
    {
        m_server->setHandler(
            [](const auto &, int) { return ScriptedHttpServer::json(429, "{}", {{"Retry-After", "0"}}); });
        const auto result = get(url(u"/x"_s));
        QVERIFY(!result);
        QCOMPARE(result.error().code, ErrorCode::RateLimited);
        QCOMPARE(m_server->requestCount(), 6);
        QTest::qWait(300); // nothing more arrives afterwards
        QCOMPARE(m_server->requestCount(), 6);
    }

    void zeroRetriesConfigured()
    {
        HttpClient::Options options = fastOptions();
        options.maxRetries = 0;
        HttpClient client(*m_network, options);
        m_server->setHandler([](const auto &, int) { return ScriptedHttpServer::json(429, "{}"); });
        const auto result = get(url(u"/x"_s), &client);
        QVERIFY(!result);
        QCOMPARE(result.error().code, ErrorCode::RateLimited);
        QCOMPARE(m_server->requestCount(), 1);
    }

    void retryThenOtherFailureIsReported()
    {
        m_server->setHandler([](const auto &, int index) {
            return index == 0 ? ScriptedHttpServer::json(429, "{}", {{"Retry-After", "0"}})
                              : ScriptedHttpServer::json(503, "{}");
        });
        const auto result = get(url(u"/x"_s));
        QVERIFY(!result);
        QCOMPARE(result.error().code, ErrorCode::ServerError);
        QCOMPARE(m_server->requestCount(), 2);
    }

    void retriesGoThroughTheRateLimiter()
    {
        // 429 retries are paced like first attempts: with 2 per 400 ms, 1 request + 3 retries (Retry-After 0) need
        // at least one extra window.
        RateLimiter limiter(2, 400ms);
        m_server->setHandler([](const auto &, int index) {
            return index < 3 ? ScriptedHttpServer::json(429, "{}", {{"Retry-After", "0"}})
                             : ScriptedHttpServer::json(200, "{}");
        });
        const auto result =
            awaitResult(m_http->get(HttpRequest{.url = url(u"/x"_s), .headers = {}, .secrets = {}}, &limiter));
        QVERIFY(result && result->has_value());
        const auto &requests = m_server->requests();
        QCOMPARE(requests.size(), 4);
        QVERIFY2(requests[2].receivedMs - requests[0].receivedMs >= 380, "3rd attempt must wait for the window");
    }

    // ------------------------------------------------------------------------------------------------ concurrency
    void concurrentRequestsGetTheirOwnAnswers()
    {
        m_server->setHandler([](const ScriptedHttpServer::Request &request, int index) {
            // Every 7th arrival is rate limited and retried, so answers complete out of order.
            if (index % 7 == 0) {
                return ScriptedHttpServer::json(429, "{}", {{"Retry-After", "0"}});
            }
            return ScriptedHttpServer::json(200, R"({"path":")" + request.target + R"("})");
        });
        QList<QFuture<HttpClient::JsonResult>> futures;
        for (int i = 0; i < 60; ++i) {
            futures.append(
                m_http->getJson(HttpRequest{.url = url(u"/item/%1"_s.arg(i)), .headers = {}, .secrets = {}}));
        }
        for (int i = 0; i < 60; ++i) {
            QVERIFY(waitForFuture(futures[i], 20'000));
            const auto result = futures[i].result();
            QVERIFY2(result, qPrintable(result ? QString() : result.error().detail));
            QCOMPARE(result->object().value(u"path"_s).toString(), u"/item/%1"_s.arg(i));
        }
    }

    // ------------------------------------------------------------------------------------------------ cancellation
    void callerCancelBeforeSendSendsNothing()
    {
        RateLimiter limiter(1, 500ms);
        m_server->setHandler([](const auto &, int) { return ScriptedHttpServer::json(200, "{}"); });
        auto first = m_http->get(HttpRequest{.url = url(u"/first"_s), .headers = {}, .secrets = {}}, &limiter);
        auto second = m_http->get(HttpRequest{.url = url(u"/second"_s), .headers = {}, .secrets = {}}, &limiter);
        second.cancel();
        QVERIFY(waitForFuture(first));
        QTest::qWait(800);
        QCOMPARE(m_server->requestCount(), 1);
        QCOMPARE(m_server->requests().first().target, QByteArray("/first"));
        QVERIFY(second.isCanceled());
    }

    void destroyWithRequestsInEveryState()
    {
        // In flight (hanging), waiting for a 429 retry, queued in a limiter that outlives the client.
        m_server->setHandler([](const ScriptedHttpServer::Request &request, int) {
            if (request.target == "/hang") {
                return Response{.action = Response::Action::Hang};
            }
            if (request.target == "/retry") {
                return ScriptedHttpServer::json(429, "{}", {{"Retry-After", "1"}}); // 1 s here: production unit
            }
            return ScriptedHttpServer::json(200, "{}");
        });
        HttpClient::Options options;
        options.timeout = 5s;
        auto client = std::make_unique<HttpClient>(*m_network, options);
        RateLimiter limiter(1, 2000ms);
        auto hang = client->get(HttpRequest{.url = url(u"/hang"_s), .headers = {}, .secrets = {}});
        auto retry = client->get(HttpRequest{.url = url(u"/retry"_s), .headers = {}, .secrets = {}});
        auto jsonRetry = client->getJson(HttpRequest{.url = url(u"/retry"_s), .headers = {}, .secrets = {}});
        auto limited1 = client->get(HttpRequest{.url = url(u"/a"_s), .headers = {}, .secrets = {}}, &limiter);
        auto limited2 = client->get(HttpRequest{.url = url(u"/b"_s), .headers = {}, .secrets = {}}, &limiter);
        QTRY_VERIFY(m_server->requestCount() >= 4); // hang, retry x2, a
        QTest::qWait(50);
        const qsizetype before = m_server->requestCount();
        client.reset();

        for (const auto *future : {&hang, &retry, &limited1}) {
            QVERIFY(future->isFinished());
        }
        QVERIFY(hang.isCanceled());
        QVERIFY(retry.isCanceled());
        QTRY_VERIFY(jsonRetry.isFinished());
        QVERIFY(jsonRetry.isCanceled());
        // The queued request's callback is dropped when its turn comes; the future must end up cancelled.
        QTRY_VERIFY_WITH_TIMEOUT(limited2.isFinished(), 5000);
        QVERIFY(limited2.isCanceled());
        QTest::qWait(1200);
        QCOMPARE(m_server->requestCount(), before); // no retry timer fired after destruction
        QCOMPARE(limiter.pendingCount(), 0);
    }

    // ------------------------------------------------------------------------------------------------ secrets
    void secretsNeverInLogsOrErrors()
    {
        QLoggingCategory::setFilterRules(u"makara.net.debug=true"_s);
        LogCapture capture;
        QList<Error> errors;
        const auto collect = [&errors](const auto &result) {
            if (!result) {
                errors.append(result.error());
            }
        };
        const QString keyQuery = u"api_key=%1&query=x"_s.arg(kKey);
        const QList<std::pair<QByteArray, QByteArray>> bearer{{"Authorization", "Bearer " + kToken.toUtf8()}};
        const QList<std::pair<QByteArray, QByteArray>> lowerBearer{{"authorization", "Bearer " + kToken.toUtf8()}};

        m_server->setHandler([](const ScriptedHttpServer::Request &request, int) {
            const QByteArray path = request.path();
            if (path == "/hang") {
                return Response{.action = Response::Action::Hang};
            }
            if (path == "/close") {
                return Response{.action = Response::Action::Close};
            }
            if (path == "/notjson") {
                return ScriptedHttpServer::json(200, "<html>" + request.target + "</html>");
            }
            if (path == "/429") {
                return ScriptedHttpServer::json(429, "{}", {{"Retry-After", "0"}});
            }
            const int status = path.mid(1).toInt();
            return ScriptedHttpServer::json(status > 0 ? status : 200, "{}");
        });
        HttpClient::Options options = fastOptions();
        options.timeout = 250ms;
        HttpClient client(*m_network, options);

        for (const QString &path : {u"/200"_s, u"/401"_s, u"/404"_s, u"/500"_s, u"/429"_s, u"/hang"_s, u"/close"_s}) {
            QUrl withKey = url(path);
            withKey.setQuery(keyQuery);
            collect(get(withKey, &client));
            collect(get(url(path), &client, bearer));
            collect(get(url(path), &client, lowerBearer));
        }
        QUrl offline(u"http://127.0.0.1:%1/x"_s.arg(closedPort()));
        offline.setQuery(keyQuery);
        collect(get(offline, &client));
        collect(get(QUrl(u"http://127.0.0.1:%1/x"_s.arg(closedPort())), &client, bearer));
        QUrl notJson = url(u"/notjson"_s);
        notJson.setQuery(keyQuery);
        if (auto r = awaitResult(client.getJson(HttpRequest{.url = notJson, .headers = {}, .secrets = {}})); r) {
            collect(*r);
        }
        if (auto r =
                awaitResult(client.getJson(HttpRequest{.url = url(u"/notjson"_s), .headers = bearer, .secrets = {}}));
            r) {
            collect(*r);
        }
        QLoggingCategory::setFilterRules(QString());

        QVERIFY(errors.size() >= 20);
        const QStringList forbidden{kKey, kToken, kToken.section(u'.', 1, 1), // JWT payload alone
                                    kToken.section(u'.', 2),                  // signature alone
                                    kKey.left(kKey.size() - 4)};
        for (const Error &error : std::as_const(errors)) {
            for (const QString &secret : forbidden) {
                QVERIFY2(!error.detail.contains(secret), qPrintable(error.detail));
            }
        }
        QVERIFY(capture.size() > 0);
        for (const auto &message : capture.messages()) {
            for (const QString &secret : forbidden) {
                QVERIFY2(!message.text.contains(secret), qPrintable(message.text));
            }
        }
        QVERIFY(capture.contains(u"…beef"_s));
    }

    // A redirect must not carry the request (and its Authorization header) to another origin than the injected base.
    void crossOriginRedirectDoesNotLeakToken()
    {
        ScriptedHttpServer other;
        QVERIFY(other.listen());
        other.setHandler([](const auto &, int) { return ScriptedHttpServer::json(200, "{}"); });
        const QByteArray location = other.base() + "/elsewhere";
        m_server->setHandler([location](const auto &, int) {
            return Response{
                .action = Response::Action::Respond, .status = 302, .headers = {{"Location", location}}, .body = {}};
        });
        const QList<std::pair<QByteArray, QByteArray>> bearer{{"Authorization", "Bearer " + kToken.toUtf8()}};
        (void)get(url(u"/x"_s), nullptr, bearer);
        for (const auto &request : other.requests()) {
            qInfo("redirect followed to another origin: %s (Authorization present: %s)", request.target.constData(),
                  request.header("Authorization").isEmpty() ? "no" : "yes");
            QVERIFY2(request.header("Authorization").isEmpty(), "Bearer token sent to another origin after a redirect");
        }
    }

    // Fix round 1: no 3xx is ever followed (same origin included). Each one fails once as ServerError "(redirect not
    // followed)", is not retried, the target gets no request, and the Location value (which may carry a secret or a
    // third-party address) appears in no log line and no Error::detail. Both key kinds.
    void redirectsAreNeverFollowed_data()
    {
        QTest::addColumn<int>("status");
        QTest::addColumn<bool>("sameOrigin");
        QTest::addColumn<bool>("bearer");
        for (const int status : {300, 301, 302, 303, 307, 308}) {
            for (const bool sameOrigin : {true, false}) {
                for (const bool bearer : {false, true}) {
                    QTest::addRow("%d %s %s", status, sameOrigin ? "same-origin" : "cross-origin",
                                  bearer ? "bearer" : "api_key")
                        << status << sameOrigin << bearer;
                }
            }
        }
    }

    void redirectsAreNeverFollowed()
    {
        QFETCH(int, status);
        QFETCH(bool, sameOrigin);
        QFETCH(bool, bearer);
        ScriptedHttpServer other;
        QVERIFY(other.listen());
        other.setHandler([](const auto &, int) { return ScriptedHttpServer::json(200, "{}"); });
        const QByteArray marker = "qa-location-marker-5150";
        const QByteArray location =
            (sameOrigin ? m_server->base() : other.base()) + "/" + marker + "?api_key=" + kKey.toLatin1();
        m_server->setHandler([location, status](const ScriptedHttpServer::Request &request, int) {
            if (request.path() != "/start") {
                return ScriptedHttpServer::json(200, R"({"followed":true})");
            }
            return Response{.action = Response::Action::Respond,
                            .status = status,
                            .headers = {{"Location", location}, {"Content-Type", "application/json"}},
                            .body = R"({"moved":true})"};
        });

        QLoggingCategory::setFilterRules(u"makara.net.debug=true"_s);
        LogCapture capture;
        QUrl start = url(u"/start"_s);
        QList<std::pair<QByteArray, QByteArray>> headers;
        if (bearer) {
            headers.append({"Authorization", "Bearer " + kToken.toUtf8()});
        } else {
            start.setQuery(u"api_key=%1&query=x"_s.arg(kKey));
        }
        const auto result = get(start, nullptr, headers);
        const auto json = awaitResult(m_http->getJson(HttpRequest{.url = start, .headers = headers, .secrets = {}}));
        QTest::qWait(150); // a followed redirect would arrive now
        QLoggingCategory::setFilterRules(QString());

        QVERIFY(!result);
        QCOMPARE(result.error().code, ErrorCode::ServerError);
        QVERIFY2(result.error().detail.contains(u"redirect not followed"_s), qPrintable(result.error().detail));
        QVERIFY2(result.error().detail.contains(QString::number(status)), qPrintable(result.error().detail));
        QVERIFY(json && !*json);
        QCOMPARE(json->error().code, ErrorCode::ServerError);
        QCOMPARE(m_server->requestCount(), 2); // one per call: not followed, not retried
        for (const auto &request : m_server->requests()) {
            QCOMPARE(request.path(), QByteArray("/start"));
        }
        QCOMPARE(other.requestCount(), 0);

        const QStringList forbidden{
            QString::fromLatin1(marker), QString::fromLatin1(location), kKey, kKey.left(kKey.size() - 4), kToken,
            kToken.section(u'.', 1, 1),  kToken.section(u'.', 2)};
        QVERIFY(capture.size() > 0);
        for (const Error &error : {result.error(), json->error()}) {
            for (const QString &secret : forbidden) {
                QVERIFY2(!error.detail.contains(secret), qPrintable(error.detail));
            }
        }
        for (const auto &message : capture.messages()) {
            for (const QString &secret : forbidden) {
                QVERIFY2(!message.text.contains(secret), qPrintable(message.text));
            }
        }
    }

    // 3xx in the middle of 429 retries: still not followed, the retry count stops there.
    void redirectAfter429IsNotFollowed()
    {
        ScriptedHttpServer other;
        QVERIFY(other.listen());
        const QByteArray location = other.base() + "/x";
        m_server->setHandler([location](const auto &, int index) {
            if (index == 0) {
                return ScriptedHttpServer::json(429, "{}", {{"Retry-After", "0"}});
            }
            return Response{
                .action = Response::Action::Respond, .status = 307, .headers = {{"Location", location}}, .body = {}};
        });
        const auto result = get(url(u"/x"_s), nullptr, {{"Authorization", "Bearer " + kToken.toUtf8()}});
        QVERIFY(!result);
        QCOMPARE(result.error().code, ErrorCode::ServerError);
        QCOMPARE(m_server->requestCount(), 2);
        QTest::qWait(100);
        QCOMPARE(other.requestCount(), 0);
    }

    // Production retry options: the Retry-After value scales by 1000 ms and is capped at 60 s without overflow.
    void retryDelayProductionScaling_data()
    {
        QTest::addColumn<QByteArray>("retryAfter");
        QTest::addColumn<int>("retry");
        QTest::addColumn<qint64>("expectedMs");
        QTest::newRow("0") << QByteArray("0") << 1 << qint64(0);
        QTest::newRow("1") << QByteArray("1") << 1 << qint64(1000);
        QTest::newRow("59") << QByteArray("59") << 3 << qint64(59'000);
        QTest::newRow("60") << QByteArray("60") << 1 << qint64(60'000);
        QTest::newRow("61 -> cap") << QByteArray("61") << 1 << qint64(60'000);
        QTest::newRow("60000 -> cap") << QByteArray("60000") << 1 << qint64(60'000);
        QTest::newRow("60001 -> cap") << QByteArray("60001") << 1 << qint64(60'000);
        QTest::newRow("int64 max-1") << QByteArray("9223372036854775806") << 1 << qint64(60'000);
        QTest::newRow("spaces") << QByteArray("  5  ") << 1 << qint64(5000);
        QTest::newRow("leading plus") << QByteArray("+5") << 1 << qint64(5000);
        QTest::newRow("int64 min -> backoff") << QByteArray("-9223372036854775808") << 2 << qint64(2000);
        QTest::newRow("no header retry 5") << QByteArray() << 5 << qint64(16'000);
        QTest::newRow("no header retry 6 capped") << QByteArray() << 7 << qint64(60'000);
        QTest::newRow("no header retry 100") << QByteArray() << 100 << qint64(60'000);
        QTest::newRow("date +30 s") << QByteArray("Thu, 10 Dec 2026 12:00:30 GMT") << 1 << qint64(30'000);
        QTest::newRow("date +2 h") << QByteArray("Thu, 10 Dec 2026 14:00:00 GMT") << 1 << qint64(60'000);
        QTest::newRow("date past") << QByteArray("Thu, 10 Dec 2026 11:00:00 GMT") << 1 << qint64(0);
        QTest::newRow("date year 1") << QByteArray("Mon, 01 Jan 0001 00:00:00 GMT") << 1 << qint64(0);
    }

    void retryDelayProductionScaling()
    {
        QFETCH(QByteArray, retryAfter);
        QFETCH(int, retry);
        QFETCH(qint64, expectedMs);
        const HttpClient::Options production;
        const QDateTime now = QDateTime::fromString(u"2026-12-10T12:00:00Z"_s, Qt::ISODate);
        QCOMPARE(HttpClient::retryDelay(retryAfter, retry, production, now).count(), expectedMs);
    }
};

QTEST_GUILESS_MAIN(TestHttpClientQa)
#include "tst_http_client_qa.moc"
