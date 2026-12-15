// SPDX-License-Identifier: GPL-3.0-or-later
#include "MediaNameParser.h"

#include "TextNormalize.h"

#include <QHash>
#include <QRegularExpression>
#include <QSet>
#include <QStringList>

#include <algorithm>

#include <array>

using namespace Qt::StringLiterals;

namespace {

constexpr auto kCaseless = QRegularExpression::CaseInsensitiveOption;

constexpr std::array kVideoExtensions = {u"mkv", u"mp4", u"m4v", u"avi", u"mov", u"webm", u"ts", u"m2ts", u"wmv"};

// Patterns use (?<![\p{L}\p{N}]) / (?![\p{L}\p{N}]) for "not inside a word".

// Release tags that end a title. Bare words that also occur in titles ("web", "extended", "dual") are left out.
const QRegularExpression &qualityTag()
{
    static const QRegularExpression re(
        uR"((?<![\p{L}\p{N}])(?:\d{3,4}[pi]|[48]k|uhd|x26[45]|h[ .]?26[45]|hevc|avc|blu-?ray|bdrip|brrip|web[ .-]?dl|webrip|hdtv|)"
        uR"(dvdrip|hdrip|xvid|divx|hdr(?:10\+?)?|dv|dovi|aac|ac3|e-?ac3|ddp?\d?|dts(?:-hd)?|truehd|atmos|remux|proper|)"
        uR"(repack|10bit|8bit)(?![\p{L}\p{N}]))"_s,
        kCaseless);
    return re;
}

const QRegularExpression &yearToken()
{
    static const QRegularExpression re(uR"((?<![\p{L}\p{N}])((?:19|20)\d{2})(?![\p{L}\p{N}]))"_s);
    return re;
}

// A year at the very end of a fragment: "Severance (2022)", "Doctor.Who.2005.", "Show [2019]".
const QRegularExpression &trailingYear()
{
    static const QRegularExpression re(uR"(^(.*?)[ ._-]*[(\[]?(?<![\p{L}\p{N}])((?:19|20)\d{2})[)\]]?[ ._-]*$)"_s);
    return re;
}

const QRegularExpression &bracketYear()
{
    static const QRegularExpression re(uR"(\[\s*((?:19|20)\d{2})\s*\])"_s);
    return re;
}

const QRegularExpression &bracketGroup()
{
    static const QRegularExpression re(uR"(\[[^\]]*\]|\{[^}]*\})"_s);
    return re;
}

const QRegularExpression &emptyParens()
{
    static const QRegularExpression re(uR"(\(\s*\))"_s);
    return re;
}

// 1. S01E02, s1e5, S01.E02, S01E01E02 (first episode).
const QRegularExpression &seasonEpisode()
{
    static const QRegularExpression re(uR"((?<![\p{L}\p{N}])s(\d{1,3})[ ._-]?e(\d{1,4})(?!\d))"_s, kCaseless);
    return re;
}

// 2. 2x03.
const QRegularExpression &crossEpisode()
{
    static const QRegularExpression re(uR"((?<![\p{L}\p{N}])(\d{1,2})x(\d{2,3})(?![\p{L}\p{N}]))"_s, kCaseless);
    return re;
}

// 3. Season folders: "Season 2", "Sezon 1", "S01", "Breaking.Bad.S01.1080p", "Staffel 3".
const QRegularExpression &seasonFolder()
{
    static const QRegularExpression re(
        uR"((?<![\p{L}\p{N}])(?:s|season[ ._-]*|sezon[ ._-]*|staffel[ ._-]*|saison[ ._-]*)(\d{1,3})(?![\p{L}\p{N}]))"_s,
        kCaseless);
    return re;
}

// "1. Sezon", "2 Sezon".
const QRegularExpression &turkishSeasonFolder()
{
    static const QRegularExpression re(uR"(^(\d{1,3})\.?[ ._-]*sezon$)"_s, kCaseless);
    return re;
}

const QRegularExpression &specialsFolder()
{
    static const QRegularExpression re(uR"(^(?:specials?|özel bölümler|ozel bolumler)$)"_s, kCaseless);
    return re;
}

// Episode markers inside a season folder: "Bölüm 04", "Episode 4", "Ep.4", "E04".
const QRegularExpression &folderEpisodeMarker()
{
    static const QRegularExpression re(
        uR"((?<![\p{L}\p{N}])(?:bölüm|bolum|episode|ep|e)[ ._-]*(\d{1,4})(?![\p{L}\p{N}]))"_s, kCaseless);
    return re;
}

// "4. Bölüm".
const QRegularExpression &folderEpisodeTurkishOrder()
{
    static const QRegularExpression re(uR"((?<![\p{L}\p{N}])(\d{1,4})\.?[ ._-]*(?:bölüm|bolum)(?![\p{L}\p{N}]))"_s,
                                       kCaseless);
    return re;
}

// "04 - Pilot", "04".
const QRegularExpression &leadingNumber()
{
    static const QRegularExpression re(uR"(^(\d{1,4})(?![\p{L}\p{N}]))"_s);
    return re;
}

// Season inside a series fragment, cut before the episode marker: "Dizi Adı 1. Sezon ", "Show - Season 1 - ",
// "Show.S01.". Group 1 = name, 2/3/4 = season.
const QRegularExpression &trailingSeasonMarker()
{
    static const QRegularExpression re(
        uR"(^(.*?)[ ._-]*(?<![\p{L}\p{N}])(?:(?:season|sezon|staffel|saison)[ ._-]*(\d{1,3})|(\d{1,3})\.?[ ._-]*sezon|)"
        uR"(s(\d{1,3}))[ ._-]*$)"_s,
        kCaseless);
    return re;
}

// Episode words that are clear even without a season folder: "Bölüm 04", "Episode 4" (not a bare "E4" or "4").
const QRegularExpression &episodeWord()
{
    static const QRegularExpression re(uR"((?<![\p{L}\p{N}])(?:bölüm|bolum|episode)[ ._-]*(\d{1,4})(?![\p{L}\p{N}]))"_s,
                                       kCaseless);
    return re;
}

// "Ezel - 01", "Show 12" inside a season folder: a number of up to 3 digits at the end, after a separator.
const QRegularExpression &trailingNumber()
{
    static const QRegularExpression re(uR"((?<=[ ._-])(\d{1,3})$)"_s);
    return re;
}

// The number right after the series name: " - 01", " 12".
const QRegularExpression &numberAfterName()
{
    static const QRegularExpression re(uR"(^[ ._-]*(\d{1,3})(?![\p{L}\p{N}]))"_s);
    return re;
}

// Plex/Kodi extras next to a movie: "Inception (2010)-trailer", "... Behind The Scenes-featurette".
const QRegularExpression &extraSuffix()
{
    static const QRegularExpression re(
        uR"(-(?:trailer|featurette|behindthescenes|deleted|deletedscene|interview|scene|short|other)\d*$)"_s,
        kCaseless);
    return re;
}

// "Inception (2010)" as a movie folder (the Plex/Kodi convention); trailing tags were removed before.
const QRegularExpression &movieFolder()
{
    static const QRegularExpression re(uR"(^(.+?)\s*\(((?:19|20)\d{2})\)\s*$)"_s);
    return re;
}

// Common folder names that are never a title (documented stoplist; compared with TextNormalize::foldKey): category
// folders above titles and the usual download / camera / desktop folders, in English and Turkish. Category words are
// listed in the plural only: "Dizi", "Film", "Video" and "Movie" are also used as plain titles and stay usable.
bool isGenericFolderName(QStringView name)
{
    static const QSet<QString> kGeneric = {
        u"videos"_s,        u"videolar"_s,  u"movies"_s,    u"films"_s,      u"filmler"_s,      u"diziler"_s,
        u"series"_s,        u"tv"_s,        u"tv shows"_s,  u"shows"_s,      u"belgesel"_s,     u"belgeseller"_s,
        u"documentaries"_s, u"anime"_s,     u"downloads"_s, u"download"_s,   u"indirilenler"_s, u"desktop"_s,
        u"masaustu"_s,      u"documents"_s, u"belgeler"_s,  u"new folder"_s, u"yeni klasor"_s,  u"dcim"_s,
        u"camera"_s,        u"kamera"_s,    u"tmp"_s,       u"temp"_s,       u"media"_s,        u"medya"_s,
        u"sample"_s,        u"samples"_s,   u"archive"_s,   u"arsiv"_s,      u"misc"_s,         u"other"_s,
        u"diger"_s,         u"library"_s,   u"kutuphane"_s, u"home"_s,       u"public"_s,       u"torrents"_s,
        u"complete"_s,      u"completed"_s,
    };
    return kGeneric.contains(TextNormalize::foldKey(name));
}

struct NameYear
{
    QString title;
    std::optional<int> year;
};

struct EpisodeHit
{
    QString prefix; // raw file name part before the pattern
    int season = 0;
    int episode = 0;
    // No season folder and no SxxEyy: the season comes from a marker in the prefix ("2. Sezon") or is assumed to be 1,
    // and the file must sit in its series folder.
    bool seasonFromPrefix = false;
};

bool isLeadingJunk(QChar c)
{
    return c.isSpace() || c == u'-' || c == u'.' || c == u')' || c == u']' || c == u'}' || c == u',' || c == u':' ||
           c == u';' || c == u'–';
}

bool isTrailingJunk(QChar c)
{
    return c.isSpace() || c == u'-' || c == u'.' || c == u'(' || c == u'[' || c == u'{' || c == u',' || c == u':' ||
           c == u';' || c == u'–';
}

bool hasLetterOrDigit(QStringView text)
{
    return std::ranges::any_of(text, [](QChar c) { return c.isLetterOrNumber(); });
}

// Removes the file extension if it looks like one ("mkv", "MP4"; not a number such as "1999").
QString stripExtension(const QString &fileName)
{
    const qsizetype dot = fileName.lastIndexOf(u'.');
    if (dot <= 0) {
        return fileName;
    }
    const QStringView suffix = QStringView(fileName).sliced(dot + 1);
    const bool looksLikeExtension = !suffix.isEmpty() && suffix.size() <= 5 &&
                                    std::ranges::all_of(suffix, [](QChar c) { return c.isLetterOrNumber(); }) &&
                                    std::ranges::any_of(suffix, [](QChar c) { return c.isLetter(); });
    return looksLikeExtension ? fileName.left(dot) : fileName;
}

// "(2019)" anywhere: the first parenthesised year of a cut-off tail (bracketYear() has turned "[2019]" into it).
const QRegularExpression &parenYear()
{
    static const QRegularExpression re(uR"(\(\s*((?:19|20)\d{2})\s*\))"_s);
    return re;
}

// preClean() result: the text, and the first parenthesised year of the part a quality tag cut off ("Ultra 4K (2019)"
// -> {"Ultra ", 2019}). Bare numbers of the tail are no year ("Film 1080p 2019" -> {"Film ", -}).
struct Cleaned
{
    QString text;
    std::optional<int> tailYear;
};

// Brackets and release tags off; "[2019]" is kept as "(2019)" since it is a year, not a tag.
Cleaned preCleanWithTail(QStringView raw)
{
    Cleaned cleaned{.text = raw.toString(), .tailYear = std::nullopt};
    QString &text = cleaned.text;
    text.replace(bracketYear(), u" (\\1) "_s);
    text.remove(bracketGroup());
    const QRegularExpressionMatch tag = qualityTag().match(text);
    if (tag.hasMatch()) {
        if (hasLetterOrDigit(QStringView(text).left(tag.capturedStart()))) {
            if (const QRegularExpressionMatch year = parenYear().match(text, tag.capturedEnd()); year.hasMatch()) {
                cleaned.tailYear = year.captured(1).toInt();
            }
            text.truncate(tag.capturedStart());
        } else {
            text.remove(qualityTag()); // tags first ("1080p.Name"): drop the tags, keep the words
        }
    }
    return cleaned;
}

QString preClean(QStringView raw)
{
    return preCleanWithTail(raw).text;
}

QString capitalizeLowerCaseName(const QString &title)
{
    static const QStringList kUpperWords = {u"us"_s, u"uk"_s, u"usa"_s, u"nz"_s,   u"ii"_s, u"iii"_s,
                                            u"iv"_s, u"vi"_s, u"vii"_s, u"viii"_s, u"ix"_s, u"xi"_s};
    if (std::ranges::any_of(title, [](QChar c) { return c.isUpper() || c.isTitleCase(); })) {
        return title;
    }
    QStringList words = title.split(u' ');
    for (QString &word : words) {
        if (kUpperWords.contains(word)) {
            word = word.toUpper();
        } else if (!word.isEmpty()) {
            word[0] = word[0].toUpper();
        }
    }
    return words.join(u' ');
}

// Separators, empty parentheses, end junk and capitalisation; the input has already been through preClean().
QString finishTitle(QString text)
{
    const bool spaced = text.contains(u' ');
    text.replace(u'_', u' ');
    if (!spaced) {
        text.replace(u'.', u' ');
    }
    text.remove(emptyParens());
    text = text.simplified();
    while (!text.isEmpty() && isTrailingJunk(text.back())) {
        text.chop(1);
    }
    qsizetype start = 0;
    while (start < text.size() && isLeadingJunk(text.at(start))) {
        ++start;
    }
    text.remove(0, start);
    if (!hasLetterOrDigit(text)) {
        return {};
    }
    return capitalizeLowerCaseName(text);
}

// Name with an optional trailing year: "Severance (2022)" -> {"Severance", 2022}. A name that is only a year stays a
// name ("1917" -> {"1917", -}).
// A year kept from behind a quality tag counts when the text before the tag has none ("Planet Earth II 4K (2016)" ->
// {"Planet Earth II", 2016}).
NameYear splitNameYear(QStringView raw)
{
    const Cleaned cleaned = preCleanWithTail(raw);
    const QString &text = cleaned.text;
    const QRegularExpressionMatch match = trailingYear().match(text);
    if (match.hasMatch()) {
        QString title = finishTitle(match.captured(1));
        if (!title.isEmpty()) {
            return {.title = std::move(title), .year = match.captured(2).toInt()};
        }
    }
    QString title = finishTitle(text);
    const std::optional<int> year = title.isEmpty() ? std::nullopt : cleaned.tailYear;
    return {.title = std::move(title), .year = year};
}

std::optional<int> seasonFromFolder(const QString &folder)
{
    if (specialsFolder().match(folder).hasMatch()) {
        return 0;
    }
    if (const QRegularExpressionMatch m = turkishSeasonFolder().match(folder); m.hasMatch()) {
        return m.captured(1).toInt();
    }
    if (const QRegularExpressionMatch m = seasonFolder().match(folder); m.hasMatch()) {
        return m.captured(1).toInt();
    }
    return std::nullopt;
}

std::optional<EpisodeHit> episodeInFileName(const QString &stem)
{
    // SxxEyy before NxNN: "S01E02" is unambiguous, while "2x03" could in theory be part of a title.
    for (const QRegularExpression *re : {&seasonEpisode(), &crossEpisode()}) {
        const QRegularExpressionMatch m = re->match(stem);
        if (m.hasMatch()) {
            return EpisodeHit{
                .prefix = stem.left(m.capturedStart()),
                .season = m.captured(1).toInt(),
                .episode = m.captured(2).toInt(),
            };
        }
    }
    return std::nullopt;
}

// Length of the leading part of `stem` that spells the name with the fold key `nameKey`, ending at a word boundary
// ("24 - 01" with "24" -> 2, "9-1-1 - 01" with "9 1 1" -> 5); -1 if the stem does not start with the name.
qsizetype leadingNameLength(const QString &stem, const QString &nameKey)
{
    if (nameKey.isEmpty()) {
        return -1;
    }
    for (qsizetype i = 1; i <= stem.size(); ++i) {
        if (i < stem.size() && stem.at(i).isLetterOrNumber() && stem.at(i - 1).isLetterOrNumber()) {
            continue; // inside a word
        }
        const QString key = TextNormalize::foldKey(QStringView(stem).left(i));
        if (key == nameKey) {
            return i;
        }
        if (key.size() > nameKey.size()) {
            return -1;
        }
    }
    return -1;
}

// The file name the folder-based episode rules search: brackets and everything from the first quality tag on removed,
// so a resolution or codec is never read as an episode number ("Dizi 5. Bölüm 1080p" -> "Dizi 5. Bölüm").
QString episodeSearchText(const QString &stem)
{
    QString text = preClean(stem);
    while (!text.isEmpty() &&
           (text.back().isSpace() || text.back() == u'.' || text.back() == u'_' || text.back() == u'-')) {
        text.chop(1);
    }
    return text;
}

// `seriesKey`: fold key of the series root folder's name (empty if there is none). If the file name starts with the
// series name, the episode is looked for after it only ("24/Season 1/24 - 01.mkv" -> 1, not 24); a leading number is
// the episode only when the file name does not start with the series name ("24/Season 1/01 - 12-00 AM.mkv").
std::optional<EpisodeHit> episodeInSeasonFolder(const QString &fileStem, int season, const QString &seriesKey)
{
    const QString stem = episodeSearchText(fileStem);
    if (const qsizetype cut = leadingNameLength(stem, seriesKey); cut >= 0) {
        const QString rest = stem.mid(cut);
        // Explicit words before bare numbers: a word names the episode even when a number follows it; a bare number is
        // the last resort. The name is already cut, so its own digits ("24", "9-1-1") cannot be taken.
        for (const QRegularExpression *re :
             {&folderEpisodeMarker(), &folderEpisodeTurkishOrder(), &numberAfterName(), &trailingNumber()}) {
            const QRegularExpressionMatch m = re->match(rest);
            if (m.hasMatch()) {
                return EpisodeHit{.prefix = stem.left(cut) + rest.left(m.capturedStart()),
                                  .season = season,
                                  .episode = m.captured(1).toInt()};
            }
        }
        return std::nullopt;
    }
    // Same order: explicit words first, then a leading number ("01 - Pilot"), then a trailing one ("Ezel - 01").
    for (const QRegularExpression *re :
         {&folderEpisodeMarker(), &folderEpisodeTurkishOrder(), &leadingNumber(), &trailingNumber()}) {
        const QRegularExpressionMatch m = re->match(stem);
        if (m.hasMatch()) {
            return EpisodeHit{
                .prefix = stem.left(m.capturedStart()), .season = season, .episode = m.captured(1).toInt()};
        }
    }
    return std::nullopt;
}

// "Ezel/Ezel 1. Bölüm.mkv", "Ezel/Ezel 2. Sezon 3. Bölüm.mkv": explicit episode words only. A year after the number
// means a movie of a collection ("Star Wars/Star.Wars.Episode.5.The.Empire.Strikes.Back.1980.mkv"): no episode.
std::optional<EpisodeHit> episodeWithoutSeasonFolder(const QString &fileStem)
{
    const QString stem = episodeSearchText(fileStem);
    // "Bölüm N" / "Episode N" before "N. Bölüm": with both forms in one name the word-first one names the episode.
    for (const QRegularExpression *re : {&episodeWord(), &folderEpisodeTurkishOrder()}) {
        const QRegularExpressionMatch m = re->match(stem);
        if (m.hasMatch()) {
            if (yearToken().match(stem, m.capturedEnd()).hasMatch()) {
                return std::nullopt;
            }
            return EpisodeHit{.prefix = stem.left(m.capturedStart()),
                              .season = 1,
                              .episode = m.captured(1).toInt(),
                              .seasonFromPrefix = true};
        }
    }
    return std::nullopt;
}

ParsedMedia episode(const EpisodeHit &hit, const QStringList &dirs, int seasonDirIndex)
{
    // A season repeated in the file name is not part of the series name ("Dizi Adı 1. Sezon 5. Bölüm").
    QString prefix = hit.prefix;
    int season = hit.season;
    bool seasonAssumed = hit.seasonFromPrefix;
    if (const QRegularExpressionMatch m = trailingSeasonMarker().match(prefix); m.hasMatch()) {
        if (hit.seasonFromPrefix) {
            for (int group = 2; group <= 4; ++group) {
                if (m.hasCaptured(group)) {
                    season = m.captured(group).toInt();
                    seasonAssumed = false;
                }
            }
        }
        prefix = m.captured(1);
    }
    const NameYear fromFile = splitNameYear(prefix);

    // Series root folder: the parent of a season folder; otherwise the file's own folder if the file name carries no
    // series name ("Lost/S01E01.mkv") or the same one ("Dark/Dark - S01E01.mkv"). A category folder
    // ("Diziler/Breaking.Bad.S01E01.mkv") is not a series root.
    qsizetype rootIndex = -1;
    if (seasonDirIndex >= 1) {
        rootIndex = seasonDirIndex - 1;
    } else if (seasonDirIndex < 0 && !dirs.isEmpty() &&
               (fromFile.title.isEmpty() ||
                TextNormalize::foldKey(splitNameYear(dirs.last()).title) == TextNormalize::foldKey(fromFile.title))) {
        rootIndex = dirs.size() - 1;
    }
    if (hit.seasonFromPrefix && rootIndex < 0) {
        return {}; // "Diziler/Film 3. Bölüm.mkv" without a series folder is too weak a signal
    }
    const NameYear fromRoot = rootIndex >= 0 ? splitNameYear(dirs.at(rootIndex)) : NameYear{};
    const QString rootPath = rootIndex >= 0 ? dirs.first(rootIndex + 1).join(u'/') : QString();

    if (fromFile.title.isEmpty() && rootIndex >= 0 && isGenericFolderName(fromRoot.title)) {
        return {}; // "Videos/S01E01.mkv", "Filmler/Episode 4.mkv": a category folder is no series name
    }
    ParsedMedia parsed;
    parsed.title = !fromFile.title.isEmpty() ? fromFile.title : fromRoot.title;
    if (parsed.title.isEmpty()) {
        return {};
    }
    parsed.kind = ParsedMedia::Kind::Episode;
    parsed.season = season;
    parsed.seasonAssumed = seasonAssumed;
    parsed.episode = hit.episode;
    if (fromFile.year) {
        parsed.year = fromFile.year;
    } else if (fromRoot.year && TextNormalize::foldKey(fromRoot.title) == TextNormalize::foldKey(parsed.title)) {
        parsed.year = fromRoot.year;
    }
    parsed.seriesGroupKey = seriesGroupKey(parsed.title, rootPath);
    return parsed;
}

bool isPlausibleYearlessTitle(const QString &title)
{
    const auto letters = std::ranges::count_if(title, [](QChar c) { return c.isLetter(); });
    return letters >= 2 && !isGenericFolderName(title) && !episodeWord().match(title).hasMatch() &&
           !folderEpisodeTurkishOrder().match(title).hasMatch() && !seasonFromFolder(title).has_value();
}

// "... Extended", "... (Director's Cut)", "... Unrated Extended Edition" at the end of a title. "Final", "Special", ...
// only count with "cut" / "edition" / "version": they also end real titles.
const QRegularExpression &editionSuffix()
{
    static const QRegularExpression re(
        uR"(^(.*?[\p{L}\p{N}].*?)(?:[ .:_(-]+(?:(?:extended|unrated|uncut|remastered|restored)(?:[ ._-]+(?:cut|edition|version))?|)"
        uR"((?:theatrical|ultimate|special|final|anniversary|director['’]?s|collector['’]?s)[ ._-]+(?:cut|edition|version)))+\)?\s*$)"_s,
        kCaseless);
    return re;
}

// "The Godfather Part 3" -> "The Godfather Part III"; the first word is never changed.
QString withRomanNumerals(const QString &title)
{
    static const QHash<QString, QString> kNumerals = {
        {u"2"_s, u"II"_s},  {u"3"_s, u"III"_s},  {u"4"_s, u"IV"_s}, {u"5"_s, u"V"_s},  {u"6"_s, u"VI"_s},
        {u"7"_s, u"VII"_s}, {u"8"_s, u"VIII"_s}, {u"9"_s, u"IX"_s}, {u"10"_s, u"X"_s},
    };
    QStringList words = title.split(u' ');
    for (qsizetype i = 1; i < words.size(); ++i) {
        words[i] = kNumerals.value(words.at(i), words.at(i));
    }
    return words.join(u' ');
}

ParsedMedia movie(const QString &stem, const QStringList &dirs, bool inSeasonFolder)
{
    const Cleaned cleaned = preCleanWithTail(stem);
    const QString &text = cleaned.text;
    // The last year with a name before it: "2001.A.Space.Odyssey.1968" -> 1968, "1917 (2019)" -> 2019.
    std::optional<NameYear> found;
    QRegularExpressionMatchIterator it = yearToken().globalMatch(text);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        QString title = finishTitle(text.left(m.capturedStart()));
        if (!title.isEmpty()) {
            found = NameYear{.title = std::move(title), .year = m.captured(1).toInt()};
        }
    }
    // No year before the first quality tag: a parenthesised one after it ("Ultra 4K (2019)" -> "Ultra", 2019).
    if (!found && cleaned.tailYear) {
        if (QString title = finishTitle(text); !title.isEmpty()) {
            found = NameYear{.title = std::move(title), .year = cleaned.tailYear};
        }
    }
    // The file name has no year: a "Name (Year)" parent folder, also with a tag before the year ("Ultra 4K (2019)").
    if (!found && !dirs.isEmpty()) {
        const Cleaned folder = preCleanWithTail(dirs.last());
        if (const QRegularExpressionMatch m = movieFolder().match(folder.text.trimmed()); m.hasMatch()) {
            if (QString title = finishTitle(m.captured(1)); !title.isEmpty()) {
                found = NameYear{.title = std::move(title), .year = m.captured(2).toInt()};
            }
        } else if (folder.tailYear) {
            if (QString title = finishTitle(folder.text); !title.isEmpty()) {
                found = NameYear{.title = std::move(title), .year = folder.tailYear};
            }
        }
    }
    // Extension of the US-003 table: a yearless file named exactly like its folder ("Filmler/İstanbul Hatırası/İstanbul
    // Hatırası.mkv") is a movie without a year, so TMDB matching (US-004) can try it. Not for generic folder names
    // (isGenericFolderName), names with fewer than 2 letters, numbers only, or names that read as an episode/season
    // ("Bölüm 9", "Sezon 1"). A yearless file anywhere else stays Unknown.
    if (!found && !dirs.isEmpty() && !inSeasonFolder) {
        QString title = cleanMediaTitle(stem);
        if (!title.isEmpty() && TextNormalize::foldKey(title) == TextNormalize::foldKey(cleanMediaTitle(dirs.last())) &&
            isPlausibleYearlessTitle(title)) {
            found = NameYear{.title = std::move(title), .year = std::nullopt};
        }
    }
    if (!found) {
        return {};
    }
    ParsedMedia parsed;
    parsed.kind = ParsedMedia::Kind::Movie;
    parsed.title = std::move(found->title);
    parsed.year = found->year;
    return parsed;
}

} // namespace

