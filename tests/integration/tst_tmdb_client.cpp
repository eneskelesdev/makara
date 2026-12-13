// SPDX-License-Identifier: GPL-3.0-or-later
// T-013: TmdbClient against the fake TMDB server: base URLs (production / environment), authentication (api_key vs
// Bearer), validateKey(), every endpoint with its query parameters and parsing, the demo fixture set (US-003 titles in
// TR and EN), the 20 requests per second limit, and log hygiene.
#include "FakeTmdbServer.h"
#include "FutureWait.h"
#include "LogCapture.h"
#include "net/HttpClient.h"
#include "net/RateLimiter.h"
#include "net/TmdbClient.h"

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

const QString kKey = u"test-key-0000"_s;
const QString kBearer = u"eyJhbGciOiJIUzI1NiJ9.eyJhdWQiOiJ0ZXN0In0.test-token-4321"_s;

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

template <typename T>
T awaitOk(const QFuture<std::expected<T, Error>> &future)
{
    const auto result = awaitResult(future);
    if (!result) {
        qWarning("future did not finish");
        return T{};
    }
    if (!result->has_value()) {
        qWarning("request failed: %s %s", errorCodeName(result->error().code).data(),
                 qPrintable(result->error().detail));
        return T{};
    }
    return **result;
}

} // namespace

class TestTmdbClient : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<FakeTmdbServer> m_server;
    std::unique_ptr<QNetworkAccessManager> m_network;
    std::unique_ptr<HttpClient> m_http;
    std::unique_ptr<TmdbClient> m_tmdb;

    [[nodiscard]] FakeTmdbServer::RecordedRequest lastRequest() const { return m_server->requests().last(); }

