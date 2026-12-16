// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "PlayerEngine.h"

#include <QString>
#include <QStringList>

// Display names of audio and subtitle tracks in the interface language (US-013, US-034). Language names are translated
// ("tur" -> "Türkçe" / "Turkish"); the track's own title never is.
namespace TrackNames {

// ISO 639-1 / 639-2 code, optionally with a region ("tr", "tur", "pt-BR"). Languages without a translation use their
// English name, unknown codes are returned as they are; empty for an empty or undetermined ("und") code.
[[nodiscard]] QString language(const QString &code);

// The ISO 639-1 code of an ISO 639-1 / 639-2 code ("tur", "tr-TR" -> "tr"; Norwegian Bokmål: "no"), as OpenSubtitles
// and mpv's `slang` take it; empty for an unknown code.
[[nodiscard]] QString languageCode(const QString &code);

// ISO 639-1 codes of the languages with a translated name.
[[nodiscard]] QStringList knownLanguages();

// "ac3" -> "AC3", "subrip" -> "SRT"; unknown codecs in capitals.
[[nodiscard]] QString codec(const QString &codec);

// 2 -> "2.0", 6 -> "5.1", 8 -> "7.1"; empty if unknown (0).
[[nodiscard]] QString channels(int count);

// "Türkçe – AC3 5.1" / "Turkish – SRT"; without a language the title, else "Track 2", takes its place.
[[nodiscard]] QString name(const TrackInfo &track);

// The track's title ("Commentary"), unless name() already says the same; empty if there is none.
[[nodiscard]] QString title(const TrackInfo &track);

// name(), with the title if there is one: "İngilizce – AAC 2.0 · Commentary" (OSD).
[[nodiscard]] QString fullName(const TrackInfo &track);

} // namespace TrackNames
