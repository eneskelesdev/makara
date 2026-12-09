// SPDX-License-Identifier: GPL-3.0-or-later
// QA (T-011): independent checks of US-003 / T-011 acceptance criteria for parseMediaPath() and the filters, with
// realistic archive names (scene releases, Turkish names, Plex layouts, Turkish series naming, extras, samples).
#include "MediaNameParser.h"
#include "TextNormalize.h"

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

void movieRow(const char *name, const QString &path, const QString &title, int year)
{
    row(name, path, Kind::Movie, title, year, kNone, kNone);
}

void unknownRow(const char *name, const QString &path)
{
    row(name, path, Kind::Unknown, QString(), kNone, kNone, kNone);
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
    QVERIFY2(parsed.title == title, qPrintable(got));
    QVERIFY2(parsed.year == year, qPrintable(got));
    QVERIFY2(parsed.season == season, qPrintable(got));
    QVERIFY2(parsed.episode == episode, qPrintable(got));
    // Group keys only for episodes; Unknown is fully empty (US-003 table "-" columns).
    QVERIFY2(parsed.seriesGroupKey.isEmpty() == (kind != Kind::Episode), qPrintable(got));
    if (kind == Kind::Unknown) {
        QVERIFY2(parsed == ParsedMedia{}, qPrintable(got));
    }
}

QString keyOf(const QString &path)
{
    return parseMediaPath(path).seriesGroupKey;
}
} // namespace

class TestMediaNameParserQa : public QObject
{
    Q_OBJECT

private slots:
    // ---- US-003 table, verbatim; the series rows also have to carry a group key ------------------------------------
    void qaProductTable_data()
    {
        addColumns();
        movieRow("t1", u"Filmler/Inception (2010)/Inception (2010).mkv"_s, u"Inception"_s, 2010);
        movieRow("t2", u"The.Matrix.1999.1080p.BluRay.x264.mkv"_s, u"The Matrix"_s, 1999);
        movieRow("t3", u"Blade Runner 2049 (2017) [2160p].mkv"_s, u"Blade Runner 2049"_s, 2017);
        movieRow("t4", u"2001.A.Space.Odyssey.1968.mkv"_s, u"2001 A Space Odyssey"_s, 1968);
        row("t5", u"Breaking.Bad.S01E02.720p.mkv"_s, Kind::Episode, u"Breaking Bad"_s, kNone, 1, 2);
        row("t6", u"Dark/Season 2/Dark - S02E05 - Lost and Found.mkv"_s, Kind::Episode, u"Dark"_s, kNone, 2, 5);
        row("t7", u"the.office.us.2x03.mp4"_s, Kind::Episode, u"The Office US"_s, kNone, 2, 3);
        row("t8", u"Severance (2022)/S01/Severance.S01E01.mkv"_s, Kind::Episode, u"Severance"_s, 2022, 1, 1);
        row("t9", u"Dizi Adı/Sezon 1/Bölüm 04.mkv"_s, Kind::Episode, u"Dizi Adı"_s, kNone, 1, 4);
        unknownRow("t10", u"rastgele_video_final2.mp4"_s);
    }
    void qaProductTable() { checkRow(); }

    // ---- Scene / release names --------------------------------------------------------------------------------------
    void qaSceneNames_data()
    {
        addColumns();
        movieRow("scene x264 group", u"Movie.Name.2019.1080p.BluRay.x264-GROUP.mkv"_s, u"Movie Name"_s, 2019);
        movieRow("uhd remux", u"The.Dark.Knight.2008.2160p.UHD.BluRay.REMUX.HDR.HEVC.Atmos-FGT.mkv"_s,
                 u"The Dark Knight"_s, 2008);
        movieRow("language tag after year", u"Parasite.2019.KOREAN.1080p.BluRay.x264.DTS-HD.MA.5.1-FGT.mkv"_s,
                 u"Parasite"_s, 2019);
        movieRow("web-dl dd5.1", u"Mad.Max.Fury.Road.2015.1080p.WEB-DL.DD5.1.H264-FGT.mkv"_s, u"Mad Max Fury Road"_s,
                 2015);
        movieRow("proper repack", u"Movie.Name.2019.PROPER.REPACK.1080p.mkv"_s, u"Movie Name"_s, 2019);
        movieRow("extended after year", u"movie.name.2019.extended.1080p.mkv"_s, u"Movie Name"_s, 2019);
        movieRow("tags before name", u"1080p.Movie.2019.mkv"_s, u"Movie"_s, 2019);
        movieRow("paren year + bracket tag", u"Movie (2019) [1080p].mkv"_s, u"Movie"_s, 2019);
        movieRow("paren year + two bracket tags", u"Movie (2019) [1080p] [x265].mkv"_s, u"Movie"_s, 2019);
        movieRow("bracket year + bracket tag", u"Movie [2019] [1080p].mkv"_s, u"Movie"_s, 2019);
        movieRow("upper-case extension", u"The.Matrix.1999.MKV"_s, u"The Matrix"_s, 1999);
        row("scene episode", u"Show.Name.S03E10.1080p.WEB-DL.DDP5.1.H.264-NTb.mkv"_s, Kind::Episode, u"Show Name"_s,
            kNone, 3, 10);
    }
    void qaSceneNames() { checkRow(); }

