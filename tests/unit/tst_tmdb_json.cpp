// SPDX-License-Identifier: GPL-3.0-or-later
// T-013: TMDB JSON -> value types, on the fixtures of tests/fixtures/tmdb (real API schema) and on broken input.
#include "net/TmdbJson.h"

#include <QFile>
#include <QJsonDocument>
#include <QtTest>

using namespace Qt::StringLiterals;

namespace {

QJsonDocument fixture(const QString &name)
{
    QFile file(QStringLiteral(MAKARA_TMDB_FIXTURES_DIR "/") + name);
    if (!file.open(QIODevice::ReadOnly)) {
        qWarning("missing fixture %s", qPrintable(name));
        return {};
    }
    return QJsonDocument::fromJson(file.readAll());
}

QJsonDocument json(const char *text)
{
    return QJsonDocument::fromJson(QByteArray(text));
}

} // namespace

class TestTmdbJson : public QObject
{
    Q_OBJECT

private slots:
    void yearOf_data()
    {
        QTest::addColumn<QString>("date");
        QTest::addColumn<int>("year"); // 0: nullopt
        QTest::newRow("full") << u"2010-07-15"_s << 2010;
        QTest::newRow("year only") << u"1968"_s << 1968;
        QTest::newRow("empty") << QString() << 0;
        QTest::newRow("short") << u"201"_s << 0;
        QTest::newRow("garbage") << u"soon"_s << 0;
        QTest::newRow("bad separator") << u"2010/07/15"_s << 0;
    }

    void yearOf()
    {
        QFETCH(QString, date);
        QFETCH(int, year);
        const auto parsed = TmdbJson::yearOf(date);
        QCOMPARE(parsed.value_or(0), year);
    }

    void searchMovieTurkish()
    {
        const auto page = TmdbJson::searchPage(fixture(u"search_movie_inception.tr-TR.json"_s), TmdbMediaKind::Movie);
        QVERIFY(page);
        QCOMPARE(page->page, 1);
        QCOMPARE(page->totalResults, 2);
        QCOMPARE(page->results.size(), 2);
        const TmdbSearchResult &first = page->results.first();
        QCOMPARE(first.id, 27205);
        QCOMPARE(first.title, u"Başlangıç"_s);
        QCOMPARE(first.originalTitle, u"Inception"_s);
        QCOMPARE(first.date, u"2010-07-15"_s);
        QCOMPARE(first.year.value_or(0), 2010);
        QCOMPARE(first.genreIds, (QList<int>{28, 878, 12}));
        QCOMPARE(first.posterPath, u"/inception_poster_default.jpg"_s);
        QVERIFY(!first.overview.isEmpty());
        QVERIFY(first.voteAverage > 8.0);
    }

    void searchTvEnglish()
    {
        const auto page = TmdbJson::searchPage(fixture(u"search_tv_dark.en-US.json"_s), TmdbMediaKind::Tv);
        QVERIFY(page);
        QCOMPARE(page->results.size(), 3);
        QCOMPARE(page->results[0].id, 70523);
        QCOMPARE(page->results[0].title, u"Dark"_s);
        QCOMPARE(page->results[0].originalLanguage, u"de"_s);
        QCOMPARE(page->results[0].year.value_or(0), 2017);
        QCOMPARE(page->results[1].title, u"Dark Matter"_s);
    }

    void searchSkipsResultsWithoutId()
    {
        const auto page = TmdbJson::searchPage(
            json(R"({"page":1,"results":[{"title":"x"},{"id":5,"title":"y","release_date":null,"poster_path":null}],)"
                 R"("total_pages":1,"total_results":2})"),
            TmdbMediaKind::Movie);
        QVERIFY(page);
        QCOMPARE(page->results.size(), 1);
        QCOMPARE(page->results[0].id, 5);
        QVERIFY(!page->results[0].year);
        QVERIFY(page->results[0].posterPath.isEmpty());
    }

    void movieDetails_data()
    {
        QTest::addColumn<QString>("file");
        QTest::addColumn<QString>("title");
        QTest::addColumn<QString>("firstGenre");
        QTest::newRow("tr") << u"movie_27205.tr-TR.json"_s << u"Başlangıç"_s << u"Aksiyon"_s;
        QTest::newRow("en") << u"movie_27205.en-US.json"_s << u"Inception"_s << u"Action"_s;
    }

    void movieDetails()
    {
        QFETCH(QString, file);
        QFETCH(QString, title);
        QFETCH(QString, firstGenre);
        const auto movie = TmdbJson::movieDetails(fixture(file));
        QVERIFY(movie);
        QCOMPARE(movie->id, 27205);
        QCOMPARE(movie->title, title);
        QCOMPARE(movie->originalTitle, u"Inception"_s);
        QCOMPARE(movie->year.value_or(0), 2010);
        QCOMPARE(movie->runtime.value_or(0), 148);
        QVERIFY(movie->voteAverage > 8.0);
        QCOMPARE(movie->posterPath, u"/inception_poster_default.jpg"_s);
        QCOMPARE(movie->backdropPath, u"/inception_backdrop.jpg"_s);
        QCOMPARE(movie->genres.size(), 3);
        QCOMPARE(movie->genres.first(), (TmdbGenre{.id = 28, .name = firstGenre}));
        // append_to_response=images: posters in tr, without language (null) and en.
        QCOMPARE(movie->images.posters.size(), 3);
        QCOMPARE(movie->images.posters[0].language, u"tr"_s);
        QCOMPARE(movie->images.posters[1].language, QString());
        QCOMPARE(movie->images.posters[2].language, u"en"_s);
        QCOMPARE(movie->images.posters[0].width, 2000);
        QVERIFY(!movie->images.backdrops.isEmpty());
    }

