// SPDX-License-Identifier: GPL-3.0-or-later
// T-011 / US-003: parseMediaPath() parsing table, extra cases, title clean-up, series group key, video and sample
// filters.
#include "MediaNameParser.h"
#include "TextNormalize.h"

#include <QtTest>

#include <optional>

using namespace Qt::StringLiterals;

using Kind = ParsedMedia::Kind;
using OptInt = std::optional<int>;

Q_DECLARE_METATYPE(ParsedMedia::Kind)
Q_DECLARE_METATYPE(std::optional<int>)

namespace {
constexpr OptInt kNone = std::nullopt;

const char *kindName(Kind kind)
{
    switch (kind) {
    case Kind::Movie:
        return "Movie";
    case Kind::Episode:
        return "Episode";
    case Kind::Unknown:
        return "Unknown";
    }
    return "?";
}

QString describe(const ParsedMedia &p)
{
    const auto opt = [](OptInt v) { return v ? QString::number(*v) : u"-"_s; };
    return u"%1 '%2' year=%3 S=%4 E=%5 key='%6'"_s.arg(QLatin1StringView(kindName(p.kind)), p.title, opt(p.year),
                                                       opt(p.season), opt(p.episode), p.seriesGroupKey);
}

void addColumns()
{
    QTest::addColumn<QString>("path");
    QTest::addColumn<Kind>("kind");
    QTest::addColumn<QString>("title");
    QTest::addColumn<OptInt>("year");
    QTest::addColumn<OptInt>("season");
    QTest::addColumn<OptInt>("episode");
}

void row(const char *name, const QString &path, Kind kind, const QString &title, OptInt year, OptInt season,
         OptInt episode)
{
    QTest::newRow(name) << path << kind << title << year << season << episode;
}

void checkRow()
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
    QCOMPARE(parsed.title, title);
    QVERIFY2(parsed.year == year, qPrintable(got));
    QVERIFY2(parsed.season == season, qPrintable(got));
    QVERIFY2(parsed.episode == episode, qPrintable(got));
    if (kind == Kind::Episode) {
        QVERIFY2(!parsed.seriesGroupKey.isEmpty(), qPrintable(got));
    } else {
        QVERIFY2(parsed.seriesGroupKey.isEmpty(), qPrintable(got));
    }
    if (kind == Kind::Unknown) {
        QCOMPARE(parsed, ParsedMedia{});
    }
}
} // namespace

class TestMediaNameParser : public QObject
{
    Q_OBJECT

private slots:
    // US-003 parsing table, row for row.
    void productTable_data()
    {
        addColumns();
        row("inception folder", u"Filmler/Inception (2010)/Inception (2010).mkv"_s, Kind::Movie, u"Inception"_s, 2010,
            kNone, kNone);
        row("matrix release", u"The.Matrix.1999.1080p.BluRay.x264.mkv"_s, Kind::Movie, u"The Matrix"_s, 1999, kNone,
            kNone);
        row("blade runner 2049", u"Blade Runner 2049 (2017) [2160p].mkv"_s, Kind::Movie, u"Blade Runner 2049"_s, 2017,
            kNone, kNone);
        row("space odyssey", u"2001.A.Space.Odyssey.1968.mkv"_s, Kind::Movie, u"2001 A Space Odyssey"_s, 1968, kNone,
            kNone);
        row("breaking bad", u"Breaking.Bad.S01E02.720p.mkv"_s, Kind::Episode, u"Breaking Bad"_s, kNone, 1, 2);
        row("dark season folder", u"Dark/Season 2/Dark - S02E05 - Lost and Found.mkv"_s, Kind::Episode, u"Dark"_s,
            kNone, 2, 5);
        row("office NxNN", u"the.office.us.2x03.mp4"_s, Kind::Episode, u"The Office US"_s, kNone, 2, 3);
        row("severance", u"Severance (2022)/S01/Severance.S01E01.mkv"_s, Kind::Episode, u"Severance"_s, 2022, 1, 1);
        row("turkish folders", u"Dizi Adı/Sezon 1/Bölüm 04.mkv"_s, Kind::Episode, u"Dizi Adı"_s, kNone, 1, 4);
        row("random", u"rastgele_video_final2.mp4"_s, Kind::Unknown, QString(), kNone, kNone, kNone);
    }
    void productTable() { checkRow(); }

    // T-011 extra cases.
    void extraCases_data()
    {
        addColumns();
        row("multi episode", u"Show.Name.S01E01E02.mkv"_s, Kind::Episode, u"Show Name"_s, kNone, 1, 1);
        row("multi episode dash", u"Show Name - S03E07-E08.mkv"_s, Kind::Episode, u"Show Name"_s, kNone, 3, 7);
        row("lower single digit", u"Show.Name.s1e5.mkv"_s, Kind::Episode, u"Show Name"_s, kNone, 1, 5);
        row("hdr movie", u"Movie.Name.2019.2160p.HDR.mkv"_s, Kind::Movie, u"Movie Name"_s, 2019, kNone, kNone);
        row("directors cut", u"Film (1999) - Director's Cut.mkv"_s, Kind::Movie, u"Film"_s, 1999, kNone, kNone);
        row("specials", u"Seri/Specials/Seri - S00E03.mkv"_s, Kind::Episode, u"Seri"_s, kNone, 0, 3);
        row("year-like name", u"1917 (2019).mkv"_s, Kind::Movie, u"1917"_s, 2019, kNone, kNone);
    }
    void extraCases() { checkRow(); }