    // ---- Turkish names: characters kept, NFC/NFD agnostic -----------------------------------------------------------
    void qaTurkishNames_data()
    {
        addColumns();
        movieRow("dotted babam", u"Babam.ve.Oğlum.2005.mkv"_s, u"Babam ve Oğlum"_s, 2005);
        movieRow("spaced babam", u"Babam ve Oğlum (2005).mkv"_s, u"Babam ve Oğlum"_s, 2005);
        movieRow("babam in Plex folder", u"Filmler/Babam ve Oğlum (2005)/Babam ve Oğlum.mkv"_s, u"Babam ve Oğlum"_s,
                 2005);
        movieRow("capital dotted I kept", u"İstanbul Hatırası (2010).mkv"_s, u"İstanbul Hatırası"_s, 2010);
        movieRow("lower dotless i capitalised", u"ışıklar.sönmesin.1996.mkv"_s, u"Işıklar Sönmesin"_s, 1996);
        movieRow("NFD input", u"Babam.ve.Oğlum.2005.mkv"_s, u"Babam ve Oğlum"_s, 2005);
        row("turkish series SxxEyy", u"Diziler/Muhteşem Yüzyıl/Sezon 1/Muhteşem Yüzyıl - S01E02.mkv"_s, Kind::Episode,
            u"Muhteşem Yüzyıl"_s, kNone, 1, 2);
        row("ordinal folders", u"Dizi/Sezon 2/2. Bölüm.mkv"_s, Kind::Episode, u"Dizi"_s, kNone, 2, 2);
        row("ordinal season folder", u"Dizi/1. Sezon/Bölüm 3.mkv"_s, Kind::Episode, u"Dizi"_s, kNone, 1, 3);
        row("name + Bölüm", u"Dizi Adı/Sezon 1/Dizi Adı - Bölüm 05.mkv"_s, Kind::Episode, u"Dizi Adı"_s, kNone, 1, 5);
    }
    void qaTurkishNames() { checkRow(); }

    // ---- Series patterns --------------------------------------------------------------------------------------------
    void qaSeriesPatterns_data()
    {
        addColumns();
        row("S01E01", u"Show.S01E01.mkv"_s, Kind::Episode, u"Show"_s, kNone, 1, 1);
        row("1x01", u"Show.Name.1x01.mkv"_s, Kind::Episode, u"Show Name"_s, kNone, 1, 1);
        row("01x05 with dash", u"Show - 01x05.mkv"_s, Kind::Episode, u"Show"_s, kNone, 1, 5);
        row("S01E01E02 first", u"Breaking Bad/Season 1/Breaking.Bad.S01E01E02.mkv"_s, Kind::Episode, u"Breaking Bad"_s,
            kNone, 1, 1);
        row("S01E01-02 first", u"Breaking Bad/Season 1/Breaking.Bad.S01E01-02.mkv"_s, Kind::Episode, u"Breaking Bad"_s,
            kNone, 1, 1);
        row("Season 1/Episode 1", u"Show/Season 1/Episode 1.mkv"_s, Kind::Episode, u"Show"_s, kNone, 1, 1);
        row("Episode 01 - Pilot", u"Show/Season 1/Episode 01 - Pilot.mkv"_s, Kind::Episode, u"Show"_s, kNone, 1, 1);
        row("Sezon 1/Bölüm 1", u"Dizi/Sezon 1/Bölüm 1.mkv"_s, Kind::Episode, u"Dizi"_s, kNone, 1, 1);
        row("NFD Bölüm", u"Dizi/Sezon 1/Bölüm 7.mkv"_s, Kind::Episode, u"Dizi"_s, kNone, 1, 7);
        row("year series name inline", u"Doctor Who (2005) S01E01.mkv"_s, Kind::Episode, u"Doctor Who"_s, 2005, 1, 1);
        row("year series dotted", u"Doctor.Who.2005.S01E01.Rose.720p.mkv"_s, Kind::Episode, u"Doctor Who"_s, 2005, 1,
            1);
        row("year series folder", u"Doctor Who (2005)/Season 1/Doctor Who (2005) - S01E01 - Rose.mkv"_s, Kind::Episode,
            u"Doctor Who"_s, 2005, 1, 1);
        row("specials S00", u"Doctor Who/Specials/Doctor Who - S00E01.mkv"_s, Kind::Episode, u"Doctor Who"_s, kNone, 0,
            1);
        row("Season 0 folder", u"Show/Season 0/Show - S00E02.mkv"_s, Kind::Episode, u"Show"_s, kNone, 0, 2);
        row("NxNN in season folder", u"Seinfeld/Season 03/Seinfeld - 3x05 - The Pen.mkv"_s, Kind::Episode,
            u"Seinfeld"_s, kNone, 3, 5);
        row("bare number in season folder", u"Lost/Season 1/01.mkv"_s, Kind::Episode, u"Lost"_s, kNone, 1, 1);
        row("year in file after episode", u"Show.2x03.2019.mkv"_s, Kind::Episode, u"Show"_s, kNone, 2, 3);
        // A movie whose folder or name starts with "Season" is not a season folder / episode.
        movieRow("Season of the Witch", u"Movies/Season of the Witch (2011)/Season.of.the.Witch.2011.mkv"_s,
                 u"Season of the Witch"_s, 2011);
        movieRow("Se7en folder", u"Filmler/Se7en (1995)/Se7en.1995.mkv"_s, u"Se7en"_s, 1995);
        movieRow("1920x1080 is not NxNN", u"Movie.2019.1920x1080.mkv"_s, u"Movie"_s, 2019);
    }
    void qaSeriesPatterns() { checkRow(); }

