// SPDX-License-Identifier: GPL-3.0-or-later
// QA (T-051): independent edge cases of "a parenthesised year after a quality tag is kept": several years, a year
// before and after the tag, brackets and release groups, out of range years, series roots and file prefixes (year
// never in the group key), extras, and reentrancy from several threads.
#include "MediaNameParser.h"

#include <QThread>
#include <QtTest>

#include <atomic>
#include <memory>
#include <optional>
#include <vector>

using namespace Qt::StringLiterals;

using Kind = ParsedMedia::Kind;
using OptInt = std::optional<int>;

Q_DECLARE_METATYPE(ParsedMedia::Kind)
Q_DECLARE_METATYPE(std::optional<int>)

namespace {
constexpr OptInt kNone = std::nullopt;

QString describe(const ParsedMedia &p)
{
    const auto opt = [](OptInt v) { return v ? QString::number(*v) : u"-"_s; };
    const char *kind = p.kind == Kind::Movie ? "Movie" : p.kind == Kind::Episode ? "Episode" : "Unknown";
    return u"%1 '%2' year=%3 S=%4 E=%5 key='%6'"_s.arg(QLatin1StringView(kind), p.title, opt(p.year), opt(p.season),
                                                       opt(p.episode), p.seriesGroupKey);
}

void row(const char *name, const QString &path, Kind kind, const QString &title, OptInt year, OptInt season = kNone,
         OptInt episode = kNone)
{
    QTest::newRow(name) << path << kind << title << year << season << episode;
}

QString keyOf(const QString &path)
{
    return parseMediaPath(path).seriesGroupKey;
}

} // namespace

class TestParserFolderYearQa : public QObject
{
    Q_OBJECT

private slots:
    void qaYearAroundTheTag_data()
    {
        QTest::addColumn<QString>("path");
        QTest::addColumn<Kind>("kind");
        QTest::addColumn<QString>("title");
        QTest::addColumn<OptInt>("year");
        QTest::addColumn<OptInt>("season");
        QTest::addColumn<OptInt>("episode");

        // Year before the tag wins over one after it (file name and folder).
        row("paren year before and after the tag", u"Film (2010) 4K (2019).mkv"_s, Kind::Movie, u"Film"_s, 2010);
        row("folder: year before and after the tag", u"Filmler/Ultra (2010) 4K (2019)/ultra.mkv"_s, Kind::Movie,
            u"Ultra"_s, 2010);
        // First parenthesised year of the tail, also across a second tag and in a folder.
        row("folder: first of two tail years", u"Filmler/Ultra 4K (2019) (2020)/ultra.mkv"_s, Kind::Movie, u"Ultra"_s,
            2019);
        row("second tag between tail years", u"Ultra 4K (2019) 1080p (2020).mkv"_s, Kind::Movie, u"Ultra"_s, 2019);
        row("two tags, then the year", u"Ultra 4K 1080p (2019).mkv"_s, Kind::Movie, u"Ultra"_s, 2019);
        row("dotted name", u"Ultra.4K.(2019).mkv"_s, Kind::Movie, u"Ultra"_s, 2019);
        // Square brackets: a year is a year, a release group is dropped, a year inside a group is not a year.
        row("bracket year at the root", u"Ultra 4K [2019].mkv"_s, Kind::Movie, u"Ultra"_s, 2019);
        row("release group, then the year", u"Ultra 4K [Group] (2019).mkv"_s, Kind::Movie, u"Ultra"_s, 2019);
        row("year inside a release group", u"Ultra 4K [Group 2019].mkv"_s, Kind::Unknown, QString(), kNone);
        // Out of the year range: no year (and no yearless movie at the root).
        row("1899 is no year", u"Ultra 4K (1899).mkv"_s, Kind::Unknown, QString(), kNone);
        row("2100 is no year", u"Ultra 4K (2100).mkv"_s, Kind::Unknown, QString(), kNone);
        // Bare numbers after a tag stay no year; the folder year then counts.
        row("bare dotted year after the tag", u"Ultra.4K.2019.mkv"_s, Kind::Unknown, QString(), kNone);
        row("bare file year, folder tail year", u"Filmler/Ultra 4K (2019)/Ultra 4K 2018.mkv"_s, Kind::Movie, u"Ultra"_s,
            2019);
        // Tag first: unchanged (the words stay, the year is in the text).
        row("tag first", u"1080p.Ultra.(2019).mkv"_s, Kind::Movie, u"Ultra"_s, 2019);
        // Nothing before the tag: no title, so no year either.
        row("only a tag and a year", u"4K (2019).mkv"_s, Kind::Unknown, QString(), kNone);
        row("folder of only a tag and a year", u"Filmler/4K (2019)/4K (2019).mkv"_s, Kind::Unknown, QString(), kNone);
        // Episodes: the year of the file prefix / series root; season and episode unchanged.
        row("episode file prefix", u"Show 4K (2016) - S01E01.mkv"_s, Kind::Episode, u"Show"_s, 2016, 1, 1);
        row("episode dotted prefix", u"Ultra 4K (2019).S01E01.mkv"_s, Kind::Episode, u"Ultra"_s, 2019, 1, 1);
        row("series root, second season", u"Planet Earth II 4K (2016)/Season 2/Planet Earth II - S02E03.mkv"_s,
            Kind::Episode, u"Planet Earth II"_s, 2016, 2, 3);
        row("Turkish series root", u"Dizi 4K (2016)/Sezon 1/Dizi 3. Bölüm.mkv"_s, Kind::Episode, u"Dizi"_s, 2016, 1, 3);
    }

