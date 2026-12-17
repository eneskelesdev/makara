// SPDX-License-Identifier: GPL-3.0-or-later
#include "SubtitleLanguages.h"

#include "TrackNames.h"

#include <QSettings>

using namespace Qt::StringLiterals;

namespace {
constexpr QLatin1StringView kSettingsKey{"subtitles/languages"};
} // namespace

QStringList SubtitleLanguages::defaults()
{
    return {u"tr"_s, u"en"_s};
}

QStringList SubtitleLanguages::load(const QSettings &settings)
{
    QStringList languages;
    const QStringList stored = settings.value(kSettingsKey).toStringList();
    for (const QString &entry : stored) {
        const QString code = TrackNames::languageCode(entry.trimmed());
        if (!code.isEmpty() && !languages.contains(code)) {
            languages.append(code);
        }
    }
    return languages.isEmpty() ? defaults() : languages;
}

void SubtitleLanguages::save(QSettings &settings, const QStringList &languages)
{
    settings.setValue(kSettingsKey, languages);
}
