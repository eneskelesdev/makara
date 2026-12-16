// SPDX-License-Identifier: GPL-3.0-or-later
// T-037: OpenSubtitlesClient against the fake server: headers, login and its errors, search parameters and results,
// download and quota, where the file may come from, rate limit, time-out, no secret in any log line or error.
#include "AppInfo.h"
#include "FakeOpenSubtitlesServer.h"
#include "FutureWait.h"
#include "LogCapture.h"
#include "net/HttpClient.h"
#include "net/OpenSubtitlesClient.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QNetworkAccessManager>
#include <QtTest>

#include <memory>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

using Kind = OpenSubtitlesError::Kind;
using Mode = FakeOpenSubtitlesServer::Mode;

namespace {

const OpenSubtitlesCredentials kAccount{
    .apiKey = u"test-key-0000"_s, .username = u"deneme-kullanici"_s, .password = u"gizli \"şifre\" 99"_s};
const QString kToken = u"test-token-os-4321"_s; // login.json

OpenSubtitlesQuery movieQuery()
{
    OpenSubtitlesQuery query;
    query.movieHash = u"8e245d9679d31e12"_s;
    query.tmdbId = 27205;
    return query;
}

} // namespace

class TestOpenSubtitlesClient : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<FakeOpenSubtitlesServer> m_server;
    std::unique_ptr<QNetworkAccessManager> m_network;
    std::unique_ptr<HttpClient> m_http;
    std::unique_ptr<OpenSubtitlesClient> m_client;

    void makeClient(std::chrono::milliseconds rateWindow = 1ms, std::chrono::milliseconds timeout = 5s)
    {
        m_client.reset();
        HttpClient::Options options;
        options.timeout = timeout;
        m_http = std::make_unique<HttpClient>(*m_network, options);
        m_client = std::make_unique<OpenSubtitlesClient>(*m_http, m_server->apiBaseUrl(), nullptr, rateWindow);
    }

    [[nodiscard]] bool signIn()
    {
        const auto answer = awaitResult(m_client->login(kAccount));
        return answer && answer->has_value() && m_client->isSignedIn();
    }

