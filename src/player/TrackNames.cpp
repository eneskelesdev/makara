// SPDX-License-Identifier: GPL-3.0-or-later
#include "TrackNames.h"

#include <QLocale>
#include <QStringList>
#include <QtTranslation>

namespace {

struct LanguageName
{
    const char *code; // ISO 639-1
    const char *id;
};

constexpr LanguageName kLanguages[] = {
    //% "Turkish"
    {"tr", QT_TRID_NOOP("lang_tr")},
    //% "English"
    {"en", QT_TRID_NOOP("lang_en")},
    //% "Arabic"
    {"ar", QT_TRID_NOOP("lang_ar")},
    //% "Azerbaijani"
    {"az", QT_TRID_NOOP("lang_az")},
    //% "Bulgarian"
    {"bg", QT_TRID_NOOP("lang_bg")},
    //% "Czech"
    {"cs", QT_TRID_NOOP("lang_cs")},
    //% "Danish"
    {"da", QT_TRID_NOOP("lang_da")},
    //% "German"
    {"de", QT_TRID_NOOP("lang_de")},
    //% "Greek"
    {"el", QT_TRID_NOOP("lang_el")},
    //% "Spanish"
    {"es", QT_TRID_NOOP("lang_es")},
    //% "Persian"
    {"fa", QT_TRID_NOOP("lang_fa")},
    //% "Finnish"
    {"fi", QT_TRID_NOOP("lang_fi")},
    //% "French"
    {"fr", QT_TRID_NOOP("lang_fr")},
    //% "Hebrew"
    {"he", QT_TRID_NOOP("lang_he")},
    //% "Hindi"
    {"hi", QT_TRID_NOOP("lang_hi")},
    //% "Croatian"
    {"hr", QT_TRID_NOOP("lang_hr")},
    //% "Hungarian"
    {"hu", QT_TRID_NOOP("lang_hu")},
    //% "Indonesian"
    {"id", QT_TRID_NOOP("lang_id")},
    //% "Italian"
    {"it", QT_TRID_NOOP("lang_it")},
    //% "Japanese"
    {"ja", QT_TRID_NOOP("lang_ja")},
    //% "Korean"
    {"ko", QT_TRID_NOOP("lang_ko")},
    //% "Dutch"
    {"nl", QT_TRID_NOOP("lang_nl")},
    //% "Norwegian"
    {"no", QT_TRID_NOOP("lang_no")},
    //% "Polish"
    {"pl", QT_TRID_NOOP("lang_pl")},
    //% "Portuguese"
    {"pt", QT_TRID_NOOP("lang_pt")},
    //% "Romanian"
    {"ro", QT_TRID_NOOP("lang_ro")},
    //% "Russian"
    {"ru", QT_TRID_NOOP("lang_ru")},
    //% "Serbian"
    {"sr", QT_TRID_NOOP("lang_sr")},
    //% "Swedish"
    {"sv", QT_TRID_NOOP("lang_sv")},
    //% "Thai"
    {"th", QT_TRID_NOOP("lang_th")},
    //% "Ukrainian"
    {"uk", QT_TRID_NOOP("lang_uk")},
    //% "Vietnamese"
    {"vi", QT_TRID_NOOP("lang_vi")},
    //% "Chinese"
    {"zh", QT_TRID_NOOP("lang_zh")},
};

struct CodecName
{
    const char *codec; // FFmpeg name (mpv `track-list/N/codec`)
    const char *name;
};

constexpr CodecName kCodecs[] = {
    {"eac3", "E-AC3"},       {"truehd", "TrueHD"},    {"opus", "Opus"},    {"vorbis", "Vorbis"},
    {"subrip", "SRT"},       {"webvtt", "VTT"},       {"mov_text", "MP4"}, {"hdmv_pgs_subtitle", "PGS"},
    {"dvd_subtitle", "DVD"}, {"dvb_subtitle", "DVB"},
};

// "pt-BR" -> "pt"
QString baseCode(const QString &code)
{
    return code.section(QLatin1Char('-'), 0, 0).section(QLatin1Char('_'), 0, 0).toLower();
}

} // namespace

QString TrackNames::languageCode(const QString &code)
{
    const QLocale::Language language = QLocale::codeToLanguage(baseCode(code));
    if (language == QLocale::AnyLanguage || language == QLocale::C) {
        return {};
    }
    return language == QLocale::NorwegianBokmal ? QStringLiteral("no")
                                                : QLocale::languageToCode(language, QLocale::ISO639Part1);
}

QStringList TrackNames::knownLanguages()
{
    QStringList codes;
    for (const LanguageName &entry : kLanguages) {
        codes.append(QString::fromLatin1(entry.code));
    }
    return codes;
}

QString TrackNames::language(const QString &code)
{
    const QString base = baseCode(code);
    if (base.isEmpty() || base == QLatin1String("und")) {
        return {};
    }
    const QLocale::Language language = QLocale::codeToLanguage(base);
    if (language == QLocale::AnyLanguage || language == QLocale::C) {
        return code;
    }
    const QString iso = languageCode(base);
    for (const LanguageName &entry : kLanguages) {
        if (iso == QLatin1String(entry.code)) {
            return qtTrId(entry.id);
        }
    }
    return QLocale::languageToString(language);
}

QString TrackNames::codec(const QString &codec)
{
    for (const CodecName &entry : kCodecs) {
        if (codec == QLatin1String(entry.codec)) {
            return QString::fromLatin1(entry.name);
        }
    }
    return codec.startsWith(QLatin1String("pcm_")) ? QStringLiteral("PCM") : codec.toUpper();
}

QString TrackNames::channels(int count)
{
    switch (count) {
    case 6:
        return QStringLiteral("5.1");
    case 7:
        return QStringLiteral("6.1");
    case 8:
        return QStringLiteral("7.1");
    default:
        return count > 0 ? QStringLiteral("%1.0").arg(count) : QString();
    }
}

QString TrackNames::name(const TrackInfo &track)
{
    QString first = language(track.lang);
    if (first.isEmpty()) {
        //% "Track %1"
        first = track.title.isEmpty() ? qtTrId("track_number").arg(track.id) : track.title;
    }
    QStringList format{codec(track.codec), track.type == TrackInfo::Audio ? channels(track.channels) : QString()};
    format.removeAll(QString());
    return format.isEmpty() ? first : first + QStringLiteral(" – ") + format.join(QLatin1Char(' '));
}

QString TrackNames::title(const TrackInfo &track)
{
    const QString lang = language(track.lang);
    return lang.isEmpty() || track.title.compare(lang, Qt::CaseInsensitive) == 0 ? QString() : track.title;
}

QString TrackNames::fullName(const TrackInfo &track)
{
    const QString own = title(track);
    return own.isEmpty() ? name(track) : name(track) + QStringLiteral(" · ") + own;
}