    // More layouts seen in real archives.
    void moreLayouts_data()
    {
        addColumns();
        row("episode without name", u"Dark/Season 1/S01E03.mkv"_s, Kind::Episode, u"Dark"_s, kNone, 1, 3);
        row("episode name from folder only", u"Lost/S01E01.mkv"_s, Kind::Episode, u"Lost"_s, kNone, 1, 1);
        row("series year in file", u"Doctor.Who.2005.S01E01.mkv"_s, Kind::Episode, u"Doctor Who"_s, 2005, 1, 1);
        row("separated SxE", u"Show.S01.E02.mkv"_s, Kind::Episode, u"Show"_s, kNone, 1, 2);
        row("english folders", u"Show/Season 3/Episode 12.mkv"_s, Kind::Episode, u"Show"_s, kNone, 3, 12);
        row("turkish order", u"Şahsiyet/1. Sezon/3. Bölüm.mkv"_s, Kind::Episode, u"Şahsiyet"_s, kNone, 1, 3);
        row("leading number", u"Show/Season 1/04 - Pilot.mkv"_s, Kind::Episode, u"Show"_s, kNone, 1, 4);
        row("E marker", u"Show/S02/E07.mkv"_s, Kind::Episode, u"Show"_s, kNone, 2, 7);
        row("upper case marker", u"DİZİ/SEZON 2/BÖLÜM 10.mkv"_s, Kind::Episode, u"DİZİ"_s, kNone, 2, 10);
        row("release season folder", u"Breaking.Bad.S01.1080p.BluRay/Breaking.Bad.S01E01.mkv"_s, Kind::Episode,
            u"Breaking Bad"_s, kNone, 1, 1);
        row("movie in plain folder", u"Inception (2010)/movie.mkv"_s, Kind::Movie, u"Inception"_s, 2010, kNone, kNone);
        row("movie bracket year", u"Movie Name [2015].mkv"_s, Kind::Movie, u"Movie Name"_s, 2015, kNone, kNone);
        row("movie web-dl", u"Some_Film_2021_WEB-DL_x265.mkv"_s, Kind::Movie, u"Some Film"_s, 2021, kNone, kNone);
        row("dotted title with spaces", u"Mr. Nobody (2009).mkv"_s, Kind::Movie, u"Mr. Nobody"_s, 2009, kNone, kNone);
        row("roman numeral", u"rocky.ii.1979.mkv"_s, Kind::Movie, u"Rocky II"_s, 1979, kNone, kNone);
        row("turkish movie", u"Kış Uykusu (2014).mkv"_s, Kind::Movie, u"Kış Uykusu"_s, 2014, kNone, kNone);
        row("lowercase turkish", u"kış.uykusu.2014.mkv"_s, Kind::Movie, u"Kış Uykusu"_s, 2014, kNone, kNone);
        row("leading dot slash", u"./Filmler/Alien.1979.mkv"_s, Kind::Movie, u"Alien"_s, 1979, kNone, kNone);
        // Unknown: better unmatched than wrong (US-004).
        row("year only", u"1917.mkv"_s, Kind::Unknown, QString(), kNone, kNone, kNone);
        row("no year movie", u"Inception.mkv"_s, Kind::Unknown, QString(), kNone, kNone, kNone);
        row("episode marker in category root", u"Bölüm 04.mkv"_s, Kind::Unknown, QString(), kNone, kNone, kNone);
        row("season folder without name", u"Season 1/Bölüm 04.mkv"_s, Kind::Unknown, QString(), kNone, kNone, kNone);
        row("resolution not NxNN", u"clip_1920x1080.mp4"_s, Kind::Unknown, QString(), kNone, kNone, kNone);
        row("year glued to word", u"Video2019.mkv"_s, Kind::Unknown, QString(), kNone, kNone, kNone);
        row("empty", QString(), Kind::Unknown, QString(), kNone, kNone, kNone);
        row("only slashes", u"//"_s, Kind::Unknown, QString(), kNone, kNone, kNone);
    }
    void moreLayouts() { checkRow(); }

    // Fix round 1 (QA finding 1): a season repeated in the file name stays out of the series name.
    void seasonWordsInFileName_data()
    {
        addColumns();
        row("TR N. Sezon N. Bölüm", u"Dizi Adı/Sezon 1/Dizi Adı 1. Sezon 5. Bölüm.mkv"_s, Kind::Episode, u"Dizi Adı"_s,
            kNone, 1, 5);
        row("TR dotted", u"Dizi Adı/Sezon 2/Dizi.Adi.2.Sezon.1.Bolum.mkv"_s, Kind::Episode, u"Dizi Adi"_s, kNone, 2, 1);
        row("TR Sezon N", u"Dizi Adı/Sezon 3/Dizi Adı Sezon 3 Bölüm 7.mkv"_s, Kind::Episode, u"Dizi Adı"_s, kNone, 3,
            7);
        row("EN Season N Episode N", u"Show/Season 1/Show - Season 1 - Episode 5.mkv"_s, Kind::Episode, u"Show"_s,
            kNone, 1, 5);
        row("SNN before E marker", u"Show/S02/Show.S02.Ep.03.mkv"_s, Kind::Episode, u"Show"_s, kNone, 2, 3);
    }
    void seasonWordsInFileName() { checkRow(); }

    void seasonWordsKeepOneGroup()
    {
        const QString k1 = parseMediaPath(u"Dizi Adı/Sezon 1/Dizi Adı 1. Sezon 5. Bölüm.mkv"_s).seriesGroupKey;
        const QString k2 = parseMediaPath(u"Dizi Adı/Sezon 2/Dizi Adı 2. Sezon 1. Bölüm.mkv"_s).seriesGroupKey;
        const QString k3 = parseMediaPath(u"Dizi Adı/Sezon 3/Bölüm 02.mkv"_s).seriesGroupKey;
        QCOMPARE(k1, u"dizi adi|Dizi Adı"_s);
        QCOMPARE(k2, k1);
        QCOMPARE(k3, k1);
        QCOMPARE(parseMediaPath(u"Show/Season 1/Show - Season 1 - Episode 5.mkv"_s).seriesGroupKey,
                 parseMediaPath(u"Show/Season 2/Show - Season 2 - Episode 1.mkv"_s).seriesGroupKey);
    }

