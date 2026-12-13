// SPDX-License-Identifier: GPL-3.0-or-later
// T-013: sliding-window RateLimiter (ADR-004, NFR-10). Short windows keep the test fast; the TMDB setting (20 per
// second) is checked end to end against the fake server in tst_tmdb_client.
#include "net/RateLimiter.h"

#include <QElapsedTimer>
#include <QtTest>

#include <memory>

using namespace std::chrono_literals;

class TestRateLimiter : public QObject
{
    Q_OBJECT

private slots:
    void releasesUpToTheLimitAtOnce()
    {
        RateLimiter limiter(5, 300ms);
        QObject context;
        int released = 0;
        for (int i = 0; i < 12; ++i) {
            limiter.acquire(&context, [&released] { ++released; });
        }
        QCOMPARE(released, 5);
        QCOMPARE(limiter.pendingCount(), 7);
    }

    void neverExceedsTheLimitInAnyWindow()
    {
        constexpr int kMax = 5;
        constexpr qint64 kWindow = 200;
        RateLimiter limiter(kMax, std::chrono::milliseconds(kWindow));
        QObject context;
        QElapsedTimer clock;
        clock.start();
        QList<qint64> times;
        for (int i = 0; i < 17; ++i) {
            limiter.acquire(&context, [&times, &clock] { times.append(clock.elapsed()); });
        }
        QVERIFY(QTest::qWaitFor([&times] { return times.size() == 17; }, 5000));
        for (qsizetype i = kMax; i < times.size(); ++i) {
            // The (i)th release may only happen once the (i - kMax)th has left the window.
            QVERIFY2(times[i] - times[i - kMax] >= kWindow - 1, // 1 ms: two clocks, millisecond rounding
                     qPrintable(QStringLiteral("release %1 at %2 ms, release %3 at %4 ms")
                                    .arg(i)
                                    .arg(times[i])
                                    .arg(i - kMax)
                                    .arg(times[i - kMax])));
        }
        // 17 releases with 5 per 200 ms need at least 3 full windows.
        QVERIFY(times.last() >= 3 * kWindow);
    }

    void keepsFifoOrder()
    {
        RateLimiter limiter(2, 50ms);
        QObject context;
        QList<int> order;
        for (int i = 0; i < 7; ++i) {
            limiter.acquire(&context, [&order, i] { order.append(i); });
        }
        QVERIFY(QTest::qWaitFor([&order] { return order.size() == 7; }, 3000));
        QCOMPARE(order, (QList<int>{0, 1, 2, 3, 4, 5, 6}));
    }

    void dropsCallbacksOfDestroyedContext()
    {
        RateLimiter limiter(1, 50ms);
        QObject keep;
        auto gone = std::make_unique<QObject>();
        QList<QString> ran;
        limiter.acquire(&keep, [&ran] { ran.append(QStringLiteral("first")); });
        limiter.acquire(gone.get(), [&ran] { ran.append(QStringLiteral("dropped")); });
        limiter.acquire(&keep, [&ran] { ran.append(QStringLiteral("last")); });
        gone.reset();
        QVERIFY(QTest::qWaitFor([&ran] { return ran.size() == 2; }, 2000));
        QTest::qWait(120);
        QCOMPARE(ran, (QList<QString>{QStringLiteral("first"), QStringLiteral("last")}));
    }

    void reentrantAcquireFromCallback()
    {
        RateLimiter limiter(3, 50ms);
        QObject context;
        int count = 0;
        std::function<void()> chain = [&] {
            ++count;
            if (count < 6) {
                limiter.acquire(&context, chain);
            }
        };
        limiter.acquire(&context, chain);
        QVERIFY(QTest::qWaitFor([&count] { return count == 6; }, 2000));
    }

    void destroyedLimiterRunsNothing()
    {
        int ran = 0;
        QObject context;
        {
            RateLimiter limiter(1, 50ms);
            limiter.acquire(&context, [&ran] { ++ran; });
            limiter.acquire(&context, [&ran] { ++ran; });
        }
        QTest::qWait(100);
        QCOMPARE(ran, 1);
    }
};

QTEST_GUILESS_MAIN(TestRateLimiter)
#include "tst_rate_limiter.moc"
