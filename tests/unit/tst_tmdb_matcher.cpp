// SPDX-License-Identifier: GPL-3.0-or-later
// T-015: TmdbMatcher (US-004): candidate choice against the search_*.json fixtures (year rule, ambiguity, no result,
// country tags), poster / backdrop preference, text fallback and absolute episode mapping. Core only: the fixtures are
// read with QJsonDocument here, not with the network layer.
#include "TmdbMatcher.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtTest>

using namespace Qt::StringLiterals;
using TmdbMatcher::Candidate;
using TmdbMatcher::Decision;
using TmdbMatcher::EpisodeNumber;
using TmdbMatcher::ImageOption;
using TmdbMatcher::Outcome;

Q_DECLARE_METATYPE(std::optional<int>)

namespace {

// search_<kind>_<name>.<lang>.json -> candidates (movie: title / original_title / release_date; TV: name /
// original_name / first_air_date / origin_country).
QList<Candidate> fixture(const QString &name)
{
    QFile file(QDir(QStringLiteral(MAKARA_TMDB_FIXTURES_DIR)).filePath(name));
    if (!file.open(QIODevice::ReadOnly)) {
        qWarning() << "missing fixture" << name;
        return {};
    }
    const bool tv = name.startsWith(u"search_tv"_s);
    QList<Candidate> candidates;
    for (const auto &value : QJsonDocument::fromJson(file.readAll()).object().value(u"results"_s).toArray()) {
        const QJsonObject o = value.toObject();
        const QString date = o.value(tv ? u"first_air_date"_s : u"release_date"_s).toString();
        QStringList countries;
        for (const auto &country : o.value(u"origin_country"_s).toArray()) {
            countries.append(country.toString());
        }
        candidates.append(Candidate{
            .id = o.value(u"id"_s).toInt(),
            .title = o.value(tv ? u"name"_s : u"title"_s).toString(),
            .originalTitle = o.value(tv ? u"original_name"_s : u"original_title"_s).toString(),
            .year = date.size() >= 4 ? std::optional<int>(date.left(4).toInt()) : std::nullopt,
            .originCountries = countries,
        });
    }
    return candidates;
}

Decision match(int id)
{
    return Decision{.outcome = Outcome::Match, .id = id};
}

Decision outcome(Outcome kind)
{
    return Decision{.outcome = kind, .id = 0};
}

} // namespace

class TestTmdbMatcher : public QObject
{
    Q_OBJECT

private slots:
    void fixturesLoad()
    {
        QCOMPARE(fixture(u"search_movie_the_matrix.en-US.json"_s).size(), 4);
        QCOMPARE(fixture(u"search_tv_the_office_all.en-US.json"_s).front().originCountries, QStringList{u"GB"_s});
    }