    // Fix round 1 (orchestrator decision on QA finding 2): yearless movie only when named exactly like its folder.
    void yearlessMovie_data()
    {
        addColumns();
        row("file = folder", u"Filmler/İstanbul Hatırası/İstanbul Hatırası.mkv"_s, Kind::Movie, u"İstanbul Hatırası"_s,
            kNone, kNone, kNone);
        row("dotted file = folder", u"Filmler/Uzak/uzak.mkv"_s, Kind::Movie, u"Uzak"_s, kNone, kNone, kNone);
        row("folder with tags", u"Kader [1080p]/Kader.1080p.x264.mkv"_s, Kind::Movie, u"Kader"_s, kNone, kNone, kNone);
        row("file with year wins", u"Uzak/Uzak (2002).mkv"_s, Kind::Movie, u"Uzak"_s, 2002, kNone, kNone);
        row("table random", u"rastgele_video_final2.mp4"_s, Kind::Unknown, QString(), kNone, kNone, kNone);
        row("no folder", u"Inception.mkv"_s, Kind::Unknown, QString(), kNone, kNone, kNone);
        row("differs from folder", u"Filmler/Inception.mkv"_s, Kind::Unknown, QString(), kNone, kNone, kNone);
        row("other file in movie folder", u"Uzak/kamera.mkv"_s, Kind::Unknown, QString(), kNone, kNone, kNone);
        row("season folder", u"Show/S01/S01.mkv"_s, Kind::Unknown, QString(), kNone, kNone, kNone);
        row("sample folder", u"Sample/sample.mkv"_s, Kind::Unknown, QString(), kNone, kNone, kNone);
    }
    void yearlessMovie() { checkRow(); }

    // T-051: a parenthesised year after a quality tag is kept (the title is still cut at the tag).
    void yearAfterQualityTag_data()
    {
        addColumns();
        row("file = folder", u"Filmler/Ultra 4K (2019)/Ultra 4K (2019).mkv"_s, Kind::Movie, u"Ultra"_s, 2019, kNone,
            kNone);
        row("at the root", u"Ultra 4K (2019).mkv"_s, Kind::Movie, u"Ultra"_s, 2019, kNone, kNone);
        row("folder year", u"Filmler/Ultra 4K (2019)/ultra.mkv"_s, Kind::Movie, u"Ultra"_s, 2019, kNone, kNone);
        row("folder year, tagged file", u"Filmler/Ultra 4K (2019)/Ultra.2160p.HDR.mkv"_s, Kind::Movie, u"Ultra"_s, 2019,
            kNone, kNone);
        row("square brackets", u"Filmler/Ultra 4K [2019]/Ultra 4K [2019].mkv"_s, Kind::Movie, u"Ultra"_s, 2019, kNone,
            kNone);
        row("roman numeral title", u"Planet Earth II 4K (2016).mkv"_s, Kind::Movie, u"Planet Earth II"_s, 2016, kNone,
            kNone);
        row("series root folder year", u"Planet Earth II 4K (2016)/Season 1/Planet Earth II - S01E01.mkv"_s,
            Kind::Episode, u"Planet Earth II"_s, 2016, 1, 1);
        row("year before the tag unchanged", u"Inception.2010.1080p.BluRay.x264.mkv"_s, Kind::Movie, u"Inception"_s,
            2010, kNone, kNone);
        row("year before the tag wins", u"Film.2010.1080p.(2019).mkv"_s, Kind::Movie, u"Film"_s, 2010, kNone, kNone);
        row("first parenthesised year of the tail", u"Ultra 4K (2019) (2020).mkv"_s, Kind::Movie, u"Ultra"_s, 2019,
            kNone, kNone);
        row("file year wins over folder year", u"Filmler/Ultra 4K (2019)/Ultra 1080p (2018).mkv"_s, Kind::Movie,
            u"Ultra"_s, 2018, kNone, kNone);
        row("yearless tagged name unchanged", u"Filmler/Ultra 4K/Ultra 4K.mkv"_s, Kind::Movie, u"Ultra"_s, kNone, kNone,
            kNone);
        row("bare year after the tag is no year", u"Film 1080p 2019.mkv"_s, Kind::Unknown, QString(), kNone, kNone,
            kNone);
        row("bare year after the tag in a folder", u"Filmler/Ultra 4K 2019/Ultra 4K 2019.mkv"_s, Kind::Movie,
            u"Ultra"_s, kNone, kNone, kNone);
    }
    void yearAfterQualityTag() { checkRow(); }

    // T-051: the year never enters the series group key; the title stays cut at the tag.
    void yearAfterQualityTagKeepsKeyAndTitle()
    {
        QCOMPARE(parseMediaPath(u"Planet Earth II 4K (2016)/Season 1/Planet Earth II - S01E01.mkv"_s).seriesGroupKey,
                 seriesGroupKey(u"Planet Earth II", u"Planet Earth II 4K (2016)"));
        QCOMPARE(cleanMediaTitle(u"Ultra 4K (2019)"), u"Ultra"_s);
        QCOMPARE(cleanMediaTitle(u"Ultra 4K [2019]"), u"Ultra"_s);
    }

    void parserVersion() { QCOMPARE(kMediaNameParserVersion, 1); }

    // Fix round 1 (QA finding 3): Turkish episodes without a season folder or with plain numbers.
    void turkishEpisodeLayouts_data()
    {
        addColumns();
        row("series folder N. Bölüm", u"Ezel/Ezel 1. Bölüm.mkv"_s, Kind::Episode, u"Ezel"_s, kNone, 1, 1);
        row("series folder Bölüm N", u"Diziler/Ezel/Ezel - Bölüm 12.mkv"_s, Kind::Episode, u"Ezel"_s, kNone, 1, 12);
        row("season in name", u"Ezel/Ezel 2. Sezon 3. Bölüm.mkv"_s, Kind::Episode, u"Ezel"_s, kNone, 2, 3);
        row("only marker", u"Ezel/45. Bölüm.mkv"_s, Kind::Episode, u"Ezel"_s, kNone, 1, 45);
        row("english word", u"Show/Episode 4.mkv"_s, Kind::Episode, u"Show"_s, kNone, 1, 4);
        row("category folder stays unknown", u"Diziler/Ezel 1. Bölüm.mkv"_s, Kind::Unknown, QString(), kNone, kNone,
            kNone);
        row("bare E outside season folder", u"Show/E04.mkv"_s, Kind::Unknown, QString(), kNone, kNone, kNone);
        row("trailing number in season folder", u"Sezon 1/Ezel - 01.mkv"_s, Kind::Episode, u"Ezel"_s, kNone, 1, 1);
        row("trailing number nested", u"Diziler/Ezel/Sezon 2/Ezel 07.mkv"_s, Kind::Episode, u"Ezel"_s, kNone, 2, 7);
        row("four digits are a year, not an episode", u"Show/Season 1/Show 2019.mkv"_s, Kind::Movie, u"Show"_s, 2019,
            kNone, kNone);
    }
    void turkishEpisodeLayouts() { checkRow(); }

