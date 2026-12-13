// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QString>
#include <QVariant>

#include <optional>

class QDBusVariant;
class QJSEngine;
class QQmlEngine;

// The system's "reduce motion" choice (docs/03-design.md "Hareket": the prefers-reduced-motion counterpart). Qt has no
// style hint for it, so followSystem() reads GNOME's `org.gnome.desktop.interface enable-animations` through the XDG
// Settings portal (asynchronously; the answer and later SettingChanged signals update `reduced`). Without a portal or
// that key, `reduced` stays false. QML singleton `Motion`: posters and cards drop the hover scale and scrolling
// animations when `Motion.reduced` (only opacity changes stay).
//
// main.cpp installs a following instance (setCurrent); QML engines without one (tests, tools) get their own instance
// that never touches D-Bus and whose `reduced` the test may set.
class MotionPreference : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool reduced READ reduced WRITE setReduced NOTIFY reducedChanged FINAL)

public:
    explicit MotionPreference(QObject *parent = nullptr);

    [[nodiscard]] bool reduced() const { return m_reduced; }
    void setReduced(bool reduced);

    // Starts reading and following the system setting (session bus, XDG Settings portal).
    void followSystem();

    // `reduced` for a portal value of enable-animations (a bool, possibly wrapped in QDBusVariant / QDBusArgument
    // variants by the portal's Read method); nullopt if the value is not a bool.
    [[nodiscard]] static std::optional<bool> reducedFromPortalValue(const QVariant &value);

    [[nodiscard]] static MotionPreference *current();
    static void setCurrent(MotionPreference *preference);
    static MotionPreference *create(QQmlEngine *qmlEngine, QJSEngine *jsEngine);

signals:
    void reducedChanged();

private slots:
    void onSettingChanged(const QString &nameSpace, const QString &key, const QDBusVariant &value);

private:
    void readSetting(const QString &method);
    void applyPortalValue(const QVariant &value);

    bool m_reduced = false;
};
