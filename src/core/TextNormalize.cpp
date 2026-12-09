// SPDX-License-Identifier: GPL-3.0-or-later
#include "TextNormalize.h"

namespace TextNormalize {

namespace {

// Letters that NFKD leaves alone but that a reader treats as their base letters. Lower and upper case both appear
// because the mapping runs before case folding.
QStringView spelledOut(char16_t c)
{
    switch (c) {
    case u'ı': // dotless i (U+0131); İ (U+0130) decomposes to I + U+0307 and needs no entry
        return u"i";
    case u'ß':
    case u'ẞ':
        return u"ss";
    case u'æ':
    case u'Æ':
        return u"ae";
    case u'œ':
    case u'Œ':
        return u"oe";
    case u'ø':
    case u'Ø':
        return u"o";
    case u'đ':
    case u'Đ':
        return u"d";
    case u'ł':
    case u'Ł':
        return u"l";
    default:
        return {};
    }
}

} // namespace

QString fold(QStringView text)
{
    const QString decomposed = text.toString().normalized(QString::NormalizationForm_KD);
    QString out;
    out.reserve(decomposed.size());
    for (const QChar c : decomposed) {
        if (c.category() == QChar::Mark_NonSpacing || c.category() == QChar::Mark_Enclosing ||
            c.category() == QChar::Mark_SpacingCombining) {
            continue;
        }
        if (const QStringView replacement = spelledOut(c.unicode()); !replacement.isEmpty()) {
            out.append(replacement);
        } else {
            out.append(c);
        }
    }
    // Case folding is locale independent: "I" -> "i" (not "ı"), so Turkish and English text fold the same way.
    return out.toCaseFolded();
}

QString foldKey(QStringView text)
{
    const QString folded = fold(text);
    QString out;
    out.reserve(folded.size());
    bool pendingSpace = false;
    for (const QChar c : folded) {
        // Surrogate halves belong to letters outside the BMP (CJK extensions, ...): keep them inside words.
        if (c.isLetterOrNumber() || c.isSurrogate()) {
            if (pendingSpace && !out.isEmpty()) {
                out.append(u' ');
            }
            pendingSpace = false;
            out.append(c);
        } else {
            pendingSpace = true;
        }
    }
    return out;
}

} // namespace TextNormalize
