// SPDX-License-Identifier: GPL-3.0-or-later
// T-013 live smoke test against the real TMDB API (label `live`: never in the default run). Needs a real key in
// MAKARA_TMDB_API_KEY and network; skips otherwise. Run with: ctest --test-dir build/dev -L live -R tst_tmdb_live
#include "FutureWait.h"
#include "net/HttpClient.h"
#include "net/TmdbClient.h"

#include <QNetworkAccessManager>
#include <QtTest>

using namespace Qt::StringLiterals;

class TestTmdbLive : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        const QString key = qEnvironmentVariable("MAKARA_TMDB_API_KEY");
        if (key.isEmpty() || key == u"test-key-0000"_s) {
            QSKIP("live tests need a real MAKARA_TMDB_API_KEY");
        }
    }

    void validateAndSearch()
    {
        QNetworkAccessManager network;
        HttpClient http(network, HttpClient::Options{});
        TmdbClient tmdb(http, TmdbClient::Endpoints::production());
        tmdb.setApiKey(qEnvironmentVariable("MAKARA_TMDB_API_KEY"));

        const auto status = awaitResult(tmdb.validateKey(), 20'000);
        QVERIFY(status);
        if (*status == TmdbKeyStatus::NetworkUnavailable) {
            QSKIP("TMDB not reachable");
        }
        QCOMPARE(*status, TmdbKeyStatus::Valid);

        const auto page = awaitResult(tmdb.searchMovie(u"Inception"_s, 2010, u"tr"_s), 20'000);
        QVERIFY(page && page->has_value());
        QVERIFY(!(*page)->results.isEmpty());
        QCOMPARE((*page)->results.first().id, 27205);

        const auto movie = awaitResult(tmdb.movieDetails(27205, u"tr"_s), 20'000);
        QVERIFY(movie && movie->has_value());
        QCOMPARE((*movie)->runtime.value_or(0), 148);
        QVERIFY(!(*movie)->images.posters.isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestTmdbLive)
#include "tst_tmdb_live.moc"
