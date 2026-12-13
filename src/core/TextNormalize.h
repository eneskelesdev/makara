// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>
#include <QStringView>

// Locale independent, Turkish aware text folding for comparisons (series group keys, T-041 search). The result is
// meant for equality and substring tests only, never for display.
namespace TextNormalize {

// Case and accent insensitive form: compatibility decomposition (NFKD), combining marks removed, Turkish dotless
// and dotted I (ı, I, İ, i) all become "i", a few letters without a decomposition are spelled out (ß -> ss,
// æ -> ae, œ -> oe, ø -> o, đ -> d, ł -> l), then Unicode case folding. Every other character is kept:
// "IŞIK Çağ" -> "isik cag".
[[nodiscard]] QString fold(QStringView text);

// fold() with every run of characters that are neither letters nor digits collapsed to one space, trimmed:
// "The.Office (US)" -> "the office us". Two names with the same key are treated as the same name.
[[nodiscard]] QString foldKey(QStringView text);

} // namespace TextNormalize
