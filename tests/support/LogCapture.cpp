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
        // The innermost capture records the message. With PassThrough::Yes it is also handed to the previous handler;
        // when that handler is an enclosing LogCapture (i.e. this very function), the message is delivered to that
        // capture directly instead of calling handle() again, which would record it into s_active forever.
        for (LogCapture *capture = s_active; capture != nullptr; capture = capture->m_outer) {
            capture->m_messages.append(Message{
                .type = type,
                .category = QString::fromUtf8(context.category ? context.category : "default"),
                .text = text,
            });
            if (capture->m_passThrough == PassThrough::No) {
                break;
            }
            if (capture->m_previous != &LogCapture::handle) {
                forward = capture->m_previous;
                break;
            }
            // The previous handler is the enclosing capture (m_outer): continue the loop with it.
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