    void turkishEpisodeGroupKey()
    {
        QCOMPARE(parseMediaPath(u"Diziler/Ezel/Ezel 1. Bölüm.mkv"_s).seriesGroupKey, u"ezel|Diziler/Ezel"_s);
        QCOMPARE(parseMediaPath(u"Diziler/Ezel/Sezon 2/Ezel 07.mkv"_s).seriesGroupKey, u"ezel|Diziler/Ezel"_s);
    }

    // Fix round 1 (QA finding 4): extras are skipped by the scan and never parse as a second movie.
    void extras_data()
    {
        QTest::addColumn<QString>("path");
        QTest::addColumn<bool>("extra");

        QTest::newRow("trailer suffix") << u"Inception (2010)/Inception (2010)-trailer.mkv"_s << true;
        QTest::newRow("featurette suffix")
            << u"Inception (2010)/Inception (2010) - Behind The Scenes-featurette.mkv"_s << true;
        QTest::newRow("suffix upper case") << u"Film (2001)-TRAILER.mp4"_s << true;
        QTest::newRow("numbered suffix") << u"Film (2001)-deleted2.mkv"_s << true;
        QTest::newRow("Extras folder") << u"Inception (2010)/Extras/Behind the Scenes.mkv"_s << true;
        QTest::newRow("Featurettes folder") << u"Inception (2010)/Featurettes/Making Of.mkv"_s << true;
        QTest::newRow("Trailers folder") << u"Inception (2010)/Trailers/Trailer 1.mkv"_s << true;
        QTest::newRow("Behind The Scenes folder") << u"Film (2001)/Behind The Scenes/Clip.mkv"_s << true;
        QTest::newRow("Deleted Scenes folder") << u"Film (2001)/Deleted Scenes/Clip.mkv"_s << true;
        QTest::newRow("nested extras") << u"Dark/Season 1/Extras/Dark - S01E01 - Making of.mkv"_s << true;
        QTest::newRow("turkish folder") << u"Film (2001)/Kamera Arkası/Klip.mkv"_s << true;
        QTest::newRow("movie") << u"Inception (2010)/Inception (2010).mkv"_s << false;
        QTest::newRow("trailer in title") << u"Trailer Park Boys/Season 1/Trailer Park Boys - S01E01.mkv"_s << false;
        QTest::newRow("hyphen title") << u"Spider-Man (2002).mkv"_s << false;
        QTest::newRow("empty") << QString() << false;
    }
    void extras()
    {
        QFETCH(QString, path);
        QFETCH(bool, extra);
        QCOMPARE(isExtra(path), extra);
        if (extra) {
            QCOMPARE(parseMediaPath(path), ParsedMedia{});
        } else if (!path.isEmpty()) {
            QVERIFY(parseMediaPath(path).kind != ParsedMedia::Kind::Unknown);
        }
    }

    // NFD names (copied from macOS) parse exactly like NFC ones and give NFC titles.
    void unicodeNormalization()
    {
        const QString nfc = u"Dizi Adı/Sezon 1/Bölüm 04.mkv"_s;
        const QString nfd = nfc.normalized(QString::NormalizationForm_D);
        QVERIFY(nfc != nfd);
        const ParsedMedia fromNfd = parseMediaPath(nfd);
        QCOMPARE(fromNfd, parseMediaPath(nfc));
        QCOMPARE(fromNfd.title, u"Dizi Adı"_s);
        QCOMPARE(fromNfd.episode, OptInt(4));
    }

    void cleanTitle_data()
    {
        QTest::addColumn<QString>("raw");
        QTest::addColumn<QString>("expected");

        QTest::newRow("dots") << u"The.Matrix"_s << u"The Matrix"_s;
        QTest::newRow("underscores") << u"rastgele_video"_s << u"Rastgele Video"_s;
        QTest::newRow("dots kept when spaced") << u"Mr. Robot"_s << u"Mr. Robot"_s;
        QTest::newRow("lowercase capitalised") << u"the office us"_s << u"The Office US"_s;
        QTest::newRow("uk") << u"the.office.uk"_s << u"The Office UK"_s;
        QTest::newRow("mixed case kept") << u"iCarly"_s << u"iCarly"_s;
        QTest::newRow("not every word capitalised") << u"Lord of the Rings"_s << u"Lord of the Rings"_s;
        QTest::newRow("turkish lowercase") << u"ölümlü dünya"_s << u"Ölümlü Dünya"_s;
        QTest::newRow("dotless capital") << u"ışıklar"_s << u"Işıklar"_s;
        QTest::newRow("square tags") << u"Movie [YTS] [1080p]"_s << u"Movie"_s;
        QTest::newRow("curly tags") << u"Movie {imdb-tt123}"_s << u"Movie"_s;
        QTest::newRow("paren tags") << u"Movie (1080p x265)"_s << u"Movie"_s;
        QTest::newRow("kept parens") << u"The Office (US)"_s << u"The Office (US)"_s;
        QTest::newRow("tag list") << u"Name.720p.x264.HEVC.BluRay.WEB-DL.WEBRip.HDR.DV.AAC.DTS.REMUX.PROPER.REPACK"_s
                                  << u"Name"_s;
        QTest::newRow("tag x265") << u"Name x265"_s << u"Name"_s;
        QTest::newRow("tag WEBRip") << u"Name.WEBRip"_s << u"Name"_s;
        QTest::newRow("tag REPACK") << u"Name REPACK"_s << u"Name"_s;
        QTest::newRow("tag DTS") << u"Name.DTS"_s << u"Name"_s;
        QTest::newRow("trailing separators") << u"Dark - "_s << u"Dark"_s;
        QTest::newRow("word containing tag kept") << u"Dvorak Avcı"_s << u"Dvorak Avcı"_s;
        QTest::newRow("web alone kept") << u"Charlotte's Web"_s << u"Charlotte's Web"_s;
        QTest::newRow("only tags") << u"1080p.x264"_s << QString();
        QTest::newRow("empty") << QString() << QString();
    }
    void cleanTitle()
    {
        QFETCH(QString, raw);
        QFETCH(QString, expected);
        QCOMPARE(cleanMediaTitle(raw), expected);
    }

