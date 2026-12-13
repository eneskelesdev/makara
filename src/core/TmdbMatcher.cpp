// SPDX-License-Identifier: GPL-3.0-or-later
#include "TmdbMatcher.h"

#include "TextNormalize.h"

#include <algorithm>

using namespace Qt::StringLiterals;

namespace {

// Trailing tags that name the country of a remake ("The Office US"), folded, with their ISO 3166-1 code.
constexpr std::pair<QLatin1StringView, QLatin1StringView> kCountryTags[] = {
    {"us"_L1, "US"_L1}, {"usa"_L1, "US"_L1}, {"uk"_L1, "GB"_L1}, {"gb"_L1, "GB"_L1},
    {"au"_L1, "AU"_L1}, {"ca"_L1, "CA"_L1},  {"nz"_L1, "NZ"_L1},
};

bool sameName(const TmdbMatcher::Candidate &candidate, const QString &key)
{
    return TextNormalize::foldKey(candidate.title) == key || TextNormalize::foldKey(candidate.originalTitle) == key;
}

void appendUnique(QList<const TmdbMatcher::Candidate *> &list, const TmdbMatcher::Candidate &candidate)
{
    if (std::ranges::none_of(list, [&candidate](const auto *c) { return c->id == candidate.id; })) {
        list.append(&candidate);
    }
}

} // namespace

namespace TmdbMatcher {

Decision choose(const QString &query, std::optional<int> year, const QList<Candidate> &candidates)
{
    const QString key = TextNormalize::foldKey(query);
    if (key.isEmpty()) {
        return {};
    }

    QList<const Candidate *> strong;
    for (const Candidate &candidate : candidates) {
        if (sameName(candidate, key)) {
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
    if (strong.size() == 1) {
        return Decision{.outcome = Outcome::Match, .id = strong.front()->id};
    }
    return Decision{.outcome = strong.isEmpty() ? Outcome::NoResult : Outcome::Ambiguous, .id = 0};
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