    // ---- Names that start with / are a number -----------------------------------------------------------------------
    void qaNumericNames_data()
    {
        addColumns();
        movieRow("1917 paren", u"1917 (2019).mkv"_s, u"1917"_s, 2019);
        movieRow("1917 dotted release", u"1917.2019.1080p.mkv"_s, u"1917"_s, 2019);
        movieRow("2001 spaced", u"2001 A Space Odyssey 1968.mkv"_s, u"2001 A Space Odyssey"_s, 1968);
        movieRow("2012 movie", u"2012.2009.mkv"_s, u"2012"_s, 2009);
        movieRow("Blade Runner 2049 dotted", u"Blade.Runner.2049.2017.mkv"_s, u"Blade Runner 2049"_s, 2017);
        movieRow("Apollo 13", u"Apollo.13.1995.mkv"_s, u"Apollo 13"_s, 1995);
        movieRow("Ocean's 11", u"Ocean's 11 (2001).mkv"_s, u"Ocean's 11"_s, 2001);
        // A bare year is a name, not "nothing with year": no guess (task decision).
        unknownRow("1917 alone", u"1917.mkv"_s);
    }
    void qaNumericNames() { checkRow(); }

    // ---- Year bounds 1900-2099 --------------------------------------------------------------------------------------
    void qaYearBounds_data()
    {
        addColumns();
        movieRow("1900", u"Film.1900.mkv"_s, u"Film"_s, 1900);
        movieRow("2099", u"Film.2099.mkv"_s, u"Film"_s, 2099);
        unknownRow("1899", u"Film.1899.mkv"_s);
        unknownRow("2100", u"Film.2100.mkv"_s);
        unknownRow("5 digits", u"Film.19999.mkv"_s);
        unknownRow("year glued to digits", u"Film.12019.mkv"_s);
    }
    void qaYearBounds() { checkRow(); }

    // ---- Extras, trailers, junk -> never a fake movie/episode ------------------------------------------------------
    void qaExtrasAndJunk_data()
    {
        addColumns();
        unknownRow("featurettes folder", u"Inception (2010)/Featurettes/Making Of.mkv"_s);
        unknownRow("extras folder", u"Inception (2010)/Extras/Behind the Scenes.mkv"_s);
        unknownRow("trailers folder", u"Inception (2010)/Trailers/Trailer 1.mkv"_s);
        unknownRow("sample folder", u"Inception (2010)/Sample/sample.mkv"_s);
        unknownRow("extras in season folder", u"Show/Season 1/Behind the scenes.mkv"_s);
        unknownRow("camera clip", u"VID_20190101_123456.mp4"_s);
        unknownRow("camera timestamp", u"20190615_142033.mp4"_s);
        unknownRow("gopro", u"GOPR0123.MP4"_s);
        unknownRow("plain word", u"video.mkv"_s);
        unknownRow("tag after quality", u"Film.1080p.2019.mkv"_s); // documented limitation
        unknownRow("empty", QString());
        unknownRow("slash", u"/"_s);
        unknownRow("dot", u"."_s);
    }
    void qaExtrasAndJunk() { checkRow(); }

    // ---- AC4: same series in different season folders -> same key ---------------------------------------------------
    void qaGroupKeyAcrossSeasons_data()
    {
        QTest::addColumn<QString>("first");
        QTest::addColumn<QString>("second");
        QTest::newRow("Season N + SxxEyy")
            << u"TV/Show/Season 1/Show - S01E01.mkv"_s << u"TV/Show/Season 2/Show - S02E01.mkv"_s;
        QTest::newRow("release season folders") << u"TV/Show/Show.S01.1080p.BluRay/Show.S01E01.1080p.mkv"_s
                                                << u"TV/Show/Show.S02.1080p.WEB-DL/Show.S02E01.1080p.mkv"_s;
        QTest::newRow("S1 and Season 2") << u"TV/Show/S1/Show - S01E01.mkv"_s
                                         << u"TV/Show/Season 2/Show - S02E01.mkv"_s;
        QTest::newRow("Sezon N/Bölüm NN") << u"Dizi Adı/Sezon 1/Bölüm 04.mkv"_s << u"Dizi Adı/Sezon 2/Bölüm 01.mkv"_s;
        QTest::newRow("N. Sezon/N. Bölüm")
            << u"Dizi Adı/1. Sezon/Dizi Adı 5. Bölüm.mkv"_s << u"Dizi Adı/2. Sezon/Dizi Adı 1. Bölüm.mkv"_s;
        QTest::newRow("specials + season")
            << u"Doctor Who/Specials/Doctor Who - S00E01.mkv"_s << u"Doctor Who/Season 1/Doctor Who - S01E01.mkv"_s;
        QTest::newRow("dotted ascii vs turkish name")
            << u"Diziler/Muhteşem Yüzyıl/Sezon 1/Muhtesem.Yuzyil.S01E01.mkv"_s
            << u"Diziler/Muhteşem Yüzyıl/Sezon 2/Muhteşem Yüzyıl - S02E01.mkv"_s;
        QTest::newRow("lower vs title case file") << u"Diziler/Kurtlar Vadisi/Sezon 1/kurtlar.vadisi.s01e02.mkv"_s
                                                  << u"Diziler/Kurtlar Vadisi/Sezon 2/Kurtlar.Vadisi.S02E01.mkv"_s;
        QTest::newRow("year in folder only on one") << u"Severance (2022)/S01/Severance.S01E01.mkv"_s
                                                    << u"Severance (2022)/S02/Severance (2022) - S02E01.mkv"_s;
        // Common Turkish rip naming: the file name repeats the season ("Dizi Adı 1. Sezon 5. Bölüm").
        QTest::newRow("TR: name N. Sezon N. Bölüm") << u"Dizi Adı/Sezon 1/Dizi Adı 1. Sezon 5. Bölüm.mkv"_s
                                                    << u"Dizi Adı/Sezon 2/Dizi Adı 2. Sezon 1. Bölüm.mkv"_s;
        QTest::newRow("TR: dotted N.Sezon.N.Bolum")
            << u"Dizi Adı/Sezon 1/Dizi.Adi.1.Sezon.5.Bolum.mkv"_s << u"Dizi Adı/Sezon 2/Dizi.Adi.2.Sezon.1.Bolum.mkv"_s;
        QTest::newRow("EN: Season N Episode N")
            << u"Show/Season 1/Show - Season 1 - Episode 5.mkv"_s << u"Show/Season 2/Show - Season 2 - Episode 1.mkv"_s;
    }
    void qaGroupKeyAcrossSeasons()
    {
        QFETCH(QString, first);
        QFETCH(QString, second);
        const ParsedMedia a = parseMediaPath(first);
        const ParsedMedia b = parseMediaPath(second);
        const QString got = describe(a) + u" | "_s + describe(b);
        QVERIFY2(a.kind == Kind::Episode && b.kind == Kind::Episode, qPrintable(got));
        QVERIFY2(!a.seriesGroupKey.isEmpty(), qPrintable(got));
        QVERIFY2(a.seriesGroupKey == b.seriesGroupKey, qPrintable(got));
        // Same series -> the same display/search title as well (TMDB search uses it, US-004).
        QVERIFY2(TextNormalize::foldKey(a.title) == TextNormalize::foldKey(b.title), qPrintable(got));
    }