    // Episodes of one series in different season folders share the key; other series or roots do not.
    void seriesGroupKeys()
    {
        const QString s1 = parseMediaPath(u"Dark/Season 1/Dark - S01E01.mkv"_s).seriesGroupKey;
        const QString s2 = parseMediaPath(u"Dark/Season 2/dark.s02e05.mkv"_s).seriesGroupKey;
        const QString s3 = parseMediaPath(u"Dark/Season 3/S03E01.mkv"_s).seriesGroupKey;
        QCOMPARE(s1, u"dark|Dark"_s);
        QCOMPARE(s2, s1);
        QCOMPARE(s3, s1);

        // Turkish letters fold: "DİZİ ADI" and "Dizi Adı" are one series.
        const QString t1 = parseMediaPath(u"Diziler/Dizi Adı/Sezon 1/Bölüm 01.mkv"_s).seriesGroupKey;
        const QString t2 = parseMediaPath(u"Diziler/Dizi Adı/Sezon 2/DİZİ ADI - S02E01.mkv"_s).seriesGroupKey;
        QCOMPARE(t1, u"dizi adi|Diziler/Dizi Adı"_s);
        QCOMPARE(t2, t1);

        // Severance: year folder and S01 folder.
        QCOMPARE(parseMediaPath(u"Severance (2022)/S01/Severance.S01E01.mkv"_s).seriesGroupKey,
                 u"severance|Severance (2022)"_s);
        QCOMPARE(parseMediaPath(u"Severance (2022)/S02/Severance.S02E03.mkv"_s).seriesGroupKey,
                 u"severance|Severance (2022)"_s);

        // Same name, different roots (US and UK Office in their own folders) stay apart.
        const QString us = parseMediaPath(u"US/The Office/Season 1/The Office - S01E01.mkv"_s).seriesGroupKey;
        const QString uk = parseMediaPath(u"UK/The Office/Season 1/The Office - S01E01.mkv"_s).seriesGroupKey;
        QVERIFY(us != uk);

        // No series folder: the name alone; a category folder is not a series root.
        QCOMPARE(parseMediaPath(u"Breaking.Bad.S01E02.720p.mkv"_s).seriesGroupKey, u"breaking bad"_s);
        QCOMPARE(parseMediaPath(u"Diziler/Breaking.Bad.S01E03.mkv"_s).seriesGroupKey, u"breaking bad"_s);
        QCOMPARE(parseMediaPath(u"Breaking Bad/Breaking.Bad.S01E03.mkv"_s).seriesGroupKey,
                 u"breaking bad|Breaking Bad"_s);

        // Movies have no key.
        QVERIFY(parseMediaPath(u"The.Matrix.1999.mkv"_s).seriesGroupKey.isEmpty());

        QCOMPARE(seriesGroupKey(u"The.Office (US)", u""), u"the office us"_s);
        QCOMPARE(seriesGroupKey(u"Işık", u"A/B"), u"isik|A/B"_s);
    }

    void videoFile_data()
    {
        QTest::addColumn<QString>("name");
        QTest::addColumn<bool>("expected");

        for (const char *ext : {"mkv", "mp4", "m4v", "avi", "mov", "webm", "ts", "m2ts", "wmv"}) {
            const QString lower = QString::fromLatin1(ext);
            QTest::addRow("%s", ext) << u"Film."_s + lower << true;
            QTest::addRow("%s upper", ext) << u"Film."_s + lower.toUpper() << true;
        }
        QTest::newRow("mixed case") << u"Film.Mkv"_s << true;
        QTest::newRow("srt") << u"Film.srt"_s << false;
        QTest::newRow("nfo") << u"Film.nfo"_s << false;
        QTest::newRow("jpg") << u"poster.jpg"_s << false;
        QTest::newRow("mpg not listed") << u"Film.mpg"_s << false;
        QTest::newRow("partial") << u"Film.mkv.part"_s << false;
        QTest::newRow("no extension") << u"mkv"_s << false;
        QTest::newRow("only extension") << u".mkv"_s << false;
        QTest::newRow("tsx") << u"Film.tsx"_s << false;
        QTest::newRow("empty") << QString() << false;
    }
    void videoFile()
    {
        QFETCH(QString, name);
        QFETCH(bool, expected);
        QCOMPARE(isVideoFile(name), expected);
    }