private slots:
    void init()
    {
        m_server = std::make_unique<FakeTmdbServer>();
        QVERIFY(m_server->listen());
        m_network = std::make_unique<QNetworkAccessManager>();
        HttpClient::Options options;
        options.timeout = 3s;
        options.backoffBase = 20ms;
        options.retryAfterUnit = 20ms;
        m_http = std::make_unique<HttpClient>(*m_network, options);
        m_tmdb = std::make_unique<TmdbClient>(
            *m_http, TmdbClient::Endpoints{.apiBase = m_server->apiBaseUrl(), .imageBase = m_server->imageBaseUrl()});
        m_tmdb->setApiKey(kKey);
    }

    void cleanup()
    {
        m_tmdb.reset();
        m_http.reset();
        m_network.reset();
        m_server.reset();
    }

    // ------------------------------------------------------------------------------------------------ base URLs
    void productionEndpoints()
    {
        const auto endpoints = TmdbClient::Endpoints::production();
        QCOMPARE(endpoints.apiBase, QUrl(u"https://api.themoviedb.org/3"_s));
        QCOMPARE(endpoints.imageBase, QUrl(u"https://image.tmdb.org/t/p/"_s));
    }

    void endpointsFromEnvironment()
    {
        qunsetenv("MAKARA_TMDB_BASE_URL");
        qunsetenv("MAKARA_TMDB_IMAGE_BASE_URL");
        QCOMPARE(TmdbClient::Endpoints::fromEnvironment().apiBase, TmdbClient::Endpoints::production().apiBase);

        qputenv("MAKARA_TMDB_BASE_URL", "http://127.0.0.1:8099/tmdb/3");
        qputenv("MAKARA_TMDB_IMAGE_BASE_URL", "http://127.0.0.1:8099/tmdb-img/");
        const auto endpoints = TmdbClient::Endpoints::fromEnvironment();
        QCOMPARE(endpoints.apiBase, QUrl(u"http://127.0.0.1:8099/tmdb/3"_s));
        QCOMPARE(endpoints.imageBase, QUrl(u"http://127.0.0.1:8099/tmdb-img/"_s));

        qputenv("MAKARA_TMDB_BASE_URL", "not a url");
        QCOMPARE(TmdbClient::Endpoints::fromEnvironment().apiBase, TmdbClient::Endpoints::production().apiBase);
        qunsetenv("MAKARA_TMDB_BASE_URL");
        qunsetenv("MAKARA_TMDB_IMAGE_BASE_URL");
    }

    void requestsGoToInjectedBase()
    {
        QVERIFY(awaitOk(m_tmdb->genreList(TmdbMediaKind::Movie, u"en"_s)).size() > 0);
        QCOMPARE(lastRequest().path, u"/tmdb/3/genre/movie/list"_s);
    }

    void imageUrl()
    {
        QCOMPARE(m_tmdb->imageUrl(u"/abc.jpg"_s, u"w500"_s),
                 QUrl(m_server->imageBaseUrl().toString() + u"w500/abc.jpg"_s));
        QVERIFY(m_tmdb->imageUrl(QString(), u"w500"_s).isEmpty());
        QNetworkAccessManager network;
        HttpClient http(network, HttpClient::Options{});
        const TmdbClient production(http, TmdbClient::Endpoints::production());
        QCOMPARE(production.imageUrl(u"/x.jpg"_s, u"original"_s), QUrl(u"https://image.tmdb.org/t/p/original/x.jpg"_s));
    }

    void imagesAreServed()
    {
        const auto image = awaitResult(m_http->get(requestFor(m_tmdb->imageUrl(u"/dark_backdrop.jpg"_s, u"w1280"_s))));
        QVERIFY(image && image->has_value());
        QVERIFY((*image)->body.startsWith("\x89PNG\r\n\x1a\n"));
    }

    // ------------------------------------------------------------------------------------------------ language
    void languageTags()
    {
        QCOMPARE(TmdbClient::languageTag(u"tr"_s), u"tr-TR"_s);
        QCOMPARE(TmdbClient::languageTag(u"en"_s), u"en-US"_s);
        QCOMPARE(TmdbClient::languageTag(QString()), u"en-US"_s);
        QCOMPARE(TmdbClient::languageTag(u"tr-TR"_s), u"tr-TR"_s);
        QCOMPARE(TmdbClient::imageLanguages(u"tr"_s), u"tr,null,en"_s);
        QCOMPARE(TmdbClient::imageLanguages(u"en"_s), u"en,null"_s);
        QCOMPARE(TmdbClient::imageLanguages(u"tr-TR"_s), u"tr,null,en"_s);
    }

    // ------------------------------------------------------------------------------------------------ auth
    void v3KeyGoesToQuery()
    {
        QVERIFY(!TmdbClient::isBearerToken(kKey));
        QCOMPARE(awaitResult(m_tmdb->validateKey()), TmdbKeyStatus::Valid);
        const auto request = lastRequest();
        QCOMPARE(request.path, u"/tmdb/3/authentication"_s);
        QCOMPARE(request.query.queryItemValue(u"api_key"_s), kKey);
        QVERIFY(request.authorization.isEmpty());
    }

    void v4TokenGoesToBearerHeader()
    {
        QVERIFY(TmdbClient::isBearerToken(kBearer));
        m_tmdb->setApiKey(kBearer);
        QCOMPARE(awaitResult(m_tmdb->validateKey()), TmdbKeyStatus::Valid);
        const auto request = lastRequest();
        QCOMPARE(request.authorization, "Bearer " + kBearer.toUtf8());
        QVERIFY(!request.query.hasQueryItem(u"api_key"_s));
    }

    void validateKeyInvalid()
    {
        m_server->setMode(FakeTmdbServer::Mode::InvalidKey);
        QCOMPARE(awaitResult(m_tmdb->validateKey()), TmdbKeyStatus::Invalid);
        m_server->setMode(FakeTmdbServer::Mode::Normal);
        m_server->setExpectedKey(u"another-key-1111"_s);
        QCOMPARE(awaitResult(m_tmdb->validateKey()), TmdbKeyStatus::Invalid);
    }

    void validateKeyWithoutKeyIsInvalidWithoutRequest()
    {
        m_tmdb->setApiKey(QString());
        QVERIFY(!m_tmdb->hasApiKey());
        QCOMPARE(awaitResult(m_tmdb->validateKey()), TmdbKeyStatus::Invalid);
        QCOMPARE(m_server->requestCount(), 0);
    }

    void validateKeyNetworkUnavailable()
    {
        QNetworkAccessManager network;
        HttpClient http(network, HttpClient::Options{});
        const QUrl dead(u"http://127.0.0.1:%1/tmdb/3"_s.arg(closedPort()));
        TmdbClient offline(http, TmdbClient::Endpoints{.apiBase = dead, .imageBase = dead});
        offline.setApiKey(kKey);
        QCOMPARE(awaitResult(offline.validateKey()), TmdbKeyStatus::NetworkUnavailable);

        m_server->setMode(FakeTmdbServer::Mode::ServerError);
        QCOMPARE(awaitResult(m_tmdb->validateKey()), TmdbKeyStatus::NetworkUnavailable);
    }

    void validateKeyRidesOutRateLimit()
    {
        m_server->setMode(FakeTmdbServer::Mode::RateLimitTwice);
        QCOMPARE(awaitResult(m_tmdb->validateKey()), TmdbKeyStatus::Valid);
        QCOMPARE(m_server->requestCount(), 3);
    }

    void noKeyMeansUnauthorizedWithoutRequest()
    {
        m_tmdb->setApiKey(u"   "_s);
        const auto result = awaitResult(m_tmdb->searchMovie(u"Inception"_s, 2010, u"tr"_s));
        QVERIFY(result);
        QVERIFY(!result->has_value());
        QCOMPARE(result->error().code, ErrorCode::Unauthorized);
        QCOMPARE(m_server->requestCount(), 0);
    }

    // ------------------------------------------------------------------------------------------------ endpoints
    void searchMovieSendsParameters()
    {
        const auto page = awaitOk(m_tmdb->searchMovie(u"Inception"_s, 2010, u"tr"_s));
        QCOMPARE(page.results.size(), 2);
        QCOMPARE(page.results[0].id, 27205);
        QCOMPARE(page.results[0].title, u"Başlangıç"_s);
        const auto request = lastRequest();
        QCOMPARE(request.path, u"/tmdb/3/search/movie"_s);
        QCOMPARE(request.query.queryItemValue(u"query"_s), u"Inception"_s);
        QCOMPARE(request.query.queryItemValue(u"year"_s), u"2010"_s);
        QCOMPARE(request.query.queryItemValue(u"language"_s), u"tr-TR"_s);
        QCOMPARE(request.query.queryItemValue(u"include_adult"_s), u"false"_s);
    }

    void searchMovieWithoutYearAndSpecialCharacters()
    {
        const auto page = awaitOk(m_tmdb->searchMovie(u"2001: A Space Odyssey"_s, std::nullopt, u"en"_s));
        QCOMPARE(page.results.size(), 1);
        QCOMPARE(page.results[0].id, 62);
        QVERIFY(!lastRequest().query.hasQueryItem(u"year"_s));

        // '+' must arrive as '+', not as a space.
        (void)awaitOk(m_tmdb->searchMovie(u"C++ & Friends"_s, std::nullopt, u"en"_s));
        QCOMPARE(lastRequest().query.queryItemValue(u"query"_s, QUrl::FullyDecoded), u"C++ & Friends"_s);
    }

    // The search text goes on the wire exactly once encoded with either key kind: '+' as %2B (a bare '+' reads as a
    // space), '%' as %25 (so "%41" is not decoded to "A").
    void searchTextIsEncodedOnce_data()
    {
        QTest::addColumn<bool>("bearer");
        QTest::newRow("api_key") << false;
        QTest::newRow("bearer") << true;
    }

    void searchTextIsEncodedOnce()
    {
        QFETCH(bool, bearer);
        m_tmdb->setApiKey(bearer ? kBearer : kKey);
        (void)awaitResult(m_tmdb->searchMovie(u"C++ 50%41 %2B"_s, std::nullopt, u"en"_s));
        const QUrlQuery query = lastRequest().query;
        QCOMPARE(query.queryItemValue(u"query"_s, QUrl::FullyEncoded), u"C%2B%2B%2050%2541%20%252B"_s);
        QCOMPARE(query.queryItemValue(u"query"_s, QUrl::FullyDecoded), u"C++ 50%41 %2B"_s);
        QCOMPARE(query.hasQueryItem(u"api_key"_s), !bearer);
    }

    void searchTvSendsParameters()
    {
        const auto page = awaitOk(m_tmdb->searchTv(u"Severance"_s, 2022, u"en"_s));
        QCOMPARE(page.results.size(), 1);
        QCOMPARE(page.results[0].id, 95396);
        QCOMPARE(page.results[0].year.value_or(0), 2022);
        const auto request = lastRequest();
        QCOMPARE(request.path, u"/tmdb/3/search/tv"_s);
        QCOMPARE(request.query.queryItemValue(u"first_air_date_year"_s), u"2022"_s);
        QCOMPARE(request.query.queryItemValue(u"language"_s), u"en-US"_s);
    }

    void unknownSearchIsEmpty()
    {
        const auto page = awaitOk(m_tmdb->searchMovie(u"rastgele video final2"_s, std::nullopt, u"tr"_s));
        QVERIFY(page.results.isEmpty());
        QCOMPARE(page.totalResults, 0);
    }

    void emptyModeSearchesFindNothing()
    {
        m_server->setMode(FakeTmdbServer::Mode::Empty);
        QVERIFY(awaitOk(m_tmdb->searchMovie(u"Inception"_s, 2010, u"en"_s)).results.isEmpty());
        QVERIFY(awaitOk(m_tmdb->searchTv(u"Dark"_s, std::nullopt, u"en"_s)).results.isEmpty());
    }

    void movieDetailsSendsImageParameters()
    {
        const auto movie = awaitOk(m_tmdb->movieDetails(27205, u"tr"_s));
        QCOMPARE(movie.id, 27205);
        QCOMPARE(movie.title, u"Başlangıç"_s);
        QCOMPARE(movie.runtime.value_or(0), 148);
        QCOMPARE(movie.genres.size(), 3);
        QVERIFY(movie.voteAverage > 0);
        QVERIFY(!movie.posterPath.isEmpty());
        QVERIFY(!movie.backdropPath.isEmpty());
        QVERIFY(!movie.images.posters.isEmpty());
        const auto request = lastRequest();
        QCOMPARE(request.path, u"/tmdb/3/movie/27205"_s);
        QCOMPARE(request.query.queryItemValue(u"append_to_response"_s), u"images"_s);
        QCOMPARE(request.query.queryItemValue(u"include_image_language"_s, QUrl::FullyDecoded), u"tr,null,en"_s);
        QCOMPARE(request.query.queryItemValue(u"language"_s), u"tr-TR"_s);
    }

    void movieDetailsNotFound()
    {
        const auto result = awaitResult(m_tmdb->movieDetails(1, u"en"_s));
        QVERIFY(result);
        QVERIFY(!result->has_value());
        QCOMPARE(result->error().code, ErrorCode::NotFound);
    }

    void tvDetails()
    {
        const auto tv = awaitOk(m_tmdb->tvDetails(70523, u"en"_s));
        QCOMPARE(tv.id, 70523);
        QCOMPARE(tv.name, u"Dark"_s);
        QCOMPARE(tv.numberOfSeasons, 3);
        QVERIFY(!tv.images.posters.isEmpty());
        const auto request = lastRequest();
        QCOMPARE(request.path, u"/tmdb/3/tv/70523"_s);
        QCOMPARE(request.query.queryItemValue(u"append_to_response"_s), u"images"_s);
        QCOMPARE(request.query.queryItemValue(u"include_image_language"_s, QUrl::FullyDecoded), u"en,null"_s);
    }

    void seasonDetails()
    {
        const auto season = awaitOk(m_tmdb->seasonDetails(1396, 1, u"tr"_s));
        QCOMPARE(season.seasonNumber, 1);
        QCOMPARE(season.episodes.size(), 7);
        QCOMPARE(season.episodes[1].episodeNumber, 2);
        QCOMPARE(lastRequest().path, u"/tmdb/3/tv/1396/season/1"_s);
    }

    void genreLists()
    {
        const auto movie = awaitOk(m_tmdb->genreList(TmdbMediaKind::Movie, u"tr"_s));
        QVERIFY(movie.contains(TmdbGenre{.id = 18, .name = u"Dram"_s}));
        QCOMPARE(lastRequest().path, u"/tmdb/3/genre/movie/list"_s);
        const auto tv = awaitOk(m_tmdb->genreList(TmdbMediaKind::Tv, u"en"_s));
        QVERIFY(tv.contains(TmdbGenre{.id = 10765, .name = u"Sci-Fi & Fantasy"_s}));
        QCOMPARE(lastRequest().path, u"/tmdb/3/genre/tv/list"_s);
    }

    void serverErrorAndTimeoutReachCaller()
    {
        m_server->setMode(FakeTmdbServer::Mode::ServerError);
        auto result = awaitResult(m_tmdb->tvDetails(1396, u"en"_s));
        QVERIFY(result && !result->has_value());
        QCOMPARE(result->error().code, ErrorCode::ServerError);

        HttpClient::Options options;
        options.timeout = 150ms;
        HttpClient http(*m_network, options);
        TmdbClient slowClient(http, m_tmdb->endpoints());
        slowClient.setApiKey(kKey);
        m_server->setMode(FakeTmdbServer::Mode::Slow);
        m_server->setSlowDelay(1s);
        result = awaitResult(slowClient.tvDetails(1396, u"en"_s));
        QVERIFY(result && !result->has_value());
        QCOMPARE(result->error().code, ErrorCode::Timeout);
    }

    // The fake server's fixture set covers the US-003 table's films and series in both languages (demo library).
    void demoFixtures_data()
    {
        QTest::addColumn<bool>("movie");
        QTest::addColumn<QString>("query");
        QTest::addColumn<int>("id");
        QTest::addColumn<QString>("titleTr");
        QTest::addColumn<QString>("titleEn");
        QTest::addColumn<int>("season"); // series: a season present in the fixtures
        QTest::newRow("Inception") << true << u"Inception"_s << 27205 << u"Başlangıç"_s << u"Inception"_s << 0;
        QTest::newRow("The Matrix") << true << u"The Matrix"_s << 603 << u"Matrix"_s << u"The Matrix"_s << 0;
        QTest::newRow("Blade Runner 2049")
            << true << u"Blade Runner 2049"_s << 335984 << u"Blade Runner 2049"_s << u"Blade Runner 2049"_s << 0;
        QTest::newRow("2001") << true << u"2001 A Space Odyssey"_s << 62 << u"2001: Bir Uzay Destanı"_s
                              << u"2001: A Space Odyssey"_s << 0;
        QTest::newRow("Breaking Bad") << false << u"Breaking Bad"_s << 1396 << u"Breaking Bad"_s << u"Breaking Bad"_s
                                      << 1;
        QTest::newRow("Dark") << false << u"Dark"_s << 70523 << u"Dark"_s << u"Dark"_s << 2;
        QTest::newRow("The Office US") << false << u"The Office US"_s << 2316 << u"The Office"_s << u"The Office"_s
                                       << 2;
        QTest::newRow("Severance") << false << u"Severance"_s << 95396 << u"Severance"_s << u"Severance"_s << 1;
    }

    void demoFixtures()
    {
        QFETCH(bool, movie);
        QFETCH(QString, query);
        QFETCH(int, id);
        QFETCH(QString, titleTr);
        QFETCH(QString, titleEn);
        QFETCH(int, season);
        for (const QString &language : {u"tr"_s, u"en"_s}) {
            const QString expected = language == u"tr"_s ? titleTr : titleEn;
            const auto page = awaitOk(movie ? m_tmdb->searchMovie(query, std::nullopt, language)
                                            : m_tmdb->searchTv(query, std::nullopt, language));
            QVERIFY2(!page.results.isEmpty(), qPrintable(query + u' ' + language));
            QCOMPARE(page.results[0].id, id);
            QCOMPARE(page.results[0].title, expected);
            if (movie) {
                const auto details = awaitOk(m_tmdb->movieDetails(id, language));
                QCOMPARE(details.id, id);
                QCOMPARE(details.title, expected);
                QVERIFY(details.runtime);
                QVERIFY(!details.genres.isEmpty());
            } else {
                const auto details = awaitOk(m_tmdb->tvDetails(id, language));
                QCOMPARE(details.id, id);
                QCOMPARE(details.name, expected);
                const auto seasonDetails = awaitOk(m_tmdb->seasonDetails(id, season, language));
                QCOMPARE(seasonDetails.seasonNumber, season);
                QVERIFY(!seasonDetails.episodes.isEmpty());
            }
        }
    }

    // ------------------------------------------------------------------------------------------------ rate limit
    void atMostTwentyRequestsPerSecond()
    {
        QCOMPARE(m_tmdb->rateLimiter().maxRequests(), 20);
        QCOMPARE(m_tmdb->rateLimiter().window(), 1000ms);

        const qint64 start = m_server->elapsedMs();
        QList<QFuture<TmdbClient::Result<QList<TmdbGenre>>>> futures;
        for (int i = 0; i < 100; ++i) {
            futures.append(m_tmdb->genreList(TmdbMediaKind::Movie, u"en"_s));
        }
        QVERIFY(m_tmdb->rateLimiter().pendingCount() >= 80);
        for (const auto &future : futures) {
            QVERIFY(waitForFuture(future, 20'000));
            QVERIFY(future.result().has_value());
        }
        const auto requests = m_server->requests();
        QCOMPARE(requests.size(), 100);
        const auto arrivedBefore = [&requests](qint64 ms) {
            return std::ranges::count_if(requests, [ms](const auto &r) { return r.receivedMs < ms; });
        };
        QVERIFY2(arrivedBefore(start + 1000) <= 20, qPrintable(QString::number(arrivedBefore(start + 1000))));
        QVERIFY(arrivedBefore(start + 2000) <= 40);
        // And it still makes progress: all 100 within about 5 windows.
        QVERIFY(requests.last().receivedMs - start < 6500);
    }

    // ------------------------------------------------------------------------------------------------ logs
    void logsNeverContainTheKey()
    {
        QLoggingCategory::setFilterRules(u"makara.net.debug=true"_s);
        LogCapture capture;
        // A fresh key is announced (masked), used for successes and failures of every kind.
        m_tmdb->setApiKey(u"abcdef0123456789abcdef012345cafe"_s);
        (void)awaitResult(m_tmdb->validateKey());
        (void)awaitResult(m_tmdb->searchMovie(u"Inception"_s, 2010, u"tr"_s));
        (void)awaitResult(m_tmdb->movieDetails(1, u"tr"_s)); // 404
        m_server->setMode(FakeTmdbServer::Mode::RateLimitOnce);
        (void)awaitResult(m_tmdb->tvDetails(1396, u"tr"_s));
        m_server->setMode(FakeTmdbServer::Mode::InvalidKey);
        (void)awaitResult(m_tmdb->tvDetails(1396, u"tr"_s));
        m_server->setMode(FakeTmdbServer::Mode::Normal);
        m_tmdb->setApiKey(kBearer);
        (void)awaitResult(m_tmdb->movieDetails(1, u"en"_s));
        QLoggingCategory::setFilterRules(QString());

        QVERIFY(capture.size() >= 6);
        for (const auto &message : capture.messages()) {
            QVERIFY2(!message.text.contains(u"abcdef0123456789abcdef012345cafe"_s), qPrintable(message.text));
            QVERIFY2(!message.text.contains(kBearer), qPrintable(message.text));
            QVERIFY2(!message.text.contains(u"eyJhdWQiOiJ0ZXN0In0"_s), qPrintable(message.text));
        }
        // URLs are logged with the masked key (last 4 characters).
        QVERIFY(capture.contains(u"api_key=…cafe"_s));
    }
};

QTEST_GUILESS_MAIN(TestTmdbClient)
#include "tst_tmdb_client.moc"
