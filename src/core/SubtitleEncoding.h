// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QString>

// Text encoding and kind of subtitle files (US-015). Pure functions.
namespace SubtitleEncoding {

// The same text in UTF-8 without a byte order mark: UTF-8 stays byte for byte (line endings too), UTF-16 / UTF-32 are
// recognized by their mark, everything else is read as Windows-1254 (Turkish).
[[nodiscard]] QByteArray toUtf8(const QByteArray &data);

// .srt, .ass, .ssa, .vtt (any case).
[[nodiscard]] bool hasSubtitleSuffix(const QString &fileName);

// Whether UTF-8 text holds at least one thing only a subtitle has: a cue ("-->") or an ASS / SSA section.
[[nodiscard]] bool looksLikeSubtitle(const QByteArray &utf8);

// "tr" for "Film.tr.srt"; empty if the part before the suffix is not a language code.
[[nodiscard]] QString languageFromFileName(const QString &fileName);

} // namespace SubtitleEncoding