    // Series name must not carry the season words of the file name (display + TMDB search term).
    void qaSeasonWordsNotInTitle_data()
    {
        addColumns();
        row("TR name N. Sezon N. Bölüm", u"Dizi Adı/Sezon 1/Dizi Adı 1. Sezon 5. Bölüm.mkv"_s, Kind::Episode,
            u"Dizi Adı"_s, kNone, 1, 5);
        row("EN Season N Episode N", u"Show/Season 1/Show - Season 1 - Episode 5.mkv"_s, Kind::Episode, u"Show"_s,
            kNone, 1, 5);
    }
    void qaSeasonWordsNotInTitle() { checkRow(); }

    // Same name, different series folders -> different groups (US-020: "aynı klasör kökündeki").
    void qaGroupKeySeparatesRoots()
    {
        QVERIFY(keyOf(u"Arsiv A/Show/Season 1/Show - S01E01.mkv"_s) !=
                keyOf(u"Arsiv B/Show/Season 1/Show - S01E01.mkv"_s));
        // Different series in the same category folder stay apart.
        QVERIFY(keyOf(u"Diziler/Dark.S01E01.mkv"_s) != keyOf(u"Diziler/Lost.S01E01.mkv"_s));
        // Folded name: Turkish-insensitive (I/ı/İ/i, ş/s, ğ/g ...).
        QCOMPARE(keyOf(u"IŞIK.S01E01.mkv"_s), keyOf(u"ışık.S01E02.mkv"_s));
        QCOMPARE(keyOf(u"Işık.S01E01.mkv"_s), TextNormalize::foldKey(u"isik"));
    }

    // Movies and Unknown never get a group key; episodes always do.
    void qaGroupKeyOnlyForEpisodes()
    {
        QVERIFY(parseMediaPath(u"Filmler/Inception (2010)/Inception (2010).mkv"_s).seriesGroupKey.isEmpty());
        QVERIFY(parseMediaPath(u"video.mkv"_s).seriesGroupKey.isEmpty());
        QVERIFY(!parseMediaPath(u"Lost/S01E01.mkv"_s).seriesGroupKey.isEmpty());
    }

    // ---- AC5: filters -----------------------------------------------------------------------------------------------
    void qaVideoFile_data()
    {
        QTest::addColumn<QString>("name");
        QTest::addColumn<bool>("video");
        for (const char *ext : {"mkv", "mp4", "m4v", "avi", "mov", "webm", "ts", "m2ts", "wmv"}) {
            const QString lower = QString::fromLatin1(ext);
            QTest::addRow("%s", ext) << u"Film (2019)."_s + lower << true;
            QTest::addRow("%s upper", ext) << u"FİLM."_s + lower.toUpper() << true;
        }
        QTest::newRow("mixed case") << u"a.MkV"_s << true;
        QTest::newRow("turkish name") << u"Babam ve Oğlum.mkv"_s << true;
        QTest::newRow("srt") << u"Film.srt"_s << false;
        QTest::newRow("nfo") << u"Film.nfo"_s << false;
        QTest::newRow("jpg") << u"poster.jpg"_s << false;
        QTest::newRow("partial download") << u"Film.mkv.part"_s << false;
        QTest::newRow("mpg not listed") << u"Film.mpg"_s << false;
        QTest::newRow("flv not listed") << u"Film.flv"_s << false;
        QTest::newRow("no extension") << u"mkv"_s << false;
        QTest::newRow("only extension") << u".mkv"_s << false;
        QTest::newRow("trailing dot") << u"Film.mkv."_s << false;
        QTest::newRow("trailing space") << u"Film.mkv "_s << false;
        QTest::newRow("ext as name part") << u"mkv.txt"_s << false;
        QTest::newRow("empty") << QString() << false;
    }
    void qaVideoFile()
    {
        QFETCH(QString, name);
        QFETCH(bool, video);
        QCOMPARE(isVideoFile(name), video);
    }