ParsedMedia parseMediaPath(const QString &relPath)
{
    // Archives copied from macOS keep names in NFD ("Bölüm"); patterns and titles work on NFC.
    QStringList parts = relPath.normalized(QString::NormalizationForm_C).split(u'/', Qt::SkipEmptyParts);
    parts.removeAll(u"."_s);
    if (parts.isEmpty() || isExtra(parts.join(u'/'))) {
        return {};
    }
    const QString stem = stripExtension(parts.takeLast());
    const QStringList &dirs = parts;

    const std::optional<int> folderSeason = dirs.isEmpty() ? std::nullopt : seasonFromFolder(dirs.last());
    const int seasonDirIndex = folderSeason ? static_cast<int>(dirs.size()) - 1 : -1;

    if (const std::optional<EpisodeHit> hit = episodeInFileName(stem)) {
        return episode(*hit, dirs, seasonDirIndex);
    }
    // A file named like its own folder is a title, never an episode found by the folder rules: a "Name (Year)" movie
    // folder wins over episode/season words ("Episode 50 (2017)/Episode 50 (2017).mkv" is a movie), and
    // "Filmler/Bölüm 9/Bölüm 9.mkv" or "Filmler/Sezon 1/Sezon 1.mkv" end up Unknown.
    const bool namedLikeFolder = !dirs.isEmpty() && TextNormalize::foldKey(cleanMediaTitle(stem)) ==
                                                        TextNormalize::foldKey(cleanMediaTitle(dirs.last()));
    if (namedLikeFolder) {
        return movie(stem, dirs, folderSeason.has_value());
    }
    if (folderSeason) {
        const QString seriesKey =
            seasonDirIndex >= 1 ? TextNormalize::foldKey(splitNameYear(dirs.at(seasonDirIndex - 1)).title) : QString();
        if (const std::optional<EpisodeHit> hit = episodeInSeasonFolder(stem, *folderSeason, seriesKey)) {
            return episode(*hit, dirs, seasonDirIndex);
        }
    } else if (!dirs.isEmpty()) {
        if (const std::optional<EpisodeHit> hit = episodeWithoutSeasonFolder(stem)) {
            if (ParsedMedia parsed = episode(*hit, dirs, -1); parsed.kind == ParsedMedia::Kind::Episode) {
                return parsed;
            }
        }
    }
    return movie(stem, dirs, folderSeason.has_value());
}

