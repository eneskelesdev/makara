// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QPointer>
#include <QString>

class LanguageManager;
class QJSEngine;
class QQmlEngine;

// Language-aware number and duration formatting (US-034, ADR-008): Turkish uses a decimal comma, English a decimal
// point. Every function follows LanguageManager::locale() and the current translators.
//
// QML bindings do not track what a C++ function reads, so make them depend on `revision` explicitly; the binding
// is then re-evaluated when the language changes (a comma expression would trip qmllint's [comma] check):
//     text: {
//         Fmt.revision;
//         return Fmt.speed(Player.speed);
//     }
class Fmt : public QObject
{
    Q_OBJECT

    Q_PROPERTY(int revision READ revision NOTIFY revisionChanged FINAL)

public:
    explicit Fmt(LanguageManager *languages, QObject *parent = nullptr);

    [[nodiscard]] int revision() const;

    // Playback speed: 1.3 -> "1,3x" / "1.3x"; two decimals when needed (1.25 -> "1,25x").
    Q_INVOKABLE QString speed(double factor) const;
    // Signed delay with one decimal: 0.3 -> "+0,3 sn" / "+0.3 s", -1.2 -> "-1,2 sn" / "-1.2 s", 0 -> "0,0 sn".
    Q_INVOKABLE QString signedSeconds(double seconds) const;
    // The same without the unit: "+0,3" / "+0.3" (input field).
    Q_INVOKABLE QString signedTenths(double value) const;
    // Elapsed and total time: "00:28:40 / 00:48:12".
    Q_INVOKABLE QString clockPair(double position, double duration) const;
    // Clock time HH:MM:SS: 1720 -> "00:28:40". Negative values count as 0.
    Q_INVOKABLE QString clock(double seconds) const;
    // Runtime: 124 -> "2 sa 4 dk" / "2 h 4 min", 120 -> "2 sa" / "2 h", 52 -> "52 dk" / "52 min".
    Q_INVOKABLE QString durationMinutes(int minutes) const;
    // Integer with the locale's group separator: 1380 -> "1.380" / "1,380".
    Q_INVOKABLE QString count(qint64 value) const;
    // Local date and time in the locale's short format: "9.12.2026 14:32" / "12/9/26 2:32 PM" (last scan).
    Q_INVOKABLE QString dateTime(qint64 epochSecs) const;
    // Local time of day: "03:00" / "3:00 AM" (when the download quota starts again).
    Q_INVOKABLE QString timeOfDay(qint64 epochSecs) const;
    // Fixed decimals, no group separator: (23.976, 2) -> "23,98" / "23.98" (diagnostics: frame rate).
    Q_INVOKABLE QString decimal(double value, int decimals) const;

    // A name from outside (disk, file) in bold inside a Text.StyledText text; its own markup characters stay text.
    Q_INVOKABLE static QString bold(const QString &name);

    // QML singleton factory (qml/registration/PlatformRegistration.h): a new, engine-owned instance.
    static Fmt *create(QQmlEngine *qmlEngine, QJSEngine *jsEngine);

signals:
    void revisionChanged();

private:
    [[nodiscard]] QLocale locale() const;

    QPointer<LanguageManager> m_languages;
};