    void qaSample_data()
    {
        QTest::addColumn<QString>("name");
        QTest::addColumn<qint64>("size");
        QTest::addColumn<bool>("sample");
        constexpr qint64 kMb = 1024LL * 1024;
        QTest::newRow("scene sample small") << u"movie.name.2019.1080p-sample.mkv"_s << 40 * kMb << true;
        QTest::newRow("upper case") << u"SAMPLE.mkv"_s << kMb << true;
        QTest::newRow("turkish dotted capital") << u"SAMPLE-İstanbul.mkv"_s << kMb << true;
        QTest::newRow("just below limit") << u"sample.mkv"_s << kSampleMaxBytes - 1 << true;
        QTest::newRow("at limit") << u"sample.mkv"_s << kSampleMaxBytes << false;
        QTest::newRow("big sample-named file") << u"sample.mkv"_s << 4000 * kMb << false;
        QTest::newRow("zero bytes") << u"sample.mkv"_s << qint64(0) << true;
        QTest::newRow("small non-sample") << u"Film.2019.mkv"_s << kMb << false;
        QTest::newRow("empty name") << QString() << kMb << false;
    }
    void qaSample()
    {
        QFETCH(QString, name);
        QFETCH(qint64, size);
        QFETCH(bool, sample);
        QCOMPARE(isSample(name, size), sample);
    }

    // ---- Robustness -------------------------------------------------------------------------------------------------
    void qaLongAndOddInputsDoNotCrash()
    {
        const QString longName = QString(u"a."_s).repeated(5000) + u"2019.mkv"_s;
        const ParsedMedia m = parseMediaPath(longName);
        QCOMPARE(m.kind, Kind::Movie);
        QCOMPARE(m.year, OptInt(2019));

        const QString deep = QString(u"x/"_s).repeated(500) + u"Show.S01E01.mkv"_s;
        QCOMPARE(parseMediaPath(deep).kind, Kind::Episode);

        // Control characters, lone surrogates, emoji: no crash, a sane kind.
        for (const QString &odd : {u"\t\n.mkv"_s, QString(QChar(0xD800)) + u".2019.mkv"_s, u"🎬 Film (2019).mkv"_s,
                                   u"[]{}().mkv"_s, u"(2019).mkv"_s, u"S01E01.mkv"_s}) {
            const ParsedMedia p = parseMediaPath(odd);
            QVERIFY2(p.kind != Kind::Movie || !p.title.isEmpty(), qPrintable(describe(p)));
            QVERIFY2(p.kind != Kind::Episode || !p.title.isEmpty(), qPrintable(describe(p)));
        }
        // A year with nothing in front is no movie; an episode with no name anywhere is no episode.
        QCOMPARE(parseMediaPath(u"(2019).mkv"_s).kind, Kind::Unknown);
        QCOMPARE(parseMediaPath(u"S01E01.mkv"_s).kind, Kind::Unknown);
    }