QString cleanMediaTitle(QStringView raw)
{
    return finishTitle(preClean(raw));
}

QStringList alternativeMovieTitles(const QString &relPath, const QString &title, std::optional<int> year)
{
    QStringList bases{title};
    if (year) {
        QStringList dirs = relPath.normalized(QString::NormalizationForm_C).split(u'/', Qt::SkipEmptyParts);
        if (!dirs.isEmpty()) {
            dirs.removeLast(); // the file
        }
        for (auto dir = dirs.crbegin(); dir != dirs.crend(); ++dir) {
            const NameYear folder = splitNameYear(*dir);
            if (folder.year == year && !folder.title.isEmpty() && !isGenericFolderName(folder.title)) {
                bases.append(folder.title);
            }
        }
    }
    QStringList titles;
    QSet<QString> seen{TextNormalize::foldKey(title)};
    const auto add = [&](const QString &candidate) {
        const QString key = TextNormalize::foldKey(candidate);
        if (!key.isEmpty() && !seen.contains(key)) {
            seen.insert(key);
            titles.append(candidate);
        }
    };
    for (const QString &base : std::as_const(bases)) {
        add(base);
        if (const QRegularExpressionMatch m = editionSuffix().match(base); m.hasMatch()) {
            add(finishTitle(m.captured(1)));
        }
    }
    for (const QString &base : QStringList{title} + titles) {
        add(withRomanNumerals(base));
    }
    return titles;
}