    void choose_data()
    {
        QTest::addColumn<QString>("file");
        QTest::addColumn<QString>("query");
        QTest::addColumn<std::optional<int>>("year");
        QTest::addColumn<int>("outcome");
        QTest::addColumn<int>("id");

        const auto row = [](const char *name, const QString &file, const QString &query, std::optional<int> year,
                            Outcome result,
                            int id) { QTest::newRow(name) << file << query << year << static_cast<int>(result) << id; };
        // US-003 table (movies and series, TR and EN answers).
        row("inception 2010 tr", u"search_movie_inception.tr-TR.json"_s, u"Inception"_s, 2010, Outcome::Match, 27205);
        row("inception no year (only one strong)", u"search_movie_inception.en-US.json"_s, u"Inception"_s, std::nullopt,
            Outcome::Match, 27205);
        row("matrix 1999", u"search_movie_the_matrix.en-US.json"_s, u"The Matrix"_s, 1999, Outcome::Match, 603);
        row("matrix tr title differs, original equal", u"search_movie_the_matrix.tr-TR.json"_s, u"The Matrix"_s, 1999,
            Outcome::Match, 603);
        row("blade runner 2049 (2017)", u"search_movie_blade_runner_2049.en-US.json"_s, u"Blade Runner 2049"_s, 2017,
            Outcome::Match, 335984);
        row("2001 punctuation folded", u"search_movie_2001_a_space_odyssey.tr-TR.json"_s, u"2001 A Space Odyssey"_s,
            1968, Outcome::Match, 62);
        row("breaking bad", u"search_tv_breaking_bad.en-US.json"_s, u"Breaking Bad"_s, std::nullopt, Outcome::Match,
            1396);
        row("dark (not dark matter)", u"search_tv_dark.tr-TR.json"_s, u"Dark"_s, std::nullopt, Outcome::Match, 70523);
        row("severance 2022", u"search_tv_severance.en-US.json"_s, u"Severance"_s, 2022, Outcome::Match, 95396);
        row("the office us (country tag)", u"search_tv_the_office.en-US.json"_s, u"The Office US"_s, std::nullopt,
            Outcome::Match, 2316);
        row("the office us among both offices", u"search_tv_the_office_all.en-US.json"_s, u"The Office US"_s,
            std::nullopt, Outcome::Match, 2316);
        row("the office uk among both offices", u"search_tv_the_office_all.en-US.json"_s, u"The Office UK"_s,
            std::nullopt, Outcome::Match, 2996);
        // Year rule: same name twice, the year decides (±0).
        row("office 2005 picks the US one", u"search_tv_the_office_all.en-US.json"_s, u"The Office"_s, 2005,
            Outcome::Match, 2316);
        row("office 2001 picks the UK one", u"search_tv_the_office_all.en-US.json"_s, u"The Office"_s, 2001,
            Outcome::Match, 2996);
        row("office 2006: no ±1 tolerance", u"search_tv_the_office_all.en-US.json"_s, u"The Office"_s, 2006,
            Outcome::NoResult, 0);
        // No year and two strong candidates: ask instead of guessing.
        row("office without year is ambiguous", u"search_tv_the_office_all.en-US.json"_s, u"The Office"_s, std::nullopt,
            Outcome::Ambiguous, 0);
        // A number taken for a year never matches another year ("Blade Runner 2049.mkv").
        row("blade runner / 2049", u"search_movie_blade_runner_2049.en-US.json"_s, u"Blade Runner"_s, 2049,
            Outcome::NoResult, 0);
        row("blade runner / 1982", u"search_movie_blade_runner_2049.tr-TR.json"_s, u"Blade Runner"_s, 1982,
            Outcome::Match, 78);
        // Partial titles are not strong.
        row("cobol job is not inception", u"search_movie_inception.en-US.json"_s, u"Inception: The Cobol"_s,
            std::nullopt, Outcome::NoResult, 0);
        row("matrix reloaded only by full name", u"search_movie_the_matrix.en-US.json"_s, u"Matrix"_s, std::nullopt,
            Outcome::NoResult, 0);
        row("truncated quality title", u"search_movie_the_matrix.en-US.json"_s, u"Ultra"_s, std::nullopt,
            Outcome::NoResult, 0);
        row("blank query", u"search_movie_the_matrix.en-US.json"_s, u"  "_s, std::nullopt, Outcome::NoResult, 0);
    }

    void choose()
    {
        QFETCH(QString, file);
        QFETCH(QString, query);
        QFETCH(std::optional<int>, year);
        QFETCH(int, outcome);
        QFETCH(int, id);
        const Decision decision = TmdbMatcher::choose(query, year, fixture(file));
        QCOMPARE(static_cast<int>(decision.outcome), outcome);
        QCOMPARE(decision.id, id);
    }

    void noResults()
    {
        QCOMPARE(TmdbMatcher::choose(u"Anything"_s, std::nullopt, {}), outcome(Outcome::NoResult));
        QCOMPARE(TmdbMatcher::choose(u"Anything"_s, 2000, {}), outcome(Outcome::NoResult));
    }

    void sameIdTwiceIsOneCandidate()
    {
        const Candidate c{.id = 7, .title = u"Ezel"_s, .originalTitle = u"Ezel"_s, .year = 2009, .originCountries = {}};
        QCOMPARE(TmdbMatcher::choose(u"Ezel"_s, std::nullopt, {c, c}), match(7));
    }