    // ---- Fix round 1 re-check ---------------------------------------------------------------------------------------
    void qaRound1Layouts_data()
    {
        addColumns();
        // Turkish layouts now accepted.
        row("TR no season folder", u"Ezel/Ezel 1. Bölüm.mkv"_s, Kind::Episode, u"Ezel"_s, kNone, 1, 1);
        row("TR no season folder + season", u"Ezel/Ezel 2. Sezon 3. Bölüm.mkv"_s, Kind::Episode, u"Ezel"_s, kNone, 2,
            3);
        row("TR name - NN in season folder", u"Diziler/Ezel/Sezon 1/Ezel - 01.mkv"_s, Kind::Episode, u"Ezel"_s, kNone,
            1, 1);
        unknownRow("TR category folder", u"Diziler/Ezel 1. Bölüm.mkv"_s);
        unknownRow("TR bare E07 without season folder", u"Ezel/E07.mkv"_s);
        // Series names that start with a number, "Name - NN" in a season folder: the episode is NN, not the name.
        row("24 - 01", u"24/Season 1/24 - 01.mkv"_s, Kind::Episode, u"24"_s, kNone, 1, 1);
        row("9-1-1 - 01", u"9-1-1/Season 1/9-1-1 - 01.mkv"_s, Kind::Episode, u"9-1-1"_s, kNone, 1, 1);
        row("1883 - 01", u"1883/Season 1/1883 - 01.mkv"_s, Kind::Episode, u"1883"_s, kNone, 1, 1);
        row("13 Reasons Why - 01", u"13 Reasons Why/Season 1/13 Reasons Why - 01.mkv"_s, Kind::Episode,
            u"13 Reasons Why"_s, kNone, 1, 1);
        row("3 Body Problem - 02", u"3 Body Problem/Season 1/3 Body Problem - 02.mkv"_s, Kind::Episode,
            u"3 Body Problem"_s, kNone, 1, 2);
        row("Babylon 5 - 01", u"Babylon 5/Season 1/Babylon 5 - 01.mkv"_s, Kind::Episode, u"Babylon 5"_s, kNone, 1, 1);
        row("leading number episode", u"24/Season 1/01 - 12-00 AM.mkv"_s, Kind::Episode, u"24"_s, kNone, 1, 1);
        // Movies with numbers / season-like words are still movies.
        movieRow("Ocean's 11", u"Filmler/Ocean's 11 (2001)/Ocean's 11 (2001).mkv"_s, u"Ocean's 11"_s, 2001);
        movieRow("300 Plex", u"Filmler/300 (2006)/300.mkv"_s, u"300"_s, 2006);
        movieRow("Season of the Witch", u"Season of the Witch (2011).mkv"_s, u"Season of the Witch"_s, 2011);
        movieRow("Sezon/ as plain folder", u"Sezon/Film (2019).mkv"_s, u"Film"_s, 2019);
        movieRow("Kamera Arkası title", u"Kamera Arkası (2015).mkv"_s, u"Kamera Arkası"_s, 2015);
        movieRow("Kamera Arkası Plex folder", u"Filmler/Kamera Arkası (2015)/Kamera.Arkasi.2015.mkv"_s,
                 u"Kamera Arkasi"_s, 2015);
        movieRow("-Short inside title", u"The-Big-Short-2015.mkv"_s, u"The-Big-Short"_s, 2015);
        movieRow("-other before year", u"Something-other.2019.mkv"_s, u"Something-other"_s, 2019);
        // Yearless movie: file named like its folder (orchestrator decision).
        row("yearless own folder", u"Filmler/İstanbul Hatırası/İstanbul Hatırası.mkv"_s, Kind::Movie,
            u"İstanbul Hatırası"_s, kNone, kNone, kNone);
        row("yearless with tags", u"Filmler/İstanbul Hatırası/İstanbul Hatırası.1080p.BluRay.mkv"_s, Kind::Movie,
            u"İstanbul Hatırası"_s, kNone, kNone, kNone);
        row("yearless number title", u"Filmler/Apollo 13/Apollo 13.mkv"_s, Kind::Movie, u"Apollo 13"_s, kNone, kNone,
            kNone);
        unknownRow("yearless in season folder", u"Breaking Bad/Season 1/Breaking Bad.mkv"_s);
        unknownRow("yearless category folder", u"Filmler/Inception.mkv"_s);
        // Plex extras.
        unknownRow("trailer suffix", u"Inception (2010)/Inception (2010)-trailer.mkv"_s);
        unknownRow("trailer suffix with number", u"Film (2019)-trailer2.mkv"_s);
        unknownRow("featurette suffix", u"Inception (2010)/Inception (2010) - Behind The Scenes-featurette.mkv"_s);
    }
    void qaRound1Layouts() { checkRow(); }

    void qaRound1TurkishGroupKey()
    {
        QCOMPARE(keyOf(u"Ezel/Ezel 1. Bölüm.mkv"_s), keyOf(u"Ezel/Ezel 2. Sezon 3. Bölüm.mkv"_s));
        QCOMPARE(keyOf(u"Ezel/Ezel 1. Bölüm.mkv"_s), keyOf(u"Ezel/Ezel.S01E02.mkv"_s));
    }

    // A real series/movie whose own folder has an "extras" name must not vanish (T-012 filters isExtra like samples,
    // so a true here means the file never reaches the library or Unmatched, US-019).
    void qaRound1IsExtraFalsePositives_data()
    {
        QTest::addColumn<QString>("path");
        QTest::addColumn<bool>("extra");
        QTest::newRow("Extras folder in movie") << u"Inception (2010)/Extras/Behind the Scenes.mkv"_s << true;
        QTest::newRow("Ekstralar") << u"Film (2019)/Ekstralar/Röportaj.mkv"_s << true;
        QTest::newRow("Plex movie folder Kamera Arkası (2015)")
            << u"Filmler/Kamera Arkası (2015)/Kamera Arkası (2015).mkv"_s << false;
        QTest::newRow("series named Extras (2005 sitcom)") << u"Diziler/Extras/Season 1/Extras - S01E01.mkv"_s << false;
        QTest::newRow("movie Kamera Arkası, own folder") << u"Filmler/Kamera Arkası/Kamera Arkası.mkv"_s << false;
    }
    void qaRound1IsExtraFalsePositives()
    {
        QFETCH(QString, path);
        QFETCH(bool, extra);
        QCOMPARE(isExtra(path), extra);
    }