private slots:
    void init()
    {
        m_server = std::make_unique<FakeOpenSubtitlesServer>();
        QVERIFY(m_server->listen());
        m_network = std::make_unique<QNetworkAccessManager>();
        makeClient();
    }

    void cleanup()
    {
        m_client.reset();
        m_http.reset();
        m_network.reset();
        m_server.reset();
        qunsetenv("MAKARA_OPENSUBTITLES_BASE_URL");
    }

    void baseUrl()
    {
        qunsetenv("MAKARA_OPENSUBTITLES_BASE_URL");
        QCOMPARE(OpenSubtitlesClient::baseFromEnvironment(), QUrl(u"https://api.opensubtitles.com/api/v1"_s));
        qputenv("MAKARA_OPENSUBTITLES_BASE_URL", "http://127.0.0.1:8100/api/v1");
        QCOMPARE(OpenSubtitlesClient::baseFromEnvironment(), QUrl(u"http://127.0.0.1:8100/api/v1"_s));
        qputenv("MAKARA_OPENSUBTITLES_BASE_URL", "nonsense");
        QCOMPARE(OpenSubtitlesClient::baseFromEnvironment(), OpenSubtitlesClient::productionBase());
    }

    void sessionServerStaysWithinTheService()
    {
        const QUrl base = OpenSubtitlesClient::productionBase();
        QCOMPARE(OpenSubtitlesClient::sessionBase(base, u"vip-api.opensubtitles.com"_s),
                 QUrl(u"https://vip-api.opensubtitles.com/api/v1"_s));
        for (const QString &host : {u""_s, u"example.org"_s, u"evilopensubtitles.com"_s,
                                    u"example.org/opensubtitles.com"_s, u"opensubtitles.com.example.org"_s}) {
            QCOMPARE(OpenSubtitlesClient::sessionBase(base, host), base);
        }
        const QUrl fake(u"http://127.0.0.1:1/api/v1"_s);
        QCOMPARE(OpenSubtitlesClient::sessionBase(fake, u"api.opensubtitles.com"_s), fake);
    }

    void loginReportsDownloads()
    {
        const auto answer = awaitResult(m_client->login(kAccount));
        QVERIFY(answer && answer->has_value());
        QCOMPARE((*answer)->allowedDownloads, 20);
        QCOMPARE((*answer)->remainingDownloads, std::optional<int>(17));
        QVERIFY(m_client->isSignedIn());

        const auto requests = m_server->requests();
        QCOMPARE(requests.size(), 2);
        QCOMPARE(requests[0].path, u"/api/v1/login"_s);
        QCOMPARE(requests[0].method, "POST");
        QCOMPARE(requests[0].headers.value("content-type"), "application/json");
        const QJsonObject body = QJsonDocument::fromJson(requests[0].body).object();
        QCOMPARE(body.value(u"username"_s).toString(), kAccount.username);
        QCOMPARE(body.value(u"password"_s).toString(), kAccount.password);
        QVERIFY(!requests[0].headers.contains("authorization"));
        QCOMPARE(requests[1].headers.value("authorization"), "Bearer " + kToken.toLatin1());
        for (const auto &request : requests) {
            QCOMPARE(request.headers.value("api-key"), kAccount.apiKey.toLatin1());
            QCOMPARE(request.headers.value("user-agent"), "Makara v" + AppInfo::kVersion.toString().toLatin1());
        }

        m_client->signOut();
        QVERIFY(!m_client->isSignedIn());
    }

    void loginErrors_data()
    {
        QTest::addColumn<Mode>("mode");
        QTest::addColumn<Kind>("kind");
        QTest::newRow("user name or password") << Mode::BadCredentials << Kind::InvalidCredentials;
        QTest::newRow("API key") << Mode::BadApiKey << Kind::InvalidApiKey;
    }
    void loginErrors()
    {
        QFETCH(Mode, mode);
        m_server->setMode(mode);
        const auto answer = awaitResult(m_client->login(kAccount));
        QVERIFY(answer && !answer->has_value());
        QTEST(answer->error().kind, "kind");
        QCOMPARE(answer->error().error.code, ErrorCode::Unauthorized);
        QVERIFY(!m_client->isSignedIn());
    }

    void incompleteDetailsAreNotSent()
    {
        auto answer = awaitResult(m_client->login({.apiKey = u" "_s, .username = u"a"_s, .password = u"b"_s}));
        QVERIFY(answer && !answer->has_value());
        QCOMPARE(answer->error().kind, Kind::InvalidApiKey);
        answer = awaitResult(m_client->login({.apiKey = u"test-key-0000"_s, .username = u"a"_s, .password = {}}));
        QVERIFY(answer && !answer->has_value());
        QCOMPARE(answer->error().kind, Kind::InvalidCredentials);
        QCOMPARE(m_server->requests().size(), 0);
    }

    // Testing other details in Settings does not end the session that works.
    void failedLoginKeepsTheSession()
    {
        QVERIFY(signIn());
        m_server->setMode(Mode::BadCredentials);
        const auto answer = awaitResult(m_client->login(kAccount));
        QVERIFY(answer && !answer->has_value());
        QVERIFY(m_client->isSignedIn());
    }

    void signOutDuringLogin()
    {
        const auto future = m_client->login(kAccount);
        m_client->signOut();
        QVERIFY(awaitResult(future));
        QVERIFY(!m_client->isSignedIn());
    }

    void searchMovie()
    {
        QVERIFY(signIn());
        const auto answer = awaitResult(m_client->search(movieQuery(), {u"tr"_s, u"en"_s}));
        QVERIFY(answer && answer->has_value());
        const QList<OpenSubtitlesResult> &results = **answer;
        QCOMPARE(results.size(), 4); // two files of one subtitle are two rows; German was not asked for
        QCOMPARE(results[1], (OpenSubtitlesResult{.fileId = 1002,
                                                  .language = u"tr"_s,
                                                  .release = u"Inception.2010.1080p.BluRay.x264"_s,
                                                  .fileName = u"Inception.2010.1080p.BluRay.x264.tr.srt"_s,
                                                  .downloadCount = 5400,
                                                  .hashMatch = true}));
        QVERIFY(!results[0].hashMatch);
        QCOMPARE(results[2].fileId, 1003);
        QCOMPARE(results[3].fileId, 1004);
        QCOMPARE(m_server->requests().last().rawQuery, u"languages=en,tr&moviehash=8e245d9679d31e12&tmdb_id=27205"_s);
    }

    void searchEpisodeAndText()
    {
        QVERIFY(signIn());
        OpenSubtitlesQuery episode;
        episode.parentTmdbId = 1396;
        episode.season = 1;
        episode.episode = 1;
        auto answer = awaitResult(m_client->search(episode, {}));
        QVERIFY(answer && answer->has_value());
        QCOMPARE((*answer)->size(), 2);
        QCOMPARE(m_server->requests().last().rawQuery, u"episode_number=1&parent_tmdb_id=1396&season_number=1"_s);

        OpenSubtitlesQuery text;
        text.text = u" Fast & Furious  1+1 şık "_s;
        answer = awaitResult(m_client->search(text, {u"tr"_s}));
        QVERIFY(answer && answer->has_value());
        QCOMPARE(m_server->requests().last().rawQuery, u"languages=tr&query=fast+%26+furious+1%2B1+%C5%9F%C4%B1k"_s);

        const qsizetype sent = m_server->requests().size();
        answer = awaitResult(m_client->search({}, {u"tr"_s}));
        QVERIFY(answer && !answer->has_value());
        QCOMPARE(answer->error().error.code, ErrorCode::InvalidArgument);
        QCOMPARE(m_server->requests().size(), sent);
    }

    void searchWithoutResults()
    {
        QVERIFY(signIn());
        m_server->setMode(Mode::Empty);
        const auto answer = awaitResult(m_client->search(movieQuery(), {}));
        QVERIFY(answer && answer->has_value());
        QVERIFY((*answer)->isEmpty());
    }

    // The service redirects a query it would write differently; another server never gets the key.
    void searchRedirects()
    {
        QVERIFY(signIn());
        m_server->redirectNextSearch(QUrl(m_server->apiBaseUrl().toString() + u"/subtitles?tmdb_id=27205"_s));
        auto answer = awaitResult(m_client->search(movieQuery(), {}));
        QVERIFY(answer && answer->has_value());
        QCOMPARE((*answer)->size(), 5);
        QCOMPARE(m_server->requests().last().headers.value("api-key"), kAccount.apiKey.toLatin1());

        FakeOpenSubtitlesServer other;
        QVERIFY(other.listen());
        m_server->redirectNextSearch(QUrl(other.apiBaseUrl().toString() + u"/subtitles?tmdb_id=27205"_s));
        answer = awaitResult(m_client->search(movieQuery(), {}));
        QVERIFY(answer && !answer->has_value());
        QCOMPARE(answer->error().error.code, ErrorCode::ServerError);
        QCOMPARE(other.requests().size(), 0);
    }

    void downloadFile()
    {
        QVERIFY(signIn());
        m_server->setSubtitle("1\n00:00:01,000 --> 00:00:02,000\n\xFD\xFE\xF0\n"); // cp1254: bytes are kept as they are
        const auto answer = awaitResult(m_client->download(1002));
        QVERIFY(answer && answer->has_value());
        QCOMPARE((*answer)->fileName, u"1002.srt"_s);
        QCOMPARE((*answer)->data, "1\n00:00:01,000 --> 00:00:02,000\n\xFD\xFE\xF0\n");
        QCOMPARE((*answer)->remainingDownloads, std::optional<int>(16));
        QCOMPARE((*answer)->resetAt, QDateTime(QDate(2026, 12, 17), QTime(0, 0), QTimeZone::UTC));

        const auto requests = m_server->requests();
        const auto &link = requests.last();
        QCOMPARE(link.path, u"/files/1002.srt"_s);
        QVERIFY(!link.headers.contains("api-key"));
        QVERIFY(!link.headers.contains("authorization"));
        const auto &post = requests[requests.size() - 2];
        QCOMPARE(post.method, "POST");
        QCOMPARE(QJsonDocument::fromJson(post.body).object(), (QJsonObject{{u"file_id"_s, 1002}}));
    }

    void quota()
    {
        QVERIFY(signIn());
        m_server->setRemainingDownloads(1);
        auto answer = awaitResult(m_client->download(1002)); // the last one still works
        QVERIFY(answer && answer->has_value());
        QCOMPARE((*answer)->remainingDownloads, std::optional<int>(0));

        answer = awaitResult(m_client->download(1003));
        QVERIFY(answer && !answer->has_value());
        QCOMPARE(answer->error().kind, Kind::QuotaExceeded);
        QCOMPARE(answer->error().resetAt, QDateTime(QDate(2026, 12, 17), QTime(0, 0), QTimeZone::UTC));
    }

    void unknownFileIsNotTheQuota()
    {
        QVERIFY(signIn());
        const auto answer = awaitResult(m_client->download(0));
        QVERIFY(answer && !answer->has_value());
        QCOMPARE(answer->error().kind, Kind::Service);
        QCOMPARE(answer->error().error.code, ErrorCode::ServerError);
    }

    void fileOnlyFromTheService_data()
    {
        QTest::addColumn<QString>("link");
        QTest::newRow("another server") << u"https://example.org/a.srt"_s;
        QTest::newRow("look-alike") << u"https://evilopensubtitles.com/a.srt"_s;
        QTest::newRow("not encrypted") << u"http://www.opensubtitles.com/a.srt"_s;
        QTest::newRow("local file") << u"file:///etc/passwd"_s;
    }
    void fileOnlyFromTheService()
    {
        QFETCH(QString, link);
        QVERIFY(signIn());
        m_server->setDownloadLink(link);
        const auto answer = awaitResult(m_client->download(1002));
        QVERIFY(answer && !answer->has_value());
        QCOMPARE(answer->error().error.code, ErrorCode::ParseError);
    }

    void withoutLogin()
    {
        const auto search = awaitResult(m_client->search(movieQuery(), {}));
        QVERIFY(search && !search->has_value());
        QCOMPARE(search->error().kind, Kind::NotSignedIn);
        const auto download = awaitResult(m_client->download(1002));
        QVERIFY(download && !download->has_value());
        QCOMPARE(download->error().kind, Kind::NotSignedIn);
        QCOMPARE(m_server->requests().size(), 0);
    }

    void timeout()
    {
        makeClient(1ms, 300ms);
        QVERIFY(signIn());
        m_server->setMode(Mode::Timeout);
        const auto answer = awaitResult(m_client->search(movieQuery(), {}));
        QVERIFY(answer && !answer->has_value());
        QCOMPARE(answer->error().kind, Kind::Service);
        QCOMPARE(answer->error().error.code, ErrorCode::Timeout);
    }

    void oneRequestPerSecond()
    {
        makeClient(1s);
        QVERIFY(signIn());
        QVERIFY(awaitResult(m_client->search(movieQuery(), {})));
        const auto requests = m_server->requests();
        QCOMPARE(requests.size(), 3);
        for (qsizetype i = 1; i < requests.size(); ++i) {
            // Sent at least 1 s apart; the first one may have arrived a little late (connection set-up).
            QVERIFY2(requests[i].receivedMs - requests[i - 1].receivedMs >= 800,
                     qPrintable(QString::number(requests[i].receivedMs - requests[i - 1].receivedMs)));
        }
    }

    void nothingSecretInLogsOrErrors()
    {
        QLoggingCategory::setFilterRules(u"makara.*=true"_s);
        LogCapture logs;
        QStringList details;
        const auto note = [&details](const auto &answer) {
            if (answer && !answer->has_value()) {
                details.append(answer->error().error.detail);
            }
        };
        for (const Mode mode : {Mode::Normal, Mode::BadCredentials, Mode::BadApiKey}) {
            m_server->setMode(mode);
            note(awaitResult(m_client->login(kAccount)));
        }
        for (const Mode mode : {Mode::Normal, Mode::QuotaExceeded, Mode::BadApiKey}) {
            m_server->setMode(mode);
            note(awaitResult(m_client->search(movieQuery(), {u"tr"_s})));
            note(awaitResult(m_client->download(1002)));
        }
        m_server.reset(); // connection refused: Qt's error text contains the URL
        note(awaitResult(m_client->download(1002)));
        QLoggingCategory::setFilterRules(QString());

        QVERIFY(details.size() >= 6);
        for (const auto &message : logs.messages()) {
            details.append(message.text);
        }
        QVERIFY(logs.contains(u"POST "_s));
        for (const QString &text : std::as_const(details)) {
            for (const QString &secret :
                 {kAccount.apiKey, kAccount.username, kAccount.password, kToken, u"/files/1002.srt"_s}) {
                QVERIFY2(!text.contains(secret), qPrintable(text));
            }
        }
    }
};

QTEST_GUILESS_MAIN(TestOpenSubtitlesClient)
#include "tst_opensubtitles_client.moc"