    void sample_data()
    {
        QTest::addColumn<QString>("name");
        QTest::addColumn<qint64>("size");
        QTest::addColumn<bool>("expected");

        QTest::newRow("small sample") << u"Movie.2010.sample.mkv"_s << qint64(20'000'000) << true;
        QTest::newRow("upper case") << u"SAMPLE.mkv"_s << qint64(1) << true;
        QTest::newRow("inside word") << u"movie-Sample01.mkv"_s << qint64(1000) << true;
        QTest::newRow("just under limit") << u"sample.mkv"_s << kSampleMaxBytes - 1 << true;
        QTest::newRow("at limit") << u"sample.mkv"_s << kSampleMaxBytes << false;
        QTest::newRow("large sample") << u"sample.mkv"_s << qint64(4'000'000'000) << false;
        QTest::newRow("small non-sample") << u"Movie.2010.mkv"_s << qint64(1000) << false;
        QTest::newRow("empty name") << QString() << qint64(0) << false;
    }
    void sample()
    {
        QFETCH(QString, name);
        QFETCH(qint64, size);
        QFETCH(bool, expected);
        QCOMPARE(isSample(name, size), expected);
    }

    // Fix round 2 (QA re-check 1): series names that start with a number keep the episode after the name.
    void numericSeriesNames_data()
    {
        addColumns();
        row("24", u"24/Season 1/24 - 01.mkv"_s, Kind::Episode, u"24"_s, kNone, 1, 1);
        row("9-1-1", u"9-1-1/Season 1/9-1-1 - 01.mkv"_s, Kind::Episode, u"9-1-1"_s, kNone, 1, 1);
        row("1883", u"1883/Season 1/1883 - 01.mkv"_s, Kind::Episode, u"1883"_s, kNone, 1, 1);
        row("1923 year-like", u"1923/Season 2/1923 - 03.mkv"_s, Kind::Episode, u"1923"_s, kNone, 2, 3);
        row("13 Reasons Why", u"13 Reasons Why/Season 1/13 Reasons Why - 01.mkv"_s, Kind::Episode, u"13 Reasons Why"_s,
            kNone, 1, 1);
        row("3 Body Problem", u"3 Body Problem/Season 1/3 Body Problem - 02.mkv"_s, Kind::Episode, u"3 Body Problem"_s,
            kNone, 1, 2);
        row("dotted name", u"3 Body Problem/Season 1/3.Body.Problem.05.mkv"_s, Kind::Episode, u"3 Body Problem"_s,
            kNone, 1, 5);
        row("Babylon 5", u"Babylon 5/Season 1/Babylon 5 - 01.mkv"_s, Kind::Episode, u"Babylon 5"_s, kNone, 1, 1);
        row("name then word", u"24/Season 2/24 - Bölüm 7.mkv"_s, Kind::Episode, u"24"_s, kNone, 2, 7);
        row("name then TR order", u"1883/Sezon 1/1883 4. Bölüm.mkv"_s, Kind::Episode, u"1883"_s, kNone, 1, 4);
        row("leading number without name", u"24/Season 1/01 - 12-00 AM.mkv"_s, Kind::Episode, u"24"_s, kNone, 1, 1);
        row("name only", u"24/Season 1/24.mkv"_s, Kind::Unknown, QString(), kNone, kNone, kNone);
        row("SxxEyy", u"24/Season 1/24.S01E03.mkv"_s, Kind::Episode, u"24"_s, kNone, 1, 3);
        row("NxNN", u"9-1-1/9-1-1 2x04.mkv"_s, Kind::Episode, u"9-1-1"_s, kNone, 2, 4);
        row("word without season folder", u"1883/1883 Bölüm 5.mkv"_s, Kind::Episode, u"1883"_s, kNone, 1, 5);
    }
    void numericSeriesNames() { checkRow(); }

    // Fix round 2: generic folder names, very short and numeric names are no yearless movies.
    void yearlessStoplist_data()
    {
        addColumns();
        for (const QString &name : {u"Videos"_s, u"Downloads"_s, u"İndirilenler"_s, u"New folder"_s, u"Yeni Klasör"_s,
                                    u"DCIM"_s, u"Masaüstü"_s, u"Filmler"_s, u"tmp"_s, u"a"_s, u"1"_s, u"2019"_s}) {
            QTest::addRow("generic %s", qPrintable(name))
                << name + u'/' + name + u".mkv"_s << Kind::Unknown << QString() << kNone << kNone << kNone;
        }
        row("two letters", u"Up/Up.mkv"_s, Kind::Movie, u"Up"_s, kNone, kNone, kNone);
        row("number title with letters", u"Filmler/Apollo 13/Apollo 13.mkv"_s, Kind::Movie, u"Apollo 13"_s, kNone,
            kNone, kNone);
    }
    void yearlessStoplist() { checkRow(); }

    // Fix round 2: a "Name (Year)" movie folder wins over episode/season words; other such names stay Unknown.
    void movieFolderWins_data()
    {
        addColumns();
        row("Episode 50 (2017)", u"Filmler/Episode 50 (2017)/Episode 50 (2017).mkv"_s, Kind::Movie, u"Episode 50"_s,
            2017, kNone, kNone);
        row("Season 2 movie", u"Season 2 (2014)/Season 2 (2014).mkv"_s, Kind::Movie, u"Season 2"_s, 2014, kNone, kNone);
        row("Bölüm 9 yearless", u"Filmler/Bölüm 9/Bölüm 9.mkv"_s, Kind::Unknown, QString(), kNone, kNone, kNone);
        row("Sezon 1 yearless", u"Filmler/Sezon 1/Sezon 1.mkv"_s, Kind::Unknown, QString(), kNone, kNone, kNone);
        row("Episode 4 yearless", u"Episode 4/Episode 4.mkv"_s, Kind::Unknown, QString(), kNone, kNone, kNone);
    }
    void movieFolderWins() { checkRow(); }

    // Fix round 2: isExtra false positives (a real title whose folder has an extras name).
    void extraFalsePositives_data()
    {
        QTest::addColumn<QString>("path");
        QTest::addColumn<bool>("extra");

        QTest::newRow("sitcom Extras") << u"Diziler/Extras/Season 1/Extras - S01E01.mkv"_s << false;
        QTest::newRow("sitcom Extras, other category") << u"Komedi/Extras/Extras.S02E03.mkv"_s << false;
        QTest::newRow("sitcom Extras at root") << u"Extras/Season 2/Extras - S02E01.mkv"_s << false;
        QTest::newRow("movie Kamera Arkası") << u"Filmler/Kamera Arkası/Kamera Arkası.mkv"_s << false;
        QTest::newRow("movie Trailer in own folder") << u"Arşiv/Trailer/Trailer.mkv"_s << false;
        QTest::newRow("extras folder at library root") << u"Extras/Clip.mkv"_s << false;
        QTest::newRow("extras folder under category") << u"Filmler/Extras/Clip.mkv"_s << false;
        QTest::newRow("yearless Big-Short") << u"Big-Short/Big-Short.mkv"_s << false;
        QTest::newRow("yearless Love-Scene") << u"Filmler/Love-Scene/Love-Scene.mkv"_s << false;
        QTest::newRow("Another-Other") << u"Another-Other/Another-Other.mkv"_s << false;
        QTest::newRow("suffix after folder title") << u"Big/Big-trailer.mkv"_s << true;
        QTest::newRow("suffix after year") << u"Film (2019)-trailer2.mkv"_s << true;
        QTest::newRow("extras in movie") << u"Inception (2010)/Extras/Clip.mkv"_s << true;
        QTest::newRow("sample in movie") << u"Inception (2010)/Sample/sample.mkv"_s << true;
        QTest::newRow("extras in season") << u"Dark/Season 1/Extras/Clip.mkv"_s << true;
    }
    void extraFalsePositives()
    {
        QFETCH(QString, path);
        QFETCH(bool, extra);
        QCOMPARE(isExtra(path), extra);
    }

    void extraFalsePositivesParse()
    {
        const ParsedMedia extras = parseMediaPath(u"Diziler/Extras/Season 1/Extras - S01E01.mkv"_s);
        QCOMPARE(extras.kind, Kind::Episode);
        QCOMPARE(extras.title, u"Extras"_s);
        const ParsedMedia kamera = parseMediaPath(u"Filmler/Kamera Arkası/Kamera Arkası.mkv"_s);
        QCOMPARE(kamera.kind, Kind::Movie);
        QCOMPARE(kamera.title, u"Kamera Arkası"_s);
        QCOMPARE(parseMediaPath(u"Big-Short/Big-Short.mkv"_s).title, u"Big-Short"_s);
    }

    // Fix round 2: seasonAssumed marks a season of 1 that is not in the path.
    void seasonAssumed_data()
    {
        QTest::addColumn<QString>("path");
        QTest::addColumn<bool>("assumed");

        QTest::newRow("TR N. Bölüm") << u"Ezel/Ezel 45. Bölüm.mkv"_s << true;
        QTest::newRow("Bölüm N") << u"Ezel/Ezel - Bölüm 12.mkv"_s << true;
        QTest::newRow("Episode N") << u"Show/Episode 4.mkv"_s << true;
        QTest::newRow("season in name") << u"Ezel/Ezel 2. Sezon 3. Bölüm.mkv"_s << false;
        QTest::newRow("season 1 in name") << u"Ezel/Ezel 1. Sezon 3. Bölüm.mkv"_s << false;
        QTest::newRow("season folder") << u"Dizi Adı/Sezon 1/Bölüm 04.mkv"_s << false;
        QTest::newRow("SxxEyy") << u"Breaking.Bad.S01E02.mkv"_s << false;
        QTest::newRow("NxNN") << u"the.office.us.2x03.mp4"_s << false;
        QTest::newRow("movie") << u"The.Matrix.1999.mkv"_s << false;
        QTest::newRow("unknown") << u"video.mkv"_s << false;
    }
    void seasonAssumed()
    {
        QFETCH(QString, path);
        QFETCH(bool, assumed);
        const ParsedMedia parsed = parseMediaPath(path);
        QCOMPARE(parsed.seasonAssumed, assumed);
        if (assumed) {
            QCOMPARE(parsed.season, OptInt(1));
        }
    }

    // Review: a quality tag after the episode marker is never the episode number.
    void qualityTagAfterEpisode_data()
    {
        addColumns();
        row("TR 1080p", u"Dizi/Sezon 1/Dizi 5. Bölüm 1080p.mkv"_s, Kind::Episode, u"Dizi"_s, kNone, 1, 5);
        row("TR 720p HD", u"Dizi/Sezon 1/Dizi 5. Bölüm 720p HD.mkv"_s, Kind::Episode, u"Dizi"_s, kNone, 1, 5);
        row("TR marker only", u"Dizi/Sezon 1/5. Bölüm 1080p.mkv"_s, Kind::Episode, u"Dizi"_s, kNone, 1, 5);
        row("dotted marker", u"Show/Season 1/Show 5.Bölüm.1080p.mkv"_s, Kind::Episode, u"Show"_s, kNone, 1, 5);
        row("no season folder 720p", u"Ezel/Ezel 1. Bölüm 720p.mkv"_s, Kind::Episode, u"Ezel"_s, kNone, 1, 1);
        row("bracketed tag", u"Ezel/Ezel 1. Bölüm [1080p].mkv"_s, Kind::Episode, u"Ezel"_s, kNone, 1, 1);
        row("2160p", u"Dizi/Sezon 2/Dizi 3. Bölüm 2160p.mkv"_s, Kind::Episode, u"Dizi"_s, kNone, 2, 3);
        row("x264", u"Dizi/Sezon 1/Dizi 7. Bölüm x264.mkv"_s, Kind::Episode, u"Dizi"_s, kNone, 1, 7);
        row("HDTV", u"Dizi/Sezon 1/Dizi 8. Bölüm HDTV.mkv"_s, Kind::Episode, u"Dizi"_s, kNone, 1, 8);
        row("WEB-DL", u"Dizi/Sezon 1/Dizi.9.Bolum.WEB-DL.mkv"_s, Kind::Episode, u"Dizi"_s, kNone, 1, 9);
        row("Bölüm N 1080p", u"Dizi/Sezon 1/Dizi Bölüm 5 1080p.mkv"_s, Kind::Episode, u"Dizi"_s, kNone, 1, 5);
        row("Episode N 720p", u"Show/Season 1/Show Episode 5 720p.mkv"_s, Kind::Episode, u"Show"_s, kNone, 1, 5);
        row("Episode N 720p no season folder", u"Show/Show Episode 5 720p.mkv"_s, Kind::Episode, u"Show"_s, kNone, 1,
            5);
        row("E05.720p", u"Show/Season 1/E05.720p.mkv"_s, Kind::Episode, u"Show"_s, kNone, 1, 5);
        row("trailing number then tag", u"Ezel/Sezon 1/Ezel - 05 720p.mkv"_s, Kind::Episode, u"Ezel"_s, kNone, 1, 5);
        row("numeric name then tag", u"24/Season 1/24 - 03 1080p.mkv"_s, Kind::Episode, u"24"_s, kNone, 1, 3);
        row("marker glued to tag only", u"Dizi/Sezon 1/Bölüm 1080p.mkv"_s, Kind::Unknown, QString(), kNone, kNone,
            kNone);
    }
    void qualityTagAfterEpisode() { checkRow(); }

    void qualityTagKeepsOneGroup()
    {
        QCOMPARE(parseMediaPath(u"Dizi/Sezon 1/Dizi 5. Bölüm 1080p.mkv"_s).seriesGroupKey, u"dizi|Dizi"_s);
        QCOMPARE(parseMediaPath(u"Dizi/Sezon 1/Dizi 6. Bölüm 720p.mkv"_s).seriesGroupKey, u"dizi|Dizi"_s);
    }

    // Review: no series name from a generic/category folder.
    void genericFolderSeriesName_data()
    {
        addColumns();
        row("Filmler Episode", u"Filmler/Episode 4.mkv"_s, Kind::Unknown, QString(), kNone, kNone, kNone);
        row("Downloads Episode", u"Downloads/Episode 4.mkv"_s, Kind::Unknown, QString(), kNone, kNone, kNone);
        row("Videos SxxEyy", u"Videos/S01E01.mkv"_s, Kind::Unknown, QString(), kNone, kNone, kNone);
        row("Downloads season folder", u"Downloads/Season 1/E01.mkv"_s, Kind::Unknown, QString(), kNone, kNone, kNone);
        row("Diziler Bölüm", u"Diziler/Sezon 1/Bölüm 04.mkv"_s, Kind::Unknown, QString(), kNone, kNone, kNone);
        row("name in file under category", u"Downloads/Season 1/Show - E01.mkv"_s, Kind::Episode, u"Show"_s, kNone, 1,
            1);
        row("real series folder", u"Lost/S01E01.mkv"_s, Kind::Episode, u"Lost"_s, kNone, 1, 1);
    }
    void genericFolderSeriesName() { checkRow(); }

    // Review: a year after "Episode N" is a collection movie, not an episode (rule 3b).
    void collectionMovies_data()
    {
        addColumns();
        row("Empire", u"Star Wars/Star.Wars.Episode.5.The.Empire.Strikes.Back.1980.1080p.mkv"_s, Kind::Movie,
            u"Star Wars Episode 5 The Empire Strikes Back"_s, 1980, kNone, kNone);
        row("New Hope", u"Star Wars/Star Wars Episode 4 A New Hope (1977).mkv"_s, Kind::Movie,
            u"Star Wars Episode 4 A New Hope"_s, 1977, kNone, kNone);
        row("TR year after", u"Seri/Seri Bölüm 2 (2015).mkv"_s, Kind::Movie, u"Seri Bölüm 2"_s, 2015, kNone, kNone);
        row("year before is a series year", u"Doctor Who/Doctor Who 2005 Episode 3.mkv"_s, Kind::Episode,
            u"Doctor Who"_s, 2005, 1, 3);
    }
    void collectionMovies() { checkRow(); }

    // T-053: what is searched when the parsed title finds nothing.
    void alternativeTitles_data()
    {
        QTest::addColumn<QString>("path");
        QTest::addColumn<QStringList>("expected");
        const auto row = [](const char *name, const QString &path, const QStringList &expected) {
            QTest::newRow(name) << path << expected;
        };
        row("folder name", u"Jacob's Ladder (1990)/Jacobs Ladder (1990)/Jacobs.Ladder.1990.720p.mp4"_s,
            {u"Jacob's Ladder"_s});
        row("edition",
            u"Leon the Professional - 1994/Leon The Professional Extended (1994)/Leon.the.Professional.Extended.1994.mp4"_s,
            {u"Leon the Professional"_s});
        row("numeral", u"The Godfather Part 3 - 1990/The.Godfather.Part.3.1990.mp4"_s, {u"The Godfather Part III"_s});
        row("director's cut", u"Alien.Directors.Cut.1979.mkv"_s, {u"Alien"_s});
        row("two editions", u"Alien (Extended Remastered) 1979.mkv"_s, {u"Alien"_s});
        row("edition words inside a title", u"Uncut.Gems.2019.mkv"_s, {});
        row("final alone is a title word", u"Son.Final.2019.mkv"_s, {});
        row("folder of another year", u"Alien Quadrilogy (2003)/Alien.1979.mkv"_s, {});
        row("folder without a year", u"Ridley Scott/Alien.1979.mkv"_s, {});
        row("category folder", u"Filmler 1979/Alien.1979.mkv"_s, {});
    }
    void alternativeTitles()
    {
        QFETCH(QString, path);
        QFETCH(QStringList, expected);
        const ParsedMedia parsed = parseMediaPath(path);
        QCOMPARE(parsed.kind, Kind::Movie);
        QCOMPARE(alternativeMovieTitles(path, parsed.title, parsed.year), expected);
    }

    void sampleLimitIs150MiB() { QCOMPARE(kSampleMaxBytes, qint64(157'286'400)); }

    void foldsUsedForKeyMatchTextNormalize()
    {
        const ParsedMedia parsed = parseMediaPath(u"Çağ.S01E01.mkv"_s);
        QCOMPARE(parsed.seriesGroupKey, TextNormalize::foldKey(parsed.title));
        QCOMPARE(parsed.seriesGroupKey, u"cag"_s);
    }
};

QTEST_GUILESS_MAIN(TestMediaNameParser)
#include "tst_media_name_parser.moc"