    void turkishFolding()
    {
        const Candidate c{.id = 9, .title = u"Işık"_s, .originalTitle = u"Işık"_s, .year = 2020, .originCountries = {}};
        QCOMPARE(TmdbMatcher::choose(u"ISIK"_s, std::nullopt, {c}), match(9));
        QCOMPARE(TmdbMatcher::choose(u"isik"_s, 2020, {c}), match(9));
    }

    // T-053: apostrophes and numerals never decide.
    void looseTitles()
    {
        const auto one = [](const QString &title) {
            return QList<Candidate>{
                Candidate{.id = 5, .title = title, .originalTitle = title, .year = 1990, .originCountries = {}}};
        };
        QCOMPARE(TmdbMatcher::choose(u"Jacobs Ladder"_s, 1990, one(u"Jacob's Ladder"_s)), match(5));
        QCOMPARE(TmdbMatcher::choose(u"Jacobs Ladder"_s, 1990, one(u"Jacob’s Ladder"_s)), match(5));
        QCOMPARE(TmdbMatcher::choose(u"Jacob s Ladder"_s, 1990, one(u"Jacob's Ladder"_s)), match(5));
        QCOMPARE(TmdbMatcher::choose(u"The Godfather Part 3"_s, 1990, one(u"The Godfather Part III"_s)), match(5));
        QCOMPARE(TmdbMatcher::choose(u"The Godfather Part 2"_s, 1990, one(u"The Godfather Part III"_s)),
                 outcome(Outcome::NoResult));
        QCOMPARE(TmdbMatcher::choose(u"10"_s, 1990, one(u"X"_s)), outcome(Outcome::NoResult)); // first word
        // The title as written wins over one that is only equal loosely.
        QList<Candidate> both = one(u"Rocky V"_s) + one(u"Rocky 5"_s);
        both[1].id = 6;
        QCOMPARE(TmdbMatcher::choose(u"Rocky 5"_s, 1990, both), match(6));
    }

    // T-053: same name and year: only a far better known record is taken.
    void clearLeader_data()
    {
        QTest::addColumn<int>("votesA");
        QTest::addColumn<double>("popularityA");
        QTest::addColumn<int>("votesB");
        QTest::addColumn<double>("popularityB");
        QTest::addColumn<bool>("withYear");
        QTest::addColumn<bool>("matched");
        QTest::newRow("many votes") << 3000 << 80.0 << 4 << 1.0 << true << true;
        QTest::newRow("just released") << 12 << 300.0 << 0 << 2.0 << true << true;
        QTest::newRow("both known") << 3000 << 80.0 << 900 << 20.0 << true << false;
        QTest::newRow("both unknown") << 3 << 0.6 << 0 << 0.0 << true << false;
        QTest::newRow("popularity against votes") << 12 << 300.0 << 40 << 2.0 << true << false;
        QTest::newRow("no year: ask") << 3000 << 80.0 << 4 << 1.0 << false << false;
    }
    void clearLeader()
    {
        QFETCH(int, votesA);
        QFETCH(double, popularityA);
        QFETCH(int, votesB);
        QFETCH(double, popularityB);
        QFETCH(bool, withYear);
        QFETCH(bool, matched);
        const auto film = [](int id, int votes, double popularity) {
            return Candidate{.id = id,
                             .title = u"Frankenstein"_s,
                             .originalTitle = u"Frankenstein"_s,
                             .year = 2025,
                             .originCountries = {},
                             .voteCount = votes,
                             .popularity = popularity};
        };
        const Decision decision =
            TmdbMatcher::choose(u"Frankenstein"_s, withYear ? std::optional<int>(2025) : std::nullopt,
                                {film(1, votesB, popularityB), film(2, votesA, popularityA)});
        QCOMPARE(decision,
                 matched ? match(2) : (Decision{.outcome = Outcome::Ambiguous, .id = 0, .tied = QList<int>{1, 2}}));
    }