    // ---- Fix round 2 re-check ---------------------------------------------------------------------------------------
    void qaRound2Layouts_data()
    {
        addColumns();
        // Series name stripped before the episode number; numbers inside the name never win.
        row("24 - 101", u"24/Season 1/24 - 101.mkv"_s, Kind::Episode, u"24"_s, kNone, 1, 101);
        row("24 NxNN", u"TV/24/Season 2/24 - 2x05.mkv"_s, Kind::Episode, u"24"_s, kNone, 2, 5);
        row("24 N. Bölüm", u"Diziler/24/Sezon 1/24 - 1. Bölüm.mkv"_s, Kind::Episode, u"24"_s, kNone, 1, 1);
        row("Dark - 01 - title", u"Dark/Season 1/Dark - 01 - Secrets.mkv"_s, Kind::Episode, u"Dark"_s, kNone, 1, 1);
        row("series folder with year", u"Dark (2017)/Season 1/Dark (2017) - 01.mkv"_s, Kind::Episode, u"Dark"_s, 2017,
            1, 1);
        unknownRow("name only in season folder", u"24/Season 1/24.mkv"_s);
        // Stoplist / yearless rule.
        row("real yearless title not in stoplist", u"Filmler/Downloaded/Downloaded.mkv"_s, Kind::Movie, u"Downloaded"_s,
            kNone, kNone, kNone);
        row("short real title", u"Filmler/Up/Up.mkv"_s, Kind::Movie, u"Up"_s, kNone, kNone, kNone);
        movieRow("stoplist word with year", u"Filmler/Camera (2014)/Camera (2014).mkv"_s, u"Camera"_s, 2014);
        movieRow("stoplist word with year 2", u"Filmler/Home (2015)/Home.2015.mkv"_s, u"Home"_s, 2015);
        unknownRow("generic folder name", u"Downloads/Downloads.mkv"_s);
        unknownRow("generic folder name TR", u"Yeni Klasör/Yeni Klasör.mkv"_s);
        movieRow("Episode 50 Plex folder", u"Filmler/Episode 50 (2017)/Episode 50 (2017).mkv"_s, u"Episode 50"_s, 2017);
        // Series whose name is an extras word, under a category folder or at the root.
        row("Extras series in category", u"Diziler/Extras/Season 1/Extras - S01E01.mkv"_s, Kind::Episode, u"Extras"_s,
            kNone, 1, 1);
        row("Extras series at root", u"Extras/Extras.S01E01.mkv"_s, Kind::Episode, u"Extras"_s, kNone, 1, 1);
        row("Trailers series in category", u"Diziler/Trailers/Trailers.S01E01.mkv"_s, Kind::Episode, u"Trailers"_s,
            kNone, 1, 1);
        row("Masters of Sex", u"Diziler/Masters of Sex/Season 1/Masters of Sex - S01E01.mkv"_s, Kind::Episode,
            u"Masters of Sex"_s, kNone, 1, 1);
        row("yearless Kamera Arkası movie", u"Filmler/Kamera Arkası/Kamera Arkası.mkv"_s, Kind::Movie,
            u"Kamera Arkası"_s, kNone, kNone, kNone);
        // Nested extras.
        unknownRow("extras two levels", u"Inception (2010)/Extras/Deleted Scenes/x.mkv"_s);
        unknownRow("extras two levels in category", u"Filmler/Inception (2010)/Extras/Deleted Scenes/Scene 1.mkv"_s);
        unknownRow("extras in season folder", u"Breaking Bad/Season 1/Extras/Making.mkv"_s);
    }
    void qaRound2Layouts() { checkRow(); }

    void qaRound2IsExtra_data()
    {
        QTest::addColumn<QString>("path");
        QTest::addColumn<bool>("extra");
        QTest::newRow("nested extras") << u"Inception (2010)/Extras/Deleted Scenes/x.mkv"_s << true;
        QTest::newRow("nested extras in category") << u"Filmler/Inception (2010)/Extras/Deleted Scenes/x.mkv"_s << true;
        QTest::newRow("series extras folder") << u"Breaking Bad/Extras/Breaking Bad - Inside.mkv"_s << true;
        QTest::newRow("Plex suffix after year") << u"Big (1988)-trailer.mkv"_s << true;
        QTest::newRow("Extras series in category") << u"Diziler/Extras/Extras.S01E01.mkv"_s << false;
        QTest::newRow("Interviews series") << u"Diziler/Interviews/Interviews.S01E01.mkv"_s << false;
        QTest::newRow("Big-Short movie") << u"Filmler/Big-Short/Big-Short.mkv"_s << false;
        QTest::newRow("Fragman movie") << u"Filmler/Fragman/Fragman.mkv"_s << false;
    }
    void qaRound2IsExtra()
    {
        QFETCH(QString, path);
        QFETCH(bool, extra);
        QCOMPARE(isExtra(path), extra);
    }

    void qaRound2SeasonAssumed()
    {
        QVERIFY(parseMediaPath(u"Ezel/Ezel 45. Bölüm.mkv"_s).seasonAssumed);
        QVERIFY(!parseMediaPath(u"Ezel/Ezel 2. Sezon 3. Bölüm.mkv"_s).seasonAssumed);
        QVERIFY(!parseMediaPath(u"Ezel/Sezon 1/Ezel 3. Bölüm.mkv"_s).seasonAssumed);
        QVERIFY(!parseMediaPath(u"Ezel/Ezel.S01E01.mkv"_s).seasonAssumed);
        QVERIFY(!parseMediaPath(u"Filmler/Inception (2010)/Inception (2010).mkv"_s).seasonAssumed);
    }