    void movieDetailsTolerateNulls()
    {
        const auto movie = TmdbJson::movieDetails(
            json(R"({"id":1,"title":"T","runtime":null,"poster_path":null,"genres":null,"release_date":""})"));
        QVERIFY(movie);
        QVERIFY(!movie->runtime);
        QVERIFY(!movie->year);
        QVERIFY(movie->posterPath.isEmpty());
        QVERIFY(movie->genres.isEmpty());
        QVERIFY(movie->images.posters.isEmpty());
        // runtime 0 means unknown too.
        QVERIFY(!TmdbJson::movieDetails(json(R"({"id":1,"runtime":0})"))->runtime);
    }

    void emptyTurkishOverviewStaysEmpty()
    {
        // 2001's Turkish overview is empty in the fixture: T-015 falls back to English (US-004).
        const auto movie = TmdbJson::movieDetails(fixture(u"movie_62.tr-TR.json"_s));
        QVERIFY(movie);
        QCOMPARE(movie->title, u"2001: Bir Uzay Destanı"_s);
        QVERIFY(movie->overview.isEmpty());
    }

    void tvDetails()
    {
        const auto tv = TmdbJson::tvDetails(fixture(u"tv_1396.tr-TR.json"_s));
        QVERIFY(tv);
        QCOMPARE(tv->id, 1396);
        QCOMPARE(tv->name, u"Breaking Bad"_s);
        QCOMPARE(tv->year.value_or(0), 2008);
        QCOMPARE(tv->numberOfSeasons, 5);
        QCOMPARE(tv->episodeRunTime, (QList<int>{45, 47}));
        QCOMPARE(tv->genres.size(), 2);
        QCOMPARE(tv->genres[0].name, u"Dram"_s);
        QCOMPARE(tv->seasons.size(), 6); // specials + 5
        QCOMPARE(tv->seasons[0].seasonNumber, 0);
        QCOMPARE(tv->seasons[1].episodeCount, 7);
        QCOMPARE(tv->seasons[1].name, u"1. Sezon"_s);
        QCOMPARE(tv->images.posters.size(), 3);
    }

    void seasonDetails()
    {
        const auto season = TmdbJson::seasonDetails(fixture(u"tv_70523_season_2.en-US.json"_s));
        QVERIFY(season);
        QCOMPARE(season->seasonNumber, 2);
        QCOMPARE(season->episodes.size(), 8);
        const TmdbEpisode &fifth = season->episodes[4];
        QCOMPARE(fifth.episodeNumber, 5);
        QCOMPARE(fifth.seasonNumber, 2);
        QCOMPARE(fifth.name, u"Lost and Found"_s);
        QCOMPARE(fifth.runtime.value_or(0), 55);
        QCOMPARE(fifth.stillPath, u"/dark_s2e5_still.jpg"_s);
        QVERIFY(!fifth.airDate.isEmpty());
    }

    void seasonDetailsTurkishPlaceholderNames()
    {
        const auto season = TmdbJson::seasonDetails(fixture(u"tv_2316_season_2.tr-TR.json"_s));
        QVERIFY(season);
        QCOMPARE(season->episodes.size(), 22);
        QCOMPARE(season->episodes[2].name, u"3. Bölüm"_s);
        QVERIFY(season->episodes[2].overview.isEmpty());
    }

    void genreList()
    {
        const auto movieGenres = TmdbJson::genreList(fixture(u"genre_movie_list.tr-TR.json"_s));
        QVERIFY(movieGenres);
        QCOMPARE(movieGenres->size(), 19);
        QVERIFY(movieGenres->contains(TmdbGenre{.id = 878, .name = u"Bilim-Kurgu"_s}));
        const auto tvGenres = TmdbJson::genreList(fixture(u"genre_tv_list.en-US.json"_s));
        QVERIFY(tvGenres);
        QVERIFY(tvGenres->contains(TmdbGenre{.id = 10765, .name = u"Sci-Fi & Fantasy"_s}));
    }

    void authentication()
    {
        QCOMPARE(TmdbJson::authenticationSuccess(fixture(u"authentication.json"_s)).value_or(false), true);
        QCOMPARE(TmdbJson::authenticationSuccess(json(R"({"success":false,"status_code":7})")).value_or(true), false);
        QVERIFY(!TmdbJson::authenticationSuccess(json(R"({"status_code":7})")));
    }

    void brokenDocumentsAreParseErrors()
    {
        const QJsonDocument array = json("[1,2]");
        const QJsonDocument noId = json(R"({"title":"x"})");
        const QJsonDocument stringId = json(R"({"id":"27205"})");
        QCOMPARE(TmdbJson::searchPage(array, TmdbMediaKind::Movie).error().code, ErrorCode::ParseError);
        QCOMPARE(TmdbJson::searchPage(noId, TmdbMediaKind::Tv).error().code, ErrorCode::ParseError);
        QCOMPARE(TmdbJson::movieDetails(noId).error().code, ErrorCode::ParseError);
        QCOMPARE(TmdbJson::movieDetails(stringId).error().code, ErrorCode::ParseError);
        QCOMPARE(TmdbJson::tvDetails(array).error().code, ErrorCode::ParseError);
        QCOMPARE(TmdbJson::seasonDetails(QJsonDocument()).error().code, ErrorCode::ParseError);
        QCOMPARE(TmdbJson::genreList(noId).error().code, ErrorCode::ParseError);
    }
};

QTEST_GUILESS_MAIN(TestTmdbJson)
#include "tst_tmdb_json.moc"
