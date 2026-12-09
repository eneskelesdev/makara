// SPDX-License-Identifier: GPL-3.0-or-later
#include "LogCapture.h"

#include <QLoggingCategory>
#include <QThread>
#include <QtTest>

namespace {
Q_LOGGING_CATEGORY(lcTest, "makara.test")

int s_previousHandlerCalls = 0;
void countingHandler(QtMsgType, const QMessageLogContext &, const QString &)
{
    ++s_previousHandlerCalls;
}
} // namespace

class TestLogCapture : public QObject
{
    Q_OBJECT

private slots:
    void capturesMessagesWithTypeAndCategory()
    {
        const LogCapture capture;
        qCInfo(lcTest) << "scan finished in" << 42 << "ms";
        qWarning("disk %s is offline", "Arsiv");

        QVERIFY(capture.contains(QStringLiteral("scan finished in 42 ms")));
        QVERIFY(capture.contains(QStringLiteral("Arsiv is offline")));
        QVERIFY(!capture.contains(QStringLiteral("not logged")));
        QCOMPARE(capture.size(), 2);

        const auto messages = capture.messages();
        QCOMPARE(messages.at(0).type, QtInfoMsg);
        QCOMPARE(messages.at(0).category, QStringLiteral("makara.test"));
        QCOMPARE(messages.at(1).type, QtWarningMsg);
        QCOMPARE(messages.at(1).category, QStringLiteral("default"));
    }

    void filtersByTypeAndCounts()
    {
        const LogCapture capture;
        qCInfo(lcTest) << "retry";
        qCWarning(lcTest) << "retry";
        qCWarning(lcTest) << "retry";
        QVERIFY(capture.contains(QStringLiteral("retry"), QtWarningMsg));
        QVERIFY(capture.contains(QStringLiteral("retry"), QtInfoMsg));
        QVERIFY(!capture.contains(QStringLiteral("retry"), QtCriticalMsg));
        QCOMPARE(capture.count(QStringLiteral("retry")), 3);
    }

    void clearForgetsMessages()
    {
        LogCapture capture;
        qInfo("first");
        capture.clear();
        QCOMPARE(capture.size(), 0);
        QVERIFY(!capture.contains(QStringLiteral("first")));
        qInfo("second");
        QVERIFY(capture.contains(QStringLiteral("second")));
    }

    void restoresPreviousHandler()
    {
        s_previousHandlerCalls = 0;
        const QtMessageHandler qtTestHandler = qInstallMessageHandler(countingHandler);
        {
            const LogCapture capture;
            qInfo("captured, not forwarded");
            QVERIFY(capture.contains(QStringLiteral("captured")));
        }
        QCOMPARE(s_previousHandlerCalls, 0);
        qInfo("after the capture");
        QCOMPARE(s_previousHandlerCalls, 1);
        qInstallMessageHandler(qtTestHandler);
    }

    void passThroughForwardsToPreviousHandler()
    {
        s_previousHandlerCalls = 0;
        const QtMessageHandler qtTestHandler = qInstallMessageHandler(countingHandler);
        {
            const LogCapture capture(LogCapture::PassThrough::Yes);
            qInfo("both");
            QVERIFY(capture.contains(QStringLiteral("both")));
        }
        QCOMPARE(s_previousHandlerCalls, 1);
        qInstallMessageHandler(qtTestHandler);
    }

    void nestedCapturesRestoreTheOuterOne()
    {
        const LogCapture outer;
        {
            const LogCapture inner;
            qInfo("inner message");
            QVERIFY(inner.contains(QStringLiteral("inner message")));
        }
        QVERIFY(!outer.contains(QStringLiteral("inner message")));
        qInfo("outer message");
        QVERIFY(outer.contains(QStringLiteral("outer message")));
    }

    // Review T-002: an inner pass-through capture inside another capture recursed forever (segfault).
    void nestedPassThroughDeliversToTheOuterCapture()
    {
        s_previousHandlerCalls = 0;
        const QtMessageHandler qtTestHandler = qInstallMessageHandler(countingHandler);
        {
            const LogCapture outer;
            {
                const LogCapture inner(LogCapture::PassThrough::Yes);
                qInfo("seen by both");
                QCOMPARE(inner.count(QStringLiteral("seen by both")), 1);
                QCOMPARE(outer.count(QStringLiteral("seen by both")), 1);
            }
            qInfo("outer only");
            QCOMPARE(outer.count(QStringLiteral("outer only")), 1);
        }
        // The outer capture does not pass through: nothing reached the original handler.
        QCOMPARE(s_previousHandlerCalls, 0);
        qInstallMessageHandler(qtTestHandler);
    }

    void nestedPassThroughChainReachesTheOriginalHandlerOnce()
    {
        s_previousHandlerCalls = 0;
        const QtMessageHandler qtTestHandler = qInstallMessageHandler(countingHandler);
        {
            const LogCapture outer(LogCapture::PassThrough::Yes);
            const LogCapture middle(LogCapture::PassThrough::Yes);
            const LogCapture inner(LogCapture::PassThrough::Yes);
            qInfo("everywhere");
            QCOMPARE(inner.count(QStringLiteral("everywhere")), 1);
            QCOMPARE(middle.count(QStringLiteral("everywhere")), 1);
            QCOMPARE(outer.count(QStringLiteral("everywhere")), 1);
        }
        QCOMPARE(s_previousHandlerCalls, 1);
        qInstallMessageHandler(qtTestHandler);
    }

    void capturesMessagesFromOtherThreads()
    {
        const LogCapture capture;
        QThread *thread = QThread::create([] { qCWarning(lcTest) << "from worker"; });
        thread->start();
        QVERIFY(thread->wait(5000));
        delete thread;
        QVERIFY(capture.contains(QStringLiteral("from worker"), QtWarningMsg));
    }
};

QTEST_GUILESS_MAIN(TestLogCapture)
#include "tst_log_capture.moc"
