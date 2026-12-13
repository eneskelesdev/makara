// SPDX-License-Identifier: GPL-3.0-or-later
// T-013 QA: TmdbClient checked independently of the developer tests. Search text encoding on the wire (Turkish
// letters, '+', '&', '#', '%', spaces) as a form-decoding server reads it; no request at all without a key, for every
// endpoint; only the injected base is contacted; unexpected JSON shapes are ParseError; the 20 requests per second
// limit over every 1 s window (also with 429 retries mixed in); destruction with queued and in-flight requests; key
// hygiene in logs and Error::detail on every failure path for both key kinds; and the fake_services executable
// reached through MAKARA_TMDB_BASE_URL / MAKARA_TMDB_IMAGE_BASE_URL as in CLAUDE.md.
#include "FakeTmdbServer.h"
#include "FutureWait.h"
#include "LogCapture.h"
#include "ScriptedHttpServer.h"
#include "net/HttpClient.h"
#include "net/RateLimiter.h"
#include "net/TmdbClient.h"

#include <QLoggingCategory>
#include <QNetworkAccessManager>
#include <QProcess>
#include <QTcpServer>
#include <QtTest>

#include <algorithm>
#include <cctype>
#include <memory>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {

using Response = ScriptedHttpServer::Response;

const QString kKey = u"test-key-0000"_s;
const QString kLongKey = u"0123456789abcdef0123456789abd00d"_s;
const QString kToken = u"eyJhbGciOiJIUzI1NiJ9.eyJhdWQiOiJxYS10bWRiIn0.qa-tmdb-signature-9c9c"_s;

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
std::expected<T, Error> await(const QFuture<std::expected<T, Error>> &future, int timeoutMs = 20'000)
{
    const auto result = awaitResult(future, timeoutMs);
    if (!result) {
        return std::unexpected(Error{.code = ErrorCode::Unknown, .detail = u"future did not finish"_s});
    }
    return *result;
}

HttpClient::Options fastOptions()
{
    HttpClient::Options options;
    options.timeout = 2s;
    options.backoffBase = 20ms;
    options.retryAfterUnit = 20ms;
    return options;
}

} // namespace

class TestTmdbClientQa : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<ScriptedHttpServer> m_raw;
    std::unique_ptr<QNetworkAccessManager> m_network;
    std::unique_ptr<HttpClient> m_http;
    std::unique_ptr<TmdbClient> m_tmdb; // against m_raw

    QUrl rawApiBase() const { return QUrl(QString::fromLatin1(m_raw->base()) + u"/tmdb/3"_s); }
    QUrl rawImageBase() const { return QUrl(QString::fromLatin1(m_raw->base()) + u"/tmdb-img/"_s); }