    void countryTagNeedsTheCountry()
    {
        const Candidate gb{
            .id = 1, .title = u"Show"_s, .originalTitle = u"Show"_s, .year = 2001, .originCountries = {u"GB"_s}};
        QCOMPARE(TmdbMatcher::choose(u"Show US"_s, std::nullopt, {gb}), outcome(Outcome::NoResult));
        QCOMPARE(TmdbMatcher::choose(u"Show UK"_s, std::nullopt, {gb}), match(1));
        QCOMPARE(TmdbMatcher::choose(u"Show (UK)"_s, std::nullopt, {gb}), match(1));
    }

    void posterPreference_data()
    {
        QTest::addColumn<QList<ImageOption>>("images");
        QTest::addColumn<QString>("language");
        QTest::addColumn<QString>("expected");
        const ImageOption tr{.filePath = u"/tr.jpg"_s, .language = u"tr"_s};
        const ImageOption none{.filePath = u"/null.jpg"_s, .language = QString()};
        const ImageOption en{.filePath = u"/en.jpg"_s, .language = u"en"_s};
        const ImageOption de{.filePath = u"/de.jpg"_s, .language = u"de"_s};
        QTest::newRow("tr first") << QList{en, none, tr} << u"tr"_s << u"/tr.jpg"_s;
        QTest::newRow("textless second") << QList{en, de, none} << u"tr"_s << u"/null.jpg"_s;
        QTest::newRow("english third") << QList{de, en} << u"tr"_s << u"/en.jpg"_s;
        QTest::newRow("tmdb default last") << QList{de} << u"tr"_s << u"/default.jpg"_s;
        QTest::newRow("nothing listed") << QList<ImageOption>{} << u"tr"_s << u"/default.jpg"_s;
        QTest::newRow("en interface") << QList{tr, none, en} << u"en"_s << u"/en.jpg"_s;
        QTest::newRow("backdrop (no language)") << QList{en, none} << QString() << u"/null.jpg"_s;
        QTest::newRow("first of a language wins")
            << QList{tr, ImageOption{u"/tr2.jpg"_s, u"tr"_s}} << u"tr"_s << u"/tr.jpg"_s;
    }

    void posterPreference()
    {
        QFETCH(QList<ImageOption>, images);
        QFETCH(QString, language);
        QFETCH(QString, expected);
        QCOMPARE(TmdbMatcher::pickImage(images, language, u"/default.jpg"_s), expected);
    }

    void noImageAtAll() { QCOMPARE(TmdbMatcher::pickImage({}, u"tr"_s, QString()), QString()); }

    void textFallback()
    {
        QCOMPARE(TmdbMatcher::firstNonBlank({u"Başlangıç"_s, u"Inception"_s}), u"Başlangıç"_s);
        QCOMPARE(TmdbMatcher::firstNonBlank({QString(), u"Inception"_s, u"Orig"_s}), u"Inception"_s);
        QCOMPARE(TmdbMatcher::firstNonBlank({u"  "_s, QString(), u"Orig"_s}), u"Orig"_s);
        QCOMPARE(TmdbMatcher::firstNonBlank({u" "_s, QString()}), QString());
    }

    void absoluteEpisodes()
    {
        const QList<std::pair<int, int>> seasons{{0, 9}, {2, 13}, {1, 7}, {3, 13}};
        QCOMPARE(TmdbMatcher::mapAbsoluteEpisode(4, seasons), (EpisodeNumber{.season = 1, .episode = 4}));
        QCOMPARE(TmdbMatcher::mapAbsoluteEpisode(7, seasons), (EpisodeNumber{.season = 1, .episode = 7}));
        QCOMPARE(TmdbMatcher::mapAbsoluteEpisode(8, seasons), (EpisodeNumber{.season = 2, .episode = 1}));
        QCOMPARE(TmdbMatcher::mapAbsoluteEpisode(33, seasons), (EpisodeNumber{.season = 3, .episode = 13}));
        QCOMPARE(TmdbMatcher::mapAbsoluteEpisode(34, seasons), std::nullopt);
        QCOMPARE(TmdbMatcher::mapAbsoluteEpisode(0, seasons), std::nullopt);
        QCOMPARE(TmdbMatcher::mapAbsoluteEpisode(1, {}), std::nullopt);
    }
};

QTEST_GUILESS_MAIN(TestTmdbMatcher)
#include "tst_tmdb_matcher.moc"
