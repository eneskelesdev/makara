// SPDX-License-Identifier: GPL-3.0-or-later
#include "Fmt.h"

#include "platform/LanguageManager.h"

#include <QDateTime>
#include <QLocale>

#include <algorithm>
#include <cmath>

Fmt::Fmt(LanguageManager *languages, QObject *parent)
    : QObject(parent)
    , m_languages(languages)
{
    if (languages != nullptr) {
        connect(languages, &LanguageManager::revisionChanged, this, &Fmt::revisionChanged);
    }
}

int Fmt::revision() const
{
    return m_languages ? m_languages->revision() : 0;
}

QLocale Fmt::locale() const
{
    return m_languages ? m_languages->locale() : QLocale(QLocale::English, QLocale::UnitedStates);
}

QString Fmt::speed(double factor) const
{
    const double hundredths = std::round(factor * 100.0);
    const int decimals = std::fmod(std::abs(hundredths), 10.0) == 0.0 ? 1 : 2;
    return locale().toString(hundredths / 100.0, 'f', decimals) + QLatin1Char('x');
}

QString Fmt::signedSeconds(double seconds) const
{
    //% "s"
    return signedTenths(seconds) + QLatin1Char(' ') + qtTrId("sec_short");
}

QString Fmt::clockPair(double position, double duration) const
{
    //% "%1 / %2"
    return qtTrId("fmt_clock_pair").arg(clock(position), clock(duration));
}

QString Fmt::signedTenths(double value) const
{
    const double tenths = std::round(value * 10.0);
    QString sign;
    if (tenths > 0.0) {
        sign = QStringLiteral("+");
    } else if (tenths < 0.0) {
        sign = QStringLiteral("-");
    }
    return sign + locale().toString(std::abs(tenths) / 10.0, 'f', 1);
}

QString Fmt::clock(double seconds) const
{
    const qint64 total = std::isfinite(seconds) && seconds > 0.0 ? static_cast<qint64>(std::floor(seconds)) : 0;
    const qint64 hours = total / 3600;
    const qint64 minutes = (total % 3600) / 60;
    const qint64 secs = total % 60;
    return QStringLiteral("%1:%2:%3")
        .arg(hours, 2, 10, QLatin1Char('0'))
        .arg(minutes, 2, 10, QLatin1Char('0'))
        .arg(secs, 2, 10, QLatin1Char('0'));
}

QString Fmt::durationMinutes(int minutes) const
{
    const QLocale loc = locale();
    const int total = std::max(minutes, 0);
    const int hours = total / 60;
    const int rest = total % 60;
    if (hours > 0 && rest > 0) {
        //% "%1 h %2 min"
        return qtTrId("fmt_duration_hm").arg(loc.toString(hours), loc.toString(rest));
    }
    if (hours > 0) {
        //% "%1 h"
        return qtTrId("fmt_duration_h").arg(loc.toString(hours));
    }
    //% "%1 min"
    return qtTrId("fmt_duration_m").arg(loc.toString(rest));
}

QString Fmt::count(qint64 value) const
{
    return locale().toString(value);
}

QString Fmt::dateTime(qint64 epochSecs) const
{
    return locale().toString(QDateTime::fromSecsSinceEpoch(epochSecs), QLocale::ShortFormat);
}

QString Fmt::timeOfDay(qint64 epochSecs) const
{
    return locale().toString(QDateTime::fromSecsSinceEpoch(epochSecs).time(), QLocale::ShortFormat);
}

Fmt *Fmt::create(QQmlEngine *qmlEngine, QJSEngine *jsEngine)
{
    // Stateless apart from the LanguageManager link: one instance per engine, owned by the engine.
    return new Fmt(LanguageManager::create(qmlEngine, jsEngine));
}

QString Fmt::bold(const QString &name)
{
    return QStringLiteral("<b>%1</b>").arg(name.toHtmlEscaped());
}

QString Fmt::decimal(double value, int decimals) const
{
    QLocale loc = locale();
    loc.setNumberOptions(QLocale::OmitGroupSeparator);
    return loc.toString(value, 'f', std::clamp(decimals, 0, 6));
}