private slots:
    void init()
    {
        m_raw = std::make_unique<ScriptedHttpServer>();
        QVERIFY(m_raw->listen());
        m_raw->setHandler(
            [](const auto &, int) { return ScriptedHttpServer::json(200, R"({"page":1,"results":[]})"); });
        m_network = std::make_unique<QNetworkAccessManager>();
        m_http = std::make_unique<HttpClient>(*m_network, fastOptions());
        m_tmdb = std::make_unique<TmdbClient>(
            *m_http, TmdbClient::Endpoints{.apiBase = rawApiBase(), .imageBase = rawImageBase()});
        m_tmdb->setApiKey(kKey);
    }

    void cleanup()
    {
        m_tmdb.reset();
        m_http.reset();
        m_network.reset();
        m_raw.reset();
        QLoggingCategory::setFilterRules(QString());
    }

    // ------------------------------------------------------------------------------------------------ encoding
    void searchTextArrivesIntact_data()
    {
        QTest::addColumn<bool>("bearer"); // v4 token (header; query kept) or v3 key (api_key item; query rebuilt)
        QTest::addColumn<QString>("query");
        QTest::addColumn<QString>("expected"); // what the server reads (form decoding: '+' = space)
        for (const bool bearer : {false, true}) {
            const char *kind = bearer ? "bearer" : "api_key";
            QTest::addRow("%s turkish", kind)
                << bearer << u"Şeytan İçin Ağla ğüşıöçĞÜŞİÖÇ"_s << u"Şeytan İçin Ağla ğüşıöçĞÜŞİÖÇ"_s;
            QTest::addRow("%s plus", kind) << bearer << u"C++ a+b"_s << u"C++ a+b"_s;
            QTest::addRow("%s ampersand", kind) << bearer << u"Tom & Jerry&x=1"_s << u"Tom & Jerry&x=1"_s;
            QTest::addRow("%s hash", kind) << bearer << u"#1 Cheerleader Camp"_s << u"#1 Cheerleader Camp"_s;
            QTest::addRow("%s spaces trimmed", kind) << bearer << u"  Blade   Runner  "_s << u"Blade   Runner"_s;
            QTest::addRow("%s percent", kind) << bearer << u"100% Wolf"_s << u"100% Wolf"_s;
            QTest::addRow("%s percent hex", kind) << bearer << u"50%41 off %2B"_s << u"50%41 off %2B"_s;
            QTest::addRow("%s reserved", kind)
                << bearer << u"a/b?c=d;e,f:g@h$i!j'k(l)m*n"_s << u"a/b?c=d;e,f:g@h$i!j'k(l)m*n"_s;
            QTest::addRow("%s accents", kind) << bearer << u"Amélie Ça Va Ñandú"_s << u"Amélie Ça Va Ñandú"_s;
            QTest::addRow("%s quotes", kind) << bearer << u"\"Quoted\" <tag>"_s << u"\"Quoted\" <tag>"_s;
        }
    }

    void searchTextArrivesIntact()
    {
        QFETCH(QString, query);
        QFETCH(QString, expected);
        QFETCH(bool, bearer);
        {
            const QString key = bearer ? kToken : kKey;
            m_tmdb->setApiKey(key);
            const qsizetype before = m_raw->requestCount();
            QVERIFY(await(m_tmdb->searchMovie(query, std::nullopt, u"tr"_s)));
            QVERIFY(await(m_tmdb->searchTv(query, 2020, u"en"_s)));
            QCOMPARE(m_raw->requestCount(), before + 2);
            for (qsizetype i = before; i < m_raw->requestCount(); ++i) {
                const auto &request = m_raw->requests()[i];
                const char *kind = key == kKey ? "api_key" : "bearer";
                QVERIFY2(!request.target.contains('#'), request.target.constData()); // a fragment would cut the query
                QVERIFY2(request.formValue("query") == expected,
                         qPrintable(u"%1: server read [%2], sent %3"_s.arg(QLatin1StringView(kind),
                                                                           request.formValue("query"),
                                                                           QString::fromLatin1(request.target))));
                QCOMPARE(request.formValue("include_adult"), u"false"_s);
            }
            QCOMPARE(m_raw->requests()[before].formValue("language"), u"tr-TR"_s);
            QCOMPARE(m_raw->requests()[before + 1].formValue("first_air_date_year"), u"2020"_s);
        }
    }

    // Fix round 1 regression: the query string is now built in one pass. Every endpoint, both key kinds: the exact
    // ordered parameter list on the wire, every value strictly percent-encoded (only unreserved bytes or %XX, so no
    // bare '+', ',', '&', '#'), the path (season number as a path segment) under the injected base prefix.
    void everyEndpointSendsExactParameters_data()
    {
        QTest::addColumn<bool>("bearer");
        QTest::addColumn<int>("endpoint");
        QTest::addColumn<QString>("language");
        QTest::addColumn<QString>("path");
        QTest::addColumn<QStringList>("params"); // name=value, decoded, in order (api_key excluded)
        const QStringList langs{u"tr"_s, u"en"_s, u""_s, u"pt-BR"_s, u"de"_s};
        const QStringList tags{u"tr-TR"_s, u"en-US"_s, u"en-US"_s, u"pt-BR"_s, u"de-DE"_s};
        const QStringList images{u"tr,null,en"_s, u"en,null"_s, u"en,null"_s, u"pt,null,en"_s, u"de,null,en"_s};
        for (const bool bearer : {false, true}) {
            const char *kind = bearer ? "bearer" : "api_key";
            for (qsizetype i = 0; i < langs.size(); ++i) {
                const QString &lang = langs[i];
                const QString tag = tags[i];
                const QByteArray l = lang.isEmpty() ? QByteArray("empty") : lang.toLatin1();
                QTest::addRow("%s %s searchMovie", kind, l.constData())
                    << bearer << 0 << lang << u"/tmdb/3/search/movie"_s
                    << QStringList{u"query=Inception"_s, u"include_adult=false"_s, u"language="_s + tag,
                                   u"year=2010"_s};
                QTest::addRow("%s %s searchTv", kind, l.constData())
                    << bearer << 1 << lang << u"/tmdb/3/search/tv"_s
                    << QStringList{u"query=Dark"_s, u"include_adult=false"_s, u"language="_s + tag,
                                   u"first_air_date_year=2017"_s};
                QTest::addRow("%s %s searchMovie no year", kind, l.constData())
                    << bearer << 2 << lang << u"/tmdb/3/search/movie"_s
                    << QStringList{u"query=Inception"_s, u"include_adult=false"_s, u"language="_s + tag};
                QTest::addRow("%s %s movieDetails", kind, l.constData())
                    << bearer << 3 << lang << u"/tmdb/3/movie/27205"_s
                    << QStringList{u"language="_s + tag, u"append_to_response=images"_s,
                                   u"include_image_language="_s + images[i]};
                QTest::addRow("%s %s tvDetails", kind, l.constData())
                    << bearer << 4 << lang << u"/tmdb/3/tv/1396"_s
                    << QStringList{u"language="_s + tag, u"append_to_response=images"_s,
                                   u"include_image_language="_s + images[i]};
                QTest::addRow("%s %s seasonDetails", kind, l.constData())
                    << bearer << 5 << lang << u"/tmdb/3/tv/1396/season/2"_s << QStringList{u"language="_s + tag};
                QTest::addRow("%s %s season 0 (specials)", kind, l.constData())
                    << bearer << 6 << lang << u"/tmdb/3/tv/1396/season/0"_s << QStringList{u"language="_s + tag};
                QTest::addRow("%s %s genre movie", kind, l.constData())
                    << bearer << 7 << lang << u"/tmdb/3/genre/movie/list"_s << QStringList{u"language="_s + tag};
                QTest::addRow("%s %s genre tv", kind, l.constData())
                    << bearer << 8 << lang << u"/tmdb/3/genre/tv/list"_s << QStringList{u"language="_s + tag};
            }
            QTest::addRow("%s authentication", kind)
                << bearer << 9 << QString() << u"/tmdb/3/authentication"_s << QStringList{};
            QTest::addRow("%s year 0 and negative are omitted", kind)
                << bearer << 10 << u"en"_s << u"/tmdb/3/search/tv"_s
                << QStringList{u"query=x"_s, u"include_adult=false"_s, u"language=en-US"_s};
            QTest::addRow("%s language injection stays one value", kind)
                << bearer << 11 << u"en&api_key=evil#x"_s << u"/tmdb/3/genre/tv/list"_s
                << QStringList{u"language=en&api_key=evil#x-EN&API_KEY=EVIL#X"_s};
        }
    }

    void everyEndpointSendsExactParameters()
    {
        QFETCH(bool, bearer);
        QFETCH(int, endpoint);
        QFETCH(QString, language);
        QFETCH(QString, path);
        QFETCH(QStringList, params);
        m_tmdb->setApiKey(bearer ? kToken : kKey);
        m_raw->setHandler([](const auto &, int) { return ScriptedHttpServer::json(200, "{}"); });
        switch (endpoint) {
        case 0:
            (void)await(m_tmdb->searchMovie(u"Inception"_s, 2010, language));
            break;
        case 1:
            (void)await(m_tmdb->searchTv(u"Dark"_s, 2017, language));
            break;
        case 2:
            (void)await(m_tmdb->searchMovie(u"Inception"_s, std::nullopt, language));
            break;
        case 3:
            (void)await(m_tmdb->movieDetails(27205, language));
            break;
        case 4:
            (void)await(m_tmdb->tvDetails(1396, language));
            break;
        case 5:
            (void)await(m_tmdb->seasonDetails(1396, 2, language));
            break;
        case 6:
            (void)await(m_tmdb->seasonDetails(1396, 0, language));
            break;
        case 7:
            (void)await(m_tmdb->genreList(TmdbMediaKind::Movie, language));
            break;
        case 8:
            (void)await(m_tmdb->genreList(TmdbMediaKind::Tv, language));
            break;
        case 9:
            (void)awaitResult(m_tmdb->validateKey());
            break;
        case 10:
            (void)await(m_tmdb->searchTv(u"x"_s, 0, language));
            (void)await(m_tmdb->searchMovie(u"x"_s, -1, language)); // checked: no "year" either
            break;
        case 11:
            (void)await(m_tmdb->genreList(TmdbMediaKind::Tv, language));
            break;
        default:
            QFAIL("unknown endpoint");
        }
        QVERIFY(m_raw->requestCount() >= 1);
        const auto &request = m_raw->requests().first();
        QCOMPARE(QString::fromLatin1(request.path()), path);
        if (endpoint == 10) {
            QVERIFY(!m_raw->requests().last().rawQuery().contains("year"));
        }

        QStringList expected = params;
        if (!bearer) {
            expected.prepend(u"api_key="_s + kKey);
            QVERIFY(request.header("Authorization").isEmpty());
        } else {
            QCOMPARE(request.header("Authorization"), "Bearer " + kToken.toUtf8());
        }
        const QByteArray raw = request.rawQuery();
        QStringList sent;
        if (!raw.isEmpty()) {
            for (const QByteArray &pair : raw.split('&')) {
                const qsizetype eq = pair.indexOf('=');
                QVERIFY2(eq > 0, raw.constData());
                for (const QByteArray &part : {pair.left(eq), pair.mid(eq + 1)}) {
                    for (qsizetype i = 0; i < part.size(); ++i) {
                        const char c = part[i];
                        if (c == '%') {
                            QVERIFY2(i + 2 < part.size(), raw.constData()); // two hex digits follow
                            QVERIFY2(QByteArray("0123456789ABCDEF").contains(part.at(i + 1)) &&
                                         QByteArray("0123456789ABCDEF").contains(part.at(i + 2)),
                                     raw.constData());
                            i += 2;
                            continue;
                        }
                        const bool unreserved =
                            std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '.' || c == '_' || c == '~';
                        QVERIFY2(unreserved, qPrintable(u"byte '%1' not encoded in %2"_s.arg(QChar::fromLatin1(c))
                                                            .arg(QString::fromLatin1(raw))));
                    }
                }
                sent.append(QString::fromUtf8(QByteArray::fromPercentEncoding(pair.left(eq))) + u'=' +
                            QString::fromUtf8(QByteArray::fromPercentEncoding(pair.mid(eq + 1))));
            }
        }
        QCOMPARE(sent, expected);
    }

    // Unicode beyond the BMP (emoji, surrogate pairs), combining marks, control-ish characters, an empty / blank
    // query and a very long one: the server reads exactly the (trimmed) text, both key kinds.
    void searchTextEdgeCases_data()
    {
        QTest::addColumn<bool>("bearer");
        QTest::addColumn<QString>("query");
        QTest::addColumn<QString>("expected");
        QString longTurkish;
        for (int i = 0; i < 400; ++i) {
            longTurkish += u"Şğİ+ı %"_s;
        }
        longTurkish = longTurkish.trimmed();
        for (const bool bearer : {false, true}) {
            const char *kind = bearer ? "bearer" : "api_key";
            QTest::addRow("%s emoji", kind)
                << bearer << u"🎬 Film 😀 👨‍👩‍👧"_s << u"🎬 Film 😀 👨‍👩‍👧"_s;
            QTest::addRow("%s combining", kind) << bearer << u"Amélie İ"_s << u"Amélie İ"_s;
            QTest::addRow("%s cjk", kind) << bearer << u"千と千尋の神隠し"_s << u"千と千尋の神隠し"_s;
            QTest::addRow("%s tab newline inside", kind) << bearer << u"a\tb\nc"_s << u"a\tb\nc"_s;
            QTest::addRow("%s equals and semicolon", kind) << bearer << u"a=b;c==d&&"_s << u"a=b;c==d&&"_s;
            QTest::addRow("%s literal %%2C and %%20", kind) << bearer << u"x%2Cy%20z"_s << u"x%2Cy%20z"_s;
            QTest::addRow("%s backslash and brackets", kind) << bearer << u"a\\b[c]{d}|e^`"_s << u"a\\b[c]{d}|e^`"_s;
            QTest::addRow("%s empty", kind) << bearer << QString() << QString();
            QTest::addRow("%s blank", kind) << bearer << u"   "_s << QString();
            QTest::addRow("%s long 2800 chars", kind) << bearer << longTurkish << longTurkish;
        }
    }

    void searchTextEdgeCases()
    {
        QFETCH(bool, bearer);
        QFETCH(QString, query);
        QFETCH(QString, expected);
        m_tmdb->setApiKey(bearer ? kToken : kKey);
        const auto page = await(m_tmdb->searchMovie(query, 1999, u"tr"_s));
        QVERIFY2(page, qPrintable(page ? QString() : page.error().detail));
        QCOMPARE(m_raw->requestCount(), 1);
        const auto &request = m_raw->requests().first();
        QVERIFY(!request.rawQuery().contains('+'));
        QCOMPARE(request.formValue("query"), expected);
        QCOMPARE(request.formValue("year"), u"1999"_s);
        QCOMPARE(request.formValue("language"), u"tr-TR"_s);
        if (!bearer) {
            QCOMPARE(request.formValue("api_key"), kKey);
        }
    }

    // The FakeTmdbServer (QUrlQuery-based, as used by every developer test) still matches routes now that
    // include_image_language commas travel as %2C and query text is strictly encoded.
    void fakeServerStillMatchesStrictEncoding()
    {
        FakeTmdbServer server;
        QVERIFY(server.listen());
        for (const QString &key : {kKey, kToken}) {
            TmdbClient tmdb(*m_http,
                            TmdbClient::Endpoints{.apiBase = server.apiBaseUrl(), .imageBase = server.imageBaseUrl()});
            tmdb.setApiKey(key);
            const auto details = await(tmdb.movieDetails(27205, u"tr"_s));
            QVERIFY2(details, qPrintable(details ? QString() : details.error().detail));
            QVERIFY(!details->images.posters.isEmpty());
            const auto tv = await(tmdb.tvDetails(1396, u"en"_s));
            QVERIFY(tv);
            const auto season = await(tmdb.seasonDetails(1396, 1, u"tr"_s));
            QVERIFY(season && !season->episodes.isEmpty());
            const auto search = await(tmdb.searchTv(u"The Office US"_s, std::nullopt, u"en"_s));
            QVERIFY(search && !search->results.isEmpty());
            const auto recorded = server.requests();
            const auto movie =
                std::ranges::find_if(recorded, [](const auto &r) { return r.path.endsWith(u"/movie/27205"_s); });
            QVERIFY(movie != recorded.end());
            QCOMPARE(movie->query.queryItemValue(u"include_image_language"_s, QUrl::FullyDecoded), u"tr,null,en"_s);
            QCOMPARE(recorded.last().query.queryItemValue(u"query"_s, QUrl::FullyDecoded), u"The Office US"_s);
        }
    }

    // Base URL variants: the path prefix is kept with or without a trailing slash (also on the image base), a host
    // without a path works, and nothing is sent to any other path.
    void baseUrlVariants_data()
    {
        QTest::addColumn<QString>("apiSuffix");
        QTest::addColumn<QString>("expectedPrefix");
        QTest::newRow("no slash") << u"/tmdb/3"_s << u"/tmdb/3/"_s;
        QTest::newRow("slash") << u"/tmdb/3/"_s << u"/tmdb/3/"_s;
        QTest::newRow("host only") << QString() << u"/"_s;
        QTest::newRow("host slash") << u"/"_s << u"/"_s;
        QTest::newRow("deep prefix") << u"/proxy/v1/tmdb/3"_s << u"/proxy/v1/tmdb/3/"_s;
    }

    void baseUrlVariants()
    {
        QFETCH(QString, apiSuffix);
        QFETCH(QString, expectedPrefix);
        const QString host = QString::fromLatin1(m_raw->base());
        for (const QString &imageSuffix : {u"/tmdb-img"_s, u"/tmdb-img/"_s}) {
            TmdbClient tmdb(*m_http, TmdbClient::Endpoints{.apiBase = QUrl(host + apiSuffix),
                                                           .imageBase = QUrl(host + imageSuffix)});
            tmdb.setApiKey(kKey);
            const qsizetype before = m_raw->requestCount();
            (void)await(tmdb.seasonDetails(1396, 3, u"tr"_s));
            (void)await(tmdb.searchMovie(u"x"_s, std::nullopt, u"en"_s));
            QCOMPARE(m_raw->requestCount(), before + 2);
            QCOMPARE(QString::fromLatin1(m_raw->requests()[before].path()), expectedPrefix + u"tv/1396/season/3"_s);
            QCOMPARE(QString::fromLatin1(m_raw->requests()[before + 1].path()), expectedPrefix + u"search/movie"_s);
            QCOMPARE(tmdb.imageUrl(u"/p.jpg"_s, u"w342"_s).path(), u"/tmdb-img/w342/p.jpg"_s);
            QCOMPARE(tmdb.imageUrl(u"p.jpg"_s, u"original"_s).path(), u"/tmdb-img/original/p.jpg"_s);
        }
    }

    // A base URL carrying its own query (e.g. a proxy token): documents what happens to it. Not required by T-013
    // (production and fake bases have none); the check is that the client's own parameters stay intact and the
    // api_key is not duplicated.
    void baseUrlWithOwnQuery()
    {
        const QString host = QString::fromLatin1(m_raw->base());
        TmdbClient tmdb(*m_http, TmdbClient::Endpoints{.apiBase = QUrl(host + u"/tmdb/3?proxy=1"_s),
                                                       .imageBase = QUrl(host + u"/tmdb-img/"_s)});
        tmdb.setApiKey(kKey);
        (void)await(tmdb.genreList(TmdbMediaKind::Movie, u"tr"_s));
        QCOMPARE(m_raw->requestCount(), 1);
        const auto &request = m_raw->requests().first();
        qInfo("base query ?proxy=1 -> request target %s", request.target.constData());
        QCOMPARE(request.path(), QByteArray("/tmdb/3/genre/movie/list"));
        QCOMPARE(request.formValue("language"), u"tr-TR"_s);
        QCOMPARE(request.rawQuery().count("api_key="), 1);
    }

    // Odd v3 keys (characters that need encoding) still reach the server intact and never appear in logs.
    void unusualKeyIsEncodedAndRedacted()
    {
        const QString odd = u"ab+cd/ef=gh&ij%kl ğ#mn-wxyz"_s;
        QLoggingCategory::setFilterRules(u"makara.net.debug=true"_s);
        LogCapture capture;
        m_tmdb->setApiKey(odd);
        (void)await(m_tmdb->searchMovie(u"x"_s, std::nullopt, u"en"_s));
        m_raw->setHandler([](const auto &, int) { return ScriptedHttpServer::json(500, "{}"); });
        const auto failed = await(m_tmdb->movieDetails(1, u"en"_s));
        QLoggingCategory::setFilterRules(QString());
        QCOMPARE(m_raw->requestCount(), 2);
        QCOMPARE(m_raw->requests().first().formValue("api_key"), odd);
        QVERIFY(!failed);
        const QStringList forbidden{odd, QString::fromLatin1(QUrl::toPercentEncoding(odd)), odd.left(odd.size() - 4),
                                    u"ab+cd"_s, u"ab%2Bcd"_s};
        for (const QString &secret : forbidden) {
            QVERIFY2(!failed.error().detail.contains(secret), qPrintable(failed.error().detail));
            for (const auto &message : capture.messages()) {
                QVERIFY2(!message.text.contains(secret), qPrintable(message.text));
            }
        }
        QVERIFY(capture.contains(u"…wxyz"_s));
    }

    // ------------------------------------------------------------------------------------------------ no key
    void noKeyNoRequestForAnyEndpoint()
    {
        for (const QString &key : {QString(), u"   "_s, u"\t\n"_s}) {
            m_tmdb->setApiKey(key);
            QVERIFY(!m_tmdb->hasApiKey());
            QCOMPARE(awaitResult(m_tmdb->validateKey()), TmdbKeyStatus::Invalid);
            const QList<ErrorCode> codes{
                await(m_tmdb->searchMovie(u"Inception"_s, 2010, u"tr"_s)).error().code,
                await(m_tmdb->searchTv(u"Dark"_s, std::nullopt, u"en"_s)).error().code,
                await(m_tmdb->movieDetails(27205, u"tr"_s)).error().code,
                await(m_tmdb->tvDetails(1396, u"tr"_s)).error().code,
                await(m_tmdb->seasonDetails(1396, 1, u"tr"_s)).error().code,
                await(m_tmdb->genreList(TmdbMediaKind::Movie, u"tr"_s)).error().code,
                await(m_tmdb->genreList(TmdbMediaKind::Tv, u"en"_s)).error().code,
            };
            for (const ErrorCode code : codes) {
                QCOMPARE(code, ErrorCode::Unauthorized);
            }
        }
        QTest::qWait(100);
        QCOMPARE(m_raw->requestCount(), 0);
    }

    // ------------------------------------------------------------------------------------------------ base URL
    void onlyTheInjectedBaseIsContacted()
    {
        m_raw->setHandler([](const auto &, int) { return ScriptedHttpServer::json(404, R"({"status_code":34})"); });
        (void)await(m_tmdb->searchMovie(u"x"_s, 1999, u"tr"_s));
        (void)await(m_tmdb->searchTv(u"x"_s, 1999, u"tr"_s));
        (void)await(m_tmdb->movieDetails(1, u"tr"_s));
        (void)await(m_tmdb->tvDetails(2, u"tr"_s));
        (void)await(m_tmdb->seasonDetails(2, 3, u"tr"_s));
        (void)await(m_tmdb->genreList(TmdbMediaKind::Movie, u"tr"_s));
        (void)awaitResult(m_tmdb->validateKey());
        (void)await(
            m_http->get(HttpRequest{.url = m_tmdb->imageUrl(u"/p.jpg"_s, u"w342"_s), .headers = {}, .secrets = {}}));
        const QStringList expectedPaths{u"/tmdb/3/search/movie"_s,   u"/tmdb/3/search/tv"_s,
                                        u"/tmdb/3/movie/1"_s,        u"/tmdb/3/tv/2"_s,
                                        u"/tmdb/3/tv/2/season/3"_s,  u"/tmdb/3/genre/movie/list"_s,
                                        u"/tmdb/3/authentication"_s, u"/tmdb-img/w342/p.jpg"_s};
        QCOMPARE(m_raw->requestCount(), expectedPaths.size());
        for (int i = 0; i < expectedPaths.size(); ++i) {
            QCOMPARE(QString::fromLatin1(m_raw->requests()[i].path()), expectedPaths[i]);
            QCOMPARE(m_raw->requests()[i].header("Host"), QByteArray("127.0.0.1:") + QByteArray::number(m_raw->port()));
        }
        // A base with a trailing slash or without one gives the same URLs.
        TmdbClient slash(*m_http, TmdbClient::Endpoints{.apiBase = QUrl(rawApiBase().toString() + u'/'),
                                                        .imageBase = rawImageBase()});
        slash.setApiKey(kKey);
        (void)await(slash.genreList(TmdbMediaKind::Tv, u"en"_s));
        QCOMPARE(QString::fromLatin1(m_raw->requests().last().path()), u"/tmdb/3/genre/tv/list"_s);
    }

    void environmentOverridesWithTrailingSlashAndGarbage()
    {
        qputenv("MAKARA_TMDB_BASE_URL", "  http://127.0.0.1:8099/tmdb/3/  ");
        qputenv("MAKARA_TMDB_IMAGE_BASE_URL", "ftp//broken");
        const auto endpoints = TmdbClient::Endpoints::fromEnvironment();
        qunsetenv("MAKARA_TMDB_BASE_URL");
        qunsetenv("MAKARA_TMDB_IMAGE_BASE_URL");
        QCOMPARE(endpoints.apiBase.host(), u"127.0.0.1"_s);
        QCOMPARE(endpoints.apiBase.port(), 8099);
        QCOMPARE(endpoints.imageBase, TmdbClient::Endpoints::production().imageBase); // invalid -> production
    }

    // ------------------------------------------------------------------------------------------------ JSON shapes
    void unexpectedJsonShapeIsParseError_data()
    {
        QTest::addColumn<QByteArray>("body");
        QTest::newRow("empty body") << QByteArray();
        QTest::newRow("empty object") << QByteArray("{}");
        QTest::newRow("array") << QByteArray("[]");
        QTest::newRow("wrong types") << QByteArray(R"({"id":"27205","results":"none","genres":5,"episodes":{}})");
        QTest::newRow("html") << QByteArray("<!doctype html><p>maintenance</p>");
    }

    void unexpectedJsonShapeIsParseError()
    {
        QFETCH(QByteArray, body);
        m_raw->setHandler([body](const auto &, int) { return ScriptedHttpServer::json(200, body); });
        QCOMPARE(await(m_tmdb->searchMovie(u"x"_s, std::nullopt, u"en"_s)).error().code, ErrorCode::ParseError);
        QCOMPARE(await(m_tmdb->searchTv(u"x"_s, std::nullopt, u"en"_s)).error().code, ErrorCode::ParseError);
        QCOMPARE(await(m_tmdb->movieDetails(1, u"en"_s)).error().code, ErrorCode::ParseError);
        QCOMPARE(await(m_tmdb->tvDetails(1, u"en"_s)).error().code, ErrorCode::ParseError);
        QCOMPARE(await(m_tmdb->seasonDetails(1, 1, u"en"_s)).error().code, ErrorCode::ParseError);
        QCOMPARE(await(m_tmdb->genreList(TmdbMediaKind::Movie, u"en"_s)).error().code, ErrorCode::ParseError);
        // validateKey has no error channel: not TMDB's answer -> NetworkUnavailable (never Valid).
        QCOMPARE(awaitResult(m_tmdb->validateKey()), TmdbKeyStatus::NetworkUnavailable);
    }

    void validateKeyStatuses()
    {
        int status = 200;
        QByteArray body = R"({"success":true,"status_code":1})";
        m_raw->setHandler([&](const auto &, int) { return ScriptedHttpServer::json(status, body); });
        QCOMPARE(awaitResult(m_tmdb->validateKey()), TmdbKeyStatus::Valid);
        body = R"({"success":false,"status_code":7})";
        QCOMPARE(awaitResult(m_tmdb->validateKey()), TmdbKeyStatus::Invalid);
        status = 401;
        QCOMPARE(awaitResult(m_tmdb->validateKey()), TmdbKeyStatus::Invalid);
        status = 403;
        QCOMPARE(awaitResult(m_tmdb->validateKey()), TmdbKeyStatus::Invalid);
        status = 503;
        QCOMPARE(awaitResult(m_tmdb->validateKey()), TmdbKeyStatus::NetworkUnavailable);
        status = 404;
        QCOMPARE(awaitResult(m_tmdb->validateKey()), TmdbKeyStatus::NetworkUnavailable);
        status = 429; // still 429 after every retry
        QCOMPARE(awaitResult(m_tmdb->validateKey()), TmdbKeyStatus::NetworkUnavailable);
        m_raw->setHandler([](const auto &, int) { return Response{.action = Response::Action::Hang}; });
        HttpClient::Options options = fastOptions();
        options.timeout = 200ms;
        HttpClient http(*m_network, options);
        TmdbClient slow(http, m_tmdb->endpoints());
        slow.setApiKey(kKey);
        QCOMPARE(awaitResult(slow.validateKey()), TmdbKeyStatus::NetworkUnavailable);
    }

    // ------------------------------------------------------------------------------------------------ rate limit
    void everyOneSecondWindowHasAtMostTwenty()
    {
        FakeTmdbServer server;
        QVERIFY(server.listen());
        TmdbClient tmdb(*m_http,
                        TmdbClient::Endpoints{.apiBase = server.apiBaseUrl(), .imageBase = server.imageBaseUrl()});
        tmdb.setApiKey(kKey);
        server.setRateLimitedRequests(5); // retries share the budget
        server.setRetryAfter(0);
        QList<QFuture<TmdbClient::Result<TmdbSearchPage>>> futures;
        for (int i = 0; i < 70; ++i) {
            futures.append(i % 2 == 0 ? tmdb.searchMovie(u"Inception"_s, std::nullopt, u"en"_s)
                                      : tmdb.searchTv(u"Dark"_s, std::nullopt, u"tr"_s));
        }
        for (const auto &future : futures) {
            QVERIFY(waitForFuture(future, 30'000));
            QVERIFY(future.result().has_value());
        }
        auto requests = server.requests();
        QCOMPARE(requests.size(), 75);
        // The limiter counts at release; arrivals lag by connection setup (the very first one ~60 ms on a fresh
        // connection pool, QNAM runs 6 connections per host), so allow 150 ms of arrival jitter.
        for (qsizetype i = 0; i + 20 < requests.size(); ++i) {
            const qint64 span = requests[i + 20].receivedMs - requests[i].receivedMs;
            QVERIFY2(span >= 1000 - 150, qPrintable(u"21 requests within %1 ms (from #%2)"_s.arg(span).arg(i)));
        }
    }

    // ------------------------------------------------------------------------------------------------ teardown
    void destroyTmdbClientWithQueuedRequests()
    {
        FakeTmdbServer server;
        QVERIFY(server.listen());
        auto tmdb = std::make_unique<TmdbClient>(
            *m_http, TmdbClient::Endpoints{.apiBase = server.apiBaseUrl(), .imageBase = server.imageBaseUrl()});
        tmdb->setApiKey(kKey);
        QList<QFuture<TmdbClient::Result<QList<TmdbGenre>>>> futures;
        for (int i = 0; i < 60; ++i) {
            futures.append(tmdb->genreList(TmdbMediaKind::Movie, u"en"_s));
        }
        tmdb.reset();
        for (const auto &future : futures) {
            QTRY_VERIFY(future.isFinished());
        }
        QTest::qWait(1500);
        QVERIFY2(server.requestCount() <= 20, qPrintable(QString::number(server.requestCount())));
        QVERIFY(std::ranges::all_of(futures, [](const auto &f) { return f.isCanceled() || f.resultCount() == 1; }));
    }

    void destroyHttpClientBeforeTmdbClient()
    {
        // Wrong order on purpose (AppContext does it right): queued and in-flight requests must not crash.
        FakeTmdbServer server;
        QVERIFY(server.listen());
        server.setMode(FakeTmdbServer::Mode::Slow);
        server.setSlowDelay(300ms);
        auto http = std::make_unique<HttpClient>(*m_network, fastOptions());
        TmdbClient tmdb(*http,
                        TmdbClient::Endpoints{.apiBase = server.apiBaseUrl(), .imageBase = server.imageBaseUrl()});
        tmdb.setApiKey(kKey);
        QList<QFuture<TmdbClient::Result<TmdbTvDetails>>> futures;
        for (int i = 0; i < 30; ++i) {
            futures.append(tmdb.tvDetails(1396, u"en"_s));
        }
        QTRY_VERIFY(server.requestCount() >= 1);
        http.reset();
        QTest::qWait(1500); // the limiter releases the queue: its callbacks must be dropped
        for (const auto &future : futures) {
            QVERIFY(future.isFinished());
            QVERIFY(future.isCanceled());
        }
        QCOMPARE(tmdb.rateLimiter().pendingCount(), 0);
        QVERIFY(server.requestCount() <= 20);
    }

    // ------------------------------------------------------------------------------------------------ secrets
    void keyNeverInLogsOrErrors()
    {
        QLoggingCategory::setFilterRules(u"makara.net.debug=true"_s);
        LogCapture capture;
        QList<Error> errors;
        m_raw->setHandler([](const ScriptedHttpServer::Request &request, int) {
            const QByteArray path = request.path();
            if (path.endsWith("/tv/1")) {
                return ScriptedHttpServer::json(401, R"({"status_code":7})");
            }
            if (path.endsWith("/tv/2")) {
                return ScriptedHttpServer::json(429, "{}", {{"Retry-After", "0"}});
            }
            if (path.endsWith("/tv/3")) {
                return ScriptedHttpServer::json(500, "{}");
            }
            if (path.endsWith("/tv/4")) {
                return ScriptedHttpServer::json(200, "not json " + request.target);
            }
            if (path.endsWith("/tv/5")) {
                return Response{.action = Response::Action::Hang};
            }
            if (path.endsWith("/tv/6")) {
                return Response{.action = Response::Action::Close};
            }
            return ScriptedHttpServer::json(404, R"({"status_code":34})");
        });
        HttpClient::Options options = fastOptions();
        options.timeout = 250ms;
        HttpClient http(*m_network, options);
        TmdbClient tmdb(http, m_tmdb->endpoints());
        const QUrl dead(u"http://127.0.0.1:%1/tmdb/3"_s.arg(closedPort()));
        TmdbClient offline(http, TmdbClient::Endpoints{.apiBase = dead, .imageBase = dead});
        for (const QString &key : {kLongKey, kToken}) {
            tmdb.setApiKey(key);
            offline.setApiKey(key);
            for (int id = 0; id <= 6; ++id) {
                if (auto r = await(tmdb.tvDetails(id, u"tr"_s)); !r) {
                    errors.append(r.error());
                }
            }
            if (auto r = await(tmdb.searchMovie(u"Başlangıç + #1"_s, 2010, u"tr"_s)); !r) {
                errors.append(r.error());
            }
            if (auto r = await(offline.genreList(TmdbMediaKind::Tv, u"tr"_s)); !r) {
                errors.append(r.error());
            }
            (void)awaitResult(tmdb.validateKey());
        }
        QLoggingCategory::setFilterRules(QString());

        QVERIFY(errors.size() >= 16);
        const QStringList forbidden{kLongKey, kLongKey.left(kLongKey.size() - 4), kToken, kToken.section(u'.', 1, 1),
                                    kToken.section(u'.', 2)};
        for (const Error &error : std::as_const(errors)) {
            for (const QString &secret : forbidden) {
                QVERIFY2(!error.detail.contains(secret), qPrintable(error.detail));
            }
        }
        for (const auto &message : capture.messages()) {
            for (const QString &secret : forbidden) {
                QVERIFY2(!message.text.contains(secret), qPrintable(message.text));
            }
        }
        QVERIFY(capture.contains(u"api_key=…d00d"_s));
        QVERIFY(capture.contains(u"…9c9c"_s)); // the token announced masked
    }

    // ------------------------------------------------------------------------------------------------ fake_services
    void fakeServicesThroughEnvironment()
    {
        QProcess process;
        process.setProgram(QStringLiteral(MAKARA_FAKE_SERVICES));
        process.setArguments({u"--port"_s, u"0"_s});
        process.start();
        QVERIFY2(process.waitForStarted(5000), qPrintable(process.errorString()));
        QByteArray output;
        QVERIFY(QTest::qWaitFor(
            [&] {
                output += process.readAllStandardOutput();
                return output.contains("MAKARA_TMDB_IMAGE_BASE_URL=") && output.endsWith('\n');
            },
            10'000));
        const QString text = QString::fromUtf8(output);
        const auto api = QRegularExpression(u"MAKARA_TMDB_BASE_URL=(\\S+)"_s).match(text);
        const auto image = QRegularExpression(u"MAKARA_TMDB_IMAGE_BASE_URL=(\\S+)"_s).match(text);
        QVERIFY(api.hasMatch() && image.hasMatch());
        qputenv("MAKARA_TMDB_BASE_URL", api.captured(1).toUtf8());
        qputenv("MAKARA_TMDB_IMAGE_BASE_URL", image.captured(1).toUtf8());
        const auto endpoints = TmdbClient::Endpoints::fromEnvironment();
        qunsetenv("MAKARA_TMDB_BASE_URL");
        qunsetenv("MAKARA_TMDB_IMAGE_BASE_URL");

        TmdbClient tmdb(*m_http, endpoints);
        tmdb.setApiKey(kKey);
        QCOMPARE(awaitResult(tmdb.validateKey()), TmdbKeyStatus::Valid);
        const auto page = await(tmdb.searchMovie(u"Inception"_s, 2010, u"tr"_s));
        QVERIFY(page && !page->results.isEmpty());
        QCOMPARE(page->results.first().title, u"Başlangıç"_s);
        const auto details = await(tmdb.movieDetails(27205, u"tr"_s));
        QVERIFY(details);
        QVERIFY(!details->posterPath.isEmpty());
        const auto poster = await(m_http->get(
            HttpRequest{.url = tmdb.imageUrl(details->posterPath, u"w342"_s), .headers = {}, .secrets = {}}));
        QVERIFY(poster);
        QVERIFY(poster->body.startsWith("\x89PNG"));
        const auto severance = await(tmdb.searchTv(u"Severance"_s, std::nullopt, u"tr"_s));
        QVERIFY(severance && !severance->results.isEmpty());
        QCOMPARE(severance->results.first().id, 95396);

        process.terminate();
        if (!process.waitForFinished(5000)) {
            process.kill();
            process.waitForFinished(5000);
        }
    }
};

QTEST_GUILESS_MAIN(TestTmdbClientQa)
#include "tst_tmdb_client_qa.moc"