    // ---- QA (T-011, tur 3): quality tags after episode markers, category folders, collections ----------------------
    void qaRound3Layouts_data()
    {
        addColumns();
        row("TR N. Bölüm 1080p", u"Dizi/Sezon 1/Dizi 5. Bölüm 1080p.mkv"_s, Kind::Episode, u"Dizi"_s, kNone, 1, 5);
        row("TR N. Bölüm [1080p]", u"Dizi/Sezon 1/Dizi - 5. Bölüm [1080p].mkv"_s, Kind::Episode, u"Dizi"_s, kNone, 1,
            5);
        row("TR dotted .1080p.WEB-DL", u"Dizi/Sezon 1/Dizi.5.Bolum.1080p.WEB-DL.mkv"_s, Kind::Episode, u"Dizi"_s, kNone,
            1, 5);
        row("TR Bölüm NN - 720p", u"Dizi/Sezon 1/Bölüm 05 - 720p.mkv"_s, Kind::Episode, u"Dizi"_s, kNone, 1, 5);
        row("TR name - NN - 720p", u"Dizi/Sezon 1/Dizi - 05 - 720p.mkv"_s, Kind::Episode, u"Dizi"_s, kNone, 1, 5);
        row("TR name - NN HEVC 10bit", u"Dizi/Sezon 1/Dizi - 05 HEVC 10bit.mkv"_s, Kind::Episode, u"Dizi"_s, kNone, 1,
            5);
        row("TR name NN [x265 10bit]", u"Dizi/Sezon 1/Dizi 05 [x265 10bit].mkv"_s, Kind::Episode, u"Dizi"_s, kNone, 1,
            5);
        row("TR no season folder 720p", u"Ezel/Ezel 12. Bölüm 720p.mkv"_s, Kind::Episode, u"Ezel"_s, kNone, 1, 12);
        row("EN Episode N [1080p]", u"Show/Season 2/Show - Episode 3 [1080p].mkv"_s, Kind::Episode, u"Show"_s, kNone, 2,
            3);
        row("EN .Episode.N.1080p.HEVC", u"Show/Season 2/Show.Episode.3.1080p.HEVC.mkv"_s, Kind::Episode, u"Show"_s,
            kNone, 2, 3);
        row("EN NN [1080p]", u"Show/Season 2/03 [1080p].mkv"_s, Kind::Episode, u"Show"_s, kNone, 2, 3);
        row("EN name - NN - 10bit", u"Show/Season 2/Show - 03 - 10bit.mkv"_s, Kind::Episode, u"Show"_s, kNone, 2, 3);
        // Year-like title with a quality tag after the year.
        movieRow("2012 (2009) Plex", u"Filmler/2012 (2009)/2012.2009.1080p.mkv"_s, u"2012"_s, 2009);
        // Category folders.
        unknownRow("Filmler/Episode 4", u"Filmler/Episode 4.mkv"_s);
        unknownRow("Diziler/Bölüm 1", u"Diziler/Bölüm 1.mkv"_s);
        unknownRow("Diziler/Sezon 1/Bölüm 1", u"Diziler/Sezon 1/Bölüm 1.mkv"_s);
        row("singular Dizi is a series", u"Dizi/Sezon 1/Bölüm 1.mkv"_s, Kind::Episode, u"Dizi"_s, kNone, 1, 1);
        // Series with a year in the folder vs. collection folders of movies.
        row("Doctor Who (2005) leading number", u"Doctor Who (2005)/Season 1/01 - Rose.mkv"_s, Kind::Episode,
            u"Doctor Who"_s, 2005, 1, 1);
        row("Doctor Who (2005) Episode N", u"Doctor Who (2005)/Season 1/Episode 1.mkv"_s, Kind::Episode,
            u"Doctor Who"_s, 2005, 1, 1);
        row("Doctor Who (1963)", u"Doctor Who (1963)/Season 1/Doctor Who - S01E01.mkv"_s, Kind::Episode,
            u"Doctor Who"_s, 1963, 1, 1);
        movieRow("collection: Episode N + year", u"Star Wars/Star.Wars.Episode.5.The.Empire.Strikes.Back.1980.mkv"_s,
                 u"Star Wars Episode 5 The Empire Strikes Back"_s, 1980);
        movieRow("collection: Episode N (year)", u"Star Wars/Star Wars Episode 4 (1977).mkv"_s,
                 u"Star Wars Episode 4"_s, 1977);
        movieRow("collection folder",
                 u"Filmler/Harry Potter Collection/Harry.Potter.and.the.Goblet.of.Fire.2005.1080p.mkv"_s,
                 u"Harry Potter and the Goblet of Fire"_s, 2005);
    }
    void qaRound3Layouts() { checkRow(); }

    void qaRound3GroupKeys()
    {
        QCOMPARE(keyOf(u"Doctor Who (2005)/Season 1/01 - Rose.mkv"_s),
                 keyOf(u"Doctor Who (2005)/Season 2/Doctor Who (2005) - 2x03.mkv"_s));
        QVERIFY(keyOf(u"Doctor Who (2005)/Season 1/Doctor Who - S01E01.mkv"_s) !=
                keyOf(u"Doctor Who (1963)/Season 1/Doctor Who - S01E01.mkv"_s));
        QCOMPARE(keyOf(u"Dizi/Sezon 1/Dizi 5. Bölüm 1080p.mkv"_s), keyOf(u"Dizi/Sezon 2/Dizi - 05 - 720p.mkv"_s));
    }

    // Pure + reentrant: ScanService calls it from a worker thread (task note).
    void qaReentrantAcrossThreads()
    {
        const QStringList paths = {u"Filmler/Inception (2010)/Inception (2010).mkv"_s,
                                   u"Dark/Season 2/Dark - S02E05 - Lost and Found.mkv"_s,
                                   u"Dizi Adı/Sezon 1/Bölüm 04.mkv"_s, u"the.office.us.2x03.mp4"_s};
        std::vector<ParsedMedia> expected;
        for (const QString &p : paths) {
            expected.push_back(parseMediaPath(p));
        }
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

QTEST_GUILESS_MAIN(TestMediaNameParserQa)
#include "tst_media_name_parser_qa.moc"
