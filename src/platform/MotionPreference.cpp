// SPDX-License-Identifier: GPL-3.0-or-later
#include "MotionPreference.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>
#include <QJSEngine>
#include <QLoggingCategory>

using namespace Qt::StringLiterals;

namespace {

Q_LOGGING_CATEGORY(lcMotion, "makara.ui", QtInfoMsg)

MotionPreference *s_current = nullptr;

const QString kPortalService = u"org.freedesktop.portal.Desktop"_s;
const QString kPortalPath = u"/org/freedesktop/portal/desktop"_s;
const QString kSettingsInterface = u"org.freedesktop.portal.Settings"_s;
const QString kNamespace = u"org.gnome.desktop.interface"_s;
const QString kKey = u"enable-animations"_s;

// Nested variants never go deeper than this in practice (Read wraps the value twice).
constexpr int kMaxVariantDepth = 4;

} // namespace

MotionPreference::MotionPreference(QObject *parent)
    : QObject(parent)
{}

void MotionPreference::setReduced(bool reduced)
{
    if (reduced == m_reduced) {
        return;
    }
    m_reduced = reduced;
    emit reducedChanged();
}

void MotionPreference::followSystem()
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        qCInfo(lcMotion) << "motion: no session bus; animations stay on";
        return;
    }
    bus.connect(kPortalService, kPortalPath, kSettingsInterface, u"SettingChanged"_s, this,
                SLOT(onSettingChanged(QString, QString, QDBusVariant)));
    readSetting(u"ReadOne"_s);
}

void MotionPreference::readSetting(const QString &method)
{
    QDBusMessage call = QDBusMessage::createMethodCall(kPortalService, kPortalPath, kSettingsInterface, method);
    call << kNamespace << kKey;
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, method](QDBusPendingCallWatcher *finished) {
        finished->deleteLater();
        const QDBusMessage reply = finished->reply();
        if (reply.type() == QDBusMessage::ErrorMessage) {
            // Portal Settings version 1 has only Read (the value wrapped once more).
            if (method == u"ReadOne"_s && reply.errorName() == u"org.freedesktop.DBus.Error.UnknownMethod"_s) {
                readSetting(u"Read"_s);
                return;
            }
            qCInfo(lcMotion) << "motion: system animation setting not readable:" << reply.errorName();
            return;
        }
        if (!reply.arguments().isEmpty()) {
            applyPortalValue(reply.arguments().constFirst());
        }
    });
}

void MotionPreference::onSettingChanged(const QString &nameSpace, const QString &key, const QDBusVariant &value)
{
    if (nameSpace == kNamespace && key == kKey) {
        applyPortalValue(value.variant());
    }
}

void MotionPreference::applyPortalValue(const QVariant &value)
{
    if (const std::optional<bool> reduced = reducedFromPortalValue(value)) {
        qCInfo(lcMotion) << "motion: system animations" << (*reduced ? "off" : "on");
        setReduced(*reduced);
    }
}

std::optional<bool> MotionPreference::reducedFromPortalValue(const QVariant &value)
{
    QVariant unwrapped = value;
    for (int depth = 0; depth < kMaxVariantDepth && unwrapped.metaType() == QMetaType::fromType<QDBusVariant>();
         ++depth) {
        unwrapped = qvariant_cast<QDBusVariant>(unwrapped).variant();
    }
    if (unwrapped.metaType() != QMetaType::fromType<bool>()) {
        return std::nullopt;
    }
    return !unwrapped.toBool(); // enable-animations: true = motion on
}

MotionPreference *MotionPreference::current()
{
    return s_current;
}

void MotionPreference::setCurrent(MotionPreference *preference)
{
    s_current = preference;
}

MotionPreference *MotionPreference::create(QQmlEngine * /*qmlEngine*/, QJSEngine * /*jsEngine*/)
{
    if (s_current != nullptr) {
        QJSEngine::setObjectOwnership(s_current, QJSEngine::CppOwnership);
        return s_current;
    }
    // No installed instance (tests, tools): one per engine, owned by it, not following the system.
    return new MotionPreference();
}
