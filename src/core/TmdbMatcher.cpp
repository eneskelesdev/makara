// SPDX-License-Identifier: GPL-3.0-or-later
#include "TmdbMatcher.h"

#include "TextNormalize.h"

#include <QHash>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace {

// Trailing tags that name the country of a remake ("The Office US"), folded, with their ISO 3166-1 code.
constexpr std::pair<QLatin1StringView, QLatin1StringView> kCountryTags[] = {
    {"us"_L1, "US"_L1}, {"usa"_L1, "US"_L1}, {"uk"_L1, "GB"_L1}, {"gb"_L1, "GB"_L1},
    {"au"_L1, "AU"_L1}, {"ca"_L1, "CA"_L1},  {"nz"_L1, "NZ"_L1},
};

// A candidate is "far better known" with this many times the votes / popularity of every other one, and at least the
// minimum itself (2 votes against 0 say nothing).
constexpr int kLeadFactor = 10;
constexpr int kMinLeadVotes = 50;
constexpr double kMinLeadPopularity = 10.0;

bool sameName(const TmdbMatcher::Candidate &candidate, const QString &key)
{
    return TextNormalize::foldKey(candidate.title) == key || TextNormalize::foldKey(candidate.originalTitle) == key;
}

bool sameTitleKey(const TmdbMatcher::Candidate &candidate, const QString &key)
{
    return TmdbMatcher::titleKey(candidate.title) == key || TmdbMatcher::titleKey(candidate.originalTitle) == key;
}

// The candidate that is far better known than all others; nullptr if there is none.
const TmdbMatcher::Candidate *clearLeader(const QList<const TmdbMatcher::Candidate *> &list)
{
    for (const auto *leader : list) {
        const auto leads = [&](auto &&ahead) {
            return std::ranges::all_of(list, [&](const auto *other) { return other == leader || ahead(*other); });
        };
        if (leader->voteCount >= kMinLeadVotes &&
            leads([&](const auto &other) { return leader->voteCount >= kLeadFactor * other.voteCount; })) {
            return leader;
        }
        // A film just released has few votes yet. Never against the votes there are.
        if (leader->popularity >= kMinLeadPopularity && leads([&](const auto &other) {
                return leader->popularity >= kLeadFactor * other.popularity && leader->voteCount >= other.voteCount &&
                       other.voteCount < kMinLeadVotes;
            })) {
            return leader;
        }
    }
    return nullptr;
}

void appendUnique(QList<const TmdbMatcher::Candidate *> &list, const TmdbMatcher::Candidate &candidate)
{
    if (std::ranges::none_of(list, [&candidate](const auto *c) { return c->id == candidate.id; })) {
        list.append(&candidate);
    }
}

} // namespace

namespace TmdbMatcher {

QString titleKey(const QString &title)
{
    static const QHash<QString, QString> kNumerals = {
        {u"ii"_s, u"2"_s},  {u"iii"_s, u"3"_s},  {u"iv"_s, u"4"_s}, {u"v"_s, u"5"_s},  {u"vi"_s, u"6"_s},
        {u"vii"_s, u"7"_s}, {u"viii"_s, u"8"_s}, {u"ix"_s, u"9"_s}, {u"x"_s, u"10"_s},
    };
    QString joined = title;
    joined.removeIf(
        [](QChar c) { return c == u'\'' || c == u'\u2019' || c == u'\u2018' || c == u'\u02BC' || c == u'`'; });
    QStringList words = TextNormalize::foldKey(joined).split(u' ');
    for (qsizetype i = 1; i < words.size(); ++i) {
        words[i] = kNumerals.value(words.at(i), words.at(i));
    }
    return words.join(u' ');
}

Decision choose(const QString &query, std::optional<int> year, const QList<Candidate> &candidates)
{
    const QString key = TextNormalize::foldKey(query);
    if (key.isEmpty()) {
        return {};
    }

    const QString looseKey = titleKey(query);
    QList<const Candidate *> strong;
    for (const Candidate &candidate : candidates) {
        if (sameName(candidate, key) || sameTitleKey(candidate, looseKey)) {
            appendUnique(strong, candidate);
        }
    }
    if (strong.isEmpty()) {
        const qsizetype space = key.lastIndexOf(u' ');
        if (space > 0) {
            const QString base = key.left(space);
            const QStringView tag = QStringView(key).mid(space + 1);
            for (const auto &[name, code] : kCountryTags) {
                if (tag != name) {
                    continue;
                }
                for (const Candidate &candidate : candidates) {
                    const bool country =
                        candidate.originCountries.isEmpty() || candidate.originCountries.contains(QString(code));
                    if (country && sameName(candidate, base)) {
                        appendUnique(strong, candidate);
                    }
                }
            }
        }
    }

    if (year) {
        strong.removeIf([&year](const Candidate *c) { return c->year != year; });
    }
    if (strong.isEmpty()) {
        return {};
    }
    if (std::ranges::any_of(strong, [&key](const Candidate *c) { return sameName(*c, key); })) {
        strong.removeIf([&key](const Candidate *c) { return !sameName(*c, key); });
    }
    if (strong.size() == 1) {
        return Decision{.outcome = Outcome::Match, .id = strong.front()->id};
    }
    if (const Candidate *leader = year ? clearLeader(strong) : nullptr) {
        return Decision{.outcome = Outcome::Match, .id = leader->id};
    }
    Decision decision{.outcome = Outcome::Ambiguous, .id = 0};
    for (const Candidate *candidate : std::as_const(strong)) {
        decision.tied.append(candidate->id);
    }
    return decision;
}

QString pickImage(const QList<ImageOption> &images, const QString &language, const QString &defaultPath)
{
    const auto firstIn = [&images](const QString &lang) -> QString {
        for (const ImageOption &image : images) {
            if (!image.filePath.isEmpty() && image.language.compare(lang, Qt::CaseInsensitive) == 0) {
                return image.filePath;
            }
        }
        return {};
    };
    // Interface language, then no language (empty iso_639_1), then English.
    for (const QString &lang : {language, QString(), u"en"_s}) {
        if (QString path = firstIn(lang); !path.isEmpty()) {
            return path;
        }
    }
    return defaultPath;
}

QString firstNonBlank(std::initializer_list<QString> values)
{
    for (const QString &value : values) {
        if (!value.trimmed().isEmpty()) {
            return value;
        }
    }
    return {};
}

std::optional<EpisodeNumber> mapAbsoluteEpisode(int absolute, QList<std::pair<int, int>> seasons)
{
    if (absolute < 1) {
        return std::nullopt;
    }
    std::ranges::sort(seasons);
    int remaining = absolute;
    for (const auto &[season, count] : seasons) {
        if (season < 1 || count < 1) {
            continue;
        }
        if (remaining <= count) {
            return EpisodeNumber{.season = season, .episode = remaining};
        }
        remaining -= count;
    }
    return std::nullopt;
}

} // namespace TmdbMatcher