QString seriesGroupKey(QStringView seriesTitle, QStringView seriesRootPath)
{
    QString key = TextNormalize::foldKey(seriesTitle);
    if (!seriesRootPath.isEmpty()) {
        key += u'|';
        key += seriesRootPath;
    }
    return key;
}

bool isVideoFile(QStringView fileName)
{
    const qsizetype dot = fileName.lastIndexOf(u'.');
    if (dot <= 0) {
        return false;
    }
    const QStringView suffix = fileName.sliced(dot + 1);
    return std::ranges::any_of(kVideoExtensions, [suffix](QStringView extension) {
        return suffix.compare(extension, Qt::CaseInsensitive) == 0;
    });
}

bool isSample(QStringView fileName, qint64 sizeBytes)
{
    return sizeBytes < kSampleMaxBytes && fileName.contains(u"sample", Qt::CaseInsensitive);
}

bool isExtra(QStringView relPath)
{
    static const QSet<QString> kExtraFolders = {
        u"extras"_s,     u"extra"_s,   u"featurettes"_s,       u"featurette"_s,
        u"trailers"_s,   u"trailer"_s, u"behind the scenes"_s, u"deleted scenes"_s,
        u"interviews"_s, u"sample"_s,  u"samples"_s,           u"ekstralar"_s,
        u"fragmanlar"_s, u"fragman"_s, u"kamera arkasi"_s,
    };
    const QString path = relPath.toString().normalized(QString::NormalizationForm_C);
    QStringList dirs = path.split(u'/', Qt::SkipEmptyParts);
    dirs.removeAll(u"."_s);
    if (dirs.isEmpty()) {
        return false;
    }
    const QString stem = stripExtension(dirs.takeLast());

    // Plex suffix: only if the part before it names the title, i.e. carries a year ("Film (2019)-trailer2") or equals
    // a folder's title ("Inception/Inception-trailer"). "Big-Short/Big-Short.mkv" is a movie.
    if (const QRegularExpressionMatch m = extraSuffix().match(stem); m.hasMatch()) {
        const QString before = preClean(QStringView(stem).left(m.capturedStart()));
        QRegularExpressionMatchIterator years = yearToken().globalMatch(before);
        while (years.hasNext()) {
            if (!finishTitle(before.left(years.next().capturedStart())).isEmpty()) {
                return true;
            }
        }
        const QString beforeKey = TextNormalize::foldKey(splitNameYear(before).title);
        if (!beforeKey.isEmpty() && std::ranges::any_of(dirs, [&beforeKey](const QString &dir) {
                return TextNormalize::foldKey(splitNameYear(dir).title) == beforeKey;
            })) {
            return true;
        }
    }

    // Extras folder: only inside a title folder (not at the library root, not under a category folder), and not when
    // the folder is itself a series or movie of that name (season folders below it, or a file named after it).
    for (qsizetype i = 0; i < dirs.size(); ++i) {
        const QString key = TextNormalize::foldKey(dirs.at(i));
        if (!kExtraFolders.contains(key) || i == 0 || isGenericFolderName(dirs.at(i - 1))) {
            continue;
        }
        if (i + 1 < dirs.size() && seasonFromFolder(dirs.at(i + 1))) {
            continue;
        }
        if (i == dirs.size() - 1) {
            if (const QString title = cleanMediaTitle(stem);
                TextNormalize::foldKey(title) == key && isPlausibleYearlessTitle(title)) {
                continue;
            }
            if (const std::optional<EpisodeHit> hit = episodeInFileName(stem);
                hit && TextNormalize::foldKey(splitNameYear(hit->prefix).title) == key) {
                continue;
            }
        }
        return true;
    }
    return false;
}
