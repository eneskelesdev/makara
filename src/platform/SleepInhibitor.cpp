// SPDX-License-Identifier: GPL-3.0-or-later
#include "SleepInhibitor.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QLoggingCategory>
#include <QVariantMap>

Q_LOGGING_CATEGORY(lcSleep, "makara.player")

namespace {

const QString kPortalService = QStringLiteral("org.freedesktop.portal.Desktop");
const QString kPortalPath = QStringLiteral("/org/freedesktop/portal/desktop");
const QString kPortalInhibit = QStringLiteral("org.freedesktop.portal.Inhibit");
const QString kPortalRequest = QStringLiteral("org.freedesktop.portal.Request");
const QString kScreenSaverService = QStringLiteral("org.freedesktop.ScreenSaver");
const QString kScreenSaverPath = QStringLiteral("/org/freedesktop/ScreenSaver");

constexpr uint kSuspend = 4; // portal flags
constexpr uint kIdle = 8;

// Shown by the desktop's own tools, not by Makara: not translated.
const QString kReason = QStringLiteral("Playing a video");

} // namespace

DBusSleepInhibitor::DBusSleepInhibitor(QObject *parent)
    : QObject(parent)
{}

DBusSleepInhibitor::~DBusSleepInhibitor()
{
    release();
}

void DBusSleepInhibitor::inhibit()
{
    m_wanted = true;
    if (!m_pending && m_portalRequest.isEmpty() && !m_screenSaver) {
        requestFromPortal();
    }
}

void DBusSleepInhibitor::release()
{
    m_wanted = false;
    // A request still on its way is undone when its answer arrives (answered()).
    if (!m_portalRequest.isEmpty()) {
        QDBusConnection::sessionBus().call(
            QDBusMessage::createMethodCall(kPortalService, m_portalRequest, kPortalRequest, QStringLiteral("Close")),
            QDBus::NoBlock);
        m_portalRequest.clear();
    }
    if (m_screenSaver) {
        QDBusMessage message = QDBusMessage::createMethodCall(kScreenSaverService, kScreenSaverPath,
                                                              kScreenSaverService, QStringLiteral("UnInhibit"));
        message << *m_screenSaver;
        QDBusConnection::sessionBus().call(message, QDBus::NoBlock);
        m_screenSaver.reset();
    }
}

void DBusSleepInhibitor::requestFromPortal()
{
    m_pending = true;
    QDBusMessage message =
        QDBusMessage::createMethodCall(kPortalService, kPortalPath, kPortalInhibit, QStringLiteral("Inhibit"));
    message << QString() << (kSuspend | kIdle) << QVariantMap{{QStringLiteral("reason"), kReason}};
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
        watcher->deleteLater();
        const QDBusPendingReply<QDBusObjectPath> reply = *watcher;
        if (reply.isError()) {
            qCInfo(lcSleep) << "no portal sleep inhibition:" << reply.error().name();
            requestFromScreenSaver();
            return;
        }
        m_portalRequest = reply.value().path();
        answered();
    });
}

void DBusSleepInhibitor::requestFromScreenSaver()
{
    QDBusMessage message = QDBusMessage::createMethodCall(kScreenSaverService, kScreenSaverPath, kScreenSaverService,
                                                          QStringLiteral("Inhibit"));
    message << QStringLiteral("makara") << kReason;
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
        watcher->deleteLater();
        const QDBusPendingReply<uint> reply = *watcher;
        if (reply.isError()) {
            qCWarning(lcSleep) << "the screen may turn off during playback:" << reply.error().name();
        } else {
            m_screenSaver = reply.value();
        }
        answered();
    });
}

void DBusSleepInhibitor::answered()
{
    m_pending = false;
    if (!m_wanted) {
        release();
    }
}
