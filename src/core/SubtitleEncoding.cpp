// SPDX-License-Identifier: GPL-3.0-or-later
#include "SubtitleEncoding.h"

#include <QFileInfo>
#include <QLocale>
#include <QStringDecoder>
#include <QStringList>

#include <array>

namespace {

// Windows-1254 (Turkish) 0x80 - 0x9F; 0 = undefined. The rest equals Latin-1 but for the six letters below.
constexpr std::array<char16_t, 32> kCp1254High = {
    0x20AC, 0,      0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160,
    0x2039, 0x0152, 0,      0,      0,      0,      0x2018, 0x2019, 0x201C, 0x201D, 0x2022,
    0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0,      0,      0x0178,
};

QChar fromCp1254(uchar byte)
{
    if (byte >= 0x80 && byte < 0xA0) {
        const char16_t mapped = kCp1254High.at(byte - 0x80U);
        return mapped != 0 ? QChar(mapped) : QChar(QChar::ReplacementCharacter);
    }
    switch (byte) {
    case 0xD0:
        return u'\x011E'; // Ğ
    case 0xDD:
        return u'\x0130'; // İ
    case 0xDE:
        return u'\x015E'; // Ş
    case 0xF0:
        return u'\x011F'; // ğ
    case 0xFD:
        return u'\x0131'; // ı
    case 0xFE:
        return u'\x015F'; // ş
    default:
        return QChar(char16_t{byte});
    }
}

} // namespace

QByteArray SubtitleEncoding::toUtf8(const QByteArray &data)
{
    if (data.startsWith("\xEF\xBB\xBF")) {
        return data.sliced(3);
    }
    if (const auto encoding = QStringConverter::encodingForData(data)) {
        // UTF-16 / UTF-32 with a byte order mark (dropped by the decoder).
        return QString(QStringDecoder(*encoding)(data)).toUtf8();
    }
    QStringDecoder utf8(QStringDecoder::Utf8, QStringDecoder::Flag::Stateless);
    const QString text = utf8(data);
    if (!utf8.hasError()) {
        return data;
    }
    QString turkish;
    turkish.reserve(data.size());
    for (const char byte : data) {
        turkish.append(fromCp1254(static_cast<uchar>(byte)));
    }
    return turkish.toUtf8();
}

bool SubtitleEncoding::hasSubtitleSuffix(const QString &fileName)
{
    static const QStringList suffixes{QStringLiteral("srt"), QStringLiteral("ass"), QStringLiteral("ssa"),
                                      QStringLiteral("vtt")};
    return suffixes.contains(QFileInfo(fileName).suffix(), Qt::CaseInsensitive);
}

bool SubtitleEncoding::looksLikeSubtitle(const QByteArray &utf8)
{
    return utf8.contains("-->") || utf8.contains("[Script Info]") || utf8.contains("[Events]");
}

QString SubtitleEncoding::languageFromFileName(const QString &fileName)
{
    const QString code = QFileInfo(QFileInfo(fileName).completeBaseName()).suffix().toLower();
    if (code.size() != 2 && code.size() != 3) {
        return {};
    }
    return QLocale::codeToLanguage(code, QLocale::ISO639Part1 | QLocale::ISO639Part2) != QLocale::AnyLanguage
               ? code
               : QString();
}