    void qaYearAroundTheTag()
    {
        QFETCH(QString, path);
        QFETCH(Kind, kind);
        QFETCH(QString, title);
        QFETCH(OptInt, year);
        QFETCH(OptInt, season);
        QFETCH(OptInt, episode);
        const ParsedMedia parsed = parseMediaPath(path);
        const QString got = describe(parsed);
        QVERIFY2(parsed.kind == kind, qPrintable(got));
        QVERIFY2(parsed.title == title, qPrintable(got));
        QVERIFY2(parsed.year == year, qPrintable(got));
        QVERIFY2(parsed.season == season, qPrintable(got));
        QVERIFY2(parsed.episode == episode, qPrintable(got));
        if (kind == Kind::Unknown) {
            QVERIFY2(parsed == ParsedMedia{}, qPrintable(got));
        }
    }

    // The year never enters the group key: same key with and without the kept year, across seasons of one root.
    void qaGroupKeyIgnoresTheKeptYear()
    {
        QCOMPARE(keyOf(u"Show 4K (2016) - S01E01.mkv"_s), keyOf(u"Show - S01E01.mkv"_s));
        QCOMPARE(keyOf(u"Show 4K (2016) - S01E01.mkv"_s), keyOf(u"Show 4K - S01E02.mkv"_s));
        QCOMPARE(keyOf(u"Planet Earth II 4K (2016)/Season 1/Planet Earth II - S01E01.mkv"_s),
                 keyOf(u"Planet Earth II 4K (2016)/Season 2/Planet Earth II - S02E03.mkv"_s));
        QCOMPARE(keyOf(u"Planet Earth II 4K (2016)/Season 1/Planet Earth II - S01E01.mkv"_s),
                 seriesGroupKey(u"Planet Earth II", u"Planet Earth II 4K (2016)"));
        // Different roots stay different groups (as before T-051).
        QVERIFY(keyOf(u"Planet Earth II 4K (2016)/Season 1/Planet Earth II - S01E01.mkv"_s) !=
                keyOf(u"Planet Earth II (2016)/Season 1/Planet Earth II - S01E01.mkv"_s));
    }

    // Extras and samples below a "Name 4K (Year)" folder stay extras / Unknown.
    void qaExtrasUnderATaggedFolder()
    {
        QVERIFY(isExtra(u"Filmler/Ultra 4K (2019)/Extras/Behind the Scenes.mkv"_s));
        QCOMPARE(parseMediaPath(u"Filmler/Ultra 4K (2019)/Extras/Behind the Scenes.mkv"_s), ParsedMedia{});
        QVERIFY(!isExtra(u"Filmler/Ultra 4K (2019)/Ultra 4K (2019).mkv"_s));
    }

    // The new static regex is safe from several threads (ScanService worker).
    void qaReentrantAcrossThreads()
    {
        const QStringList paths = {u"Filmler/Ultra 4K (2019)/Ultra 4K (2019).mkv"_s,
                                   u"Planet Earth II 4K (2016)/Season 1/Planet Earth II - S01E01.mkv"_s,
                                   u"Ultra 4K [Group] (2019).mkv"_s, u"Film.2010.1080p.(2019).mkv"_s};
        std::vector<ParsedMedia> expected;
        for (const QString &p : paths) {
            expected.push_back(parseMediaPath(p));
        }
        QCOMPARE(expected[0].year, OptInt(2019));
        std::atomic<int> mismatches{0};
        std::vector<std::unique_ptr<QThread>> threads;
        for (int t = 0; t < 4; ++t) {
            threads.emplace_back(QThread::create([&] {
                for (int i = 0; i < 2000; ++i) {
                    const auto idx = static_cast<std::size_t>(i) % expected.size();
                    if (!(parseMediaPath(paths.at(static_cast<qsizetype>(idx))) == expected[idx])) {
                        ++mismatches;
                    }
                }
            }));
            threads.back()->start();
        }
        for (auto &th : threads) {
            QVERIFY(th->wait(30'000));
        }
        QCOMPARE(mismatches.load(), 0);
    }
};

QTEST_GUILESS_MAIN(TestParserFolderYearQa)
#include "tst_parser_folder_year_qa.moc"
