// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QStringList>

class QSettings;

// The subtitle languages in the user's order of preference (US-013, US-026), as ISO 639-1 codes: edited in
// Settings > Subtitles, used for the automatic choice of a subtitle (mpv `slang`) and the online search. Independent of
// the interface language.
namespace SubtitleLanguages {

// Turkish, English.
[[nodiscard]] QStringList defaults();

// The stored order without unknown codes and repetitions; defaults() if nothing usable is stored. Never empty.
[[nodiscard]] QStringList load(const QSettings &settings);

void save(QSettings &settings, const QStringList &languages);

} // namespace SubtitleLanguages
