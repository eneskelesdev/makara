// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QString>
#include <QtLogging>

// Captures Qt log messages (qDebug/qCInfo/qWarning/...) emitted while the object is alive by installing a Qt
// message handler; the previous handler is restored on destruction. Captures nest (the innermost one receives the
// messages; an inner PassThrough::Yes capture also hands them to the enclosing capture, and so on outwards).
// Thread-safe: messages from worker threads are recorded too. Only messages that are enabled for their
// logging category reach the handler (see QT_LOGGING_RULES / QLoggingCategory::setFilterRules).
class LogCapture
{
public:
    struct Message
    {
        QtMsgType type = QtDebugMsg;
        QString category; // e.g. "makara.scan", "default"
        QString text;
    };

    enum class PassThrough { No, Yes }; // Yes: also forward every message to the previous handler

    explicit LogCapture(PassThrough passThrough = PassThrough::No);
    ~LogCapture();

    LogCapture(const LogCapture &) = delete;
    LogCapture &operator=(const LogCapture &) = delete;

    // True if any captured message text contains `text` (case-sensitive).
    [[nodiscard]] bool contains(const QString &text) const;
    // Same, restricted to messages of `type` (e.g. QtWarningMsg).
    [[nodiscard]] bool contains(const QString &text, QtMsgType type) const;
    // Number of captured messages whose text contains `text`.
    [[nodiscard]] qsizetype count(const QString &text) const;

    [[nodiscard]] QList<Message> messages() const;
    [[nodiscard]] qsizetype size() const;
    void clear();

private:
    static void handle(QtMsgType type, const QMessageLogContext &context, const QString &text);

    QList<Message> m_messages;
    QtMessageHandler m_previous = nullptr;
    LogCapture *m_outer = nullptr;
    PassThrough m_passThrough;
};
