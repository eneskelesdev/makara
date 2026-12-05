// SPDX-License-Identifier: GPL-3.0-or-later
#include "LogCapture.h"

#include <QMutex>
#include <QMutexLocker>

#include <algorithm>

namespace {
// Guards s_active and every LogCapture::m_messages list. Recursive: forwarding to a previous handler may log again.
QRecursiveMutex s_mutex;
LogCapture *s_active = nullptr;
} // namespace

LogCapture::LogCapture(PassThrough passThrough)
    : m_passThrough(passThrough)
{
    const QMutexLocker lock(&s_mutex);
    m_outer = s_active;
    s_active = this;
    m_previous = qInstallMessageHandler(&LogCapture::handle);
}

LogCapture::~LogCapture()
{
    const QMutexLocker lock(&s_mutex);
    qInstallMessageHandler(m_previous);
    s_active = m_outer;
}

void LogCapture::handle(QtMsgType type, const QMessageLogContext &context, const QString &text)
{
    QtMessageHandler forward = nullptr;
    {
        const QMutexLocker lock(&s_mutex);
        if (s_active == nullptr) {
            return;
        }
        s_active->m_messages.append(Message{
            .type = type,
            .category = QString::fromUtf8(context.category ? context.category : "default"),
            .text = text,
        });
        if (s_active->m_passThrough == PassThrough::Yes) {
            forward = s_active->m_previous;
        }
    }
    if (forward != nullptr) {
        forward(type, context, text);
    }
}

bool LogCapture::contains(const QString &text) const
{
    return count(text) > 0;
}

bool LogCapture::contains(const QString &text, QtMsgType type) const
{
    const QMutexLocker lock(&s_mutex);
    return std::ranges::any_of(
        m_messages, [&](const Message &message) { return message.type == type && message.text.contains(text); });
}

qsizetype LogCapture::count(const QString &text) const
{
    const QMutexLocker lock(&s_mutex);
    return std::ranges::count_if(m_messages, [&](const Message &message) { return message.text.contains(text); });
}

QList<LogCapture::Message> LogCapture::messages() const
{
    const QMutexLocker lock(&s_mutex);
    return m_messages;
}

qsizetype LogCapture::size() const
{
    const QMutexLocker lock(&s_mutex);
    return m_messages.size();
}

void LogCapture::clear()
{
    const QMutexLocker lock(&s_mutex);
    m_messages.clear();
}
