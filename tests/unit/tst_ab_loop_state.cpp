// SPDX-License-Identifier: GPL-3.0-or-later
// T-022: A-B repeat rules (US-012).
#include "AbLoopState.h"

#include <QtTest>

using Result = AbLoopState::Result;

class TestAbLoopState : public QObject
{
    Q_OBJECT

private slots:
    void setsAThenBThenClears()
    {
        AbLoopState loop;
        QCOMPARE(loop.press(10.0), Result::ASet);
        QCOMPARE(loop.a(), 10.0);
        QVERIFY(!loop.active());
        QCOMPARE(loop.press(12.0), Result::BSet);
        QCOMPARE(loop.b(), 12.0);
        QVERIFY(loop.active());
        QCOMPARE(loop.press(11.0), Result::Cleared);
        QVERIFY(!loop.a() && !loop.b());
    }

    void bMustBeHalfASecondAfterA()
    {
        AbLoopState loop;
        loop.press(10.1);
        QCOMPARE(loop.press(10.1), Result::BRejected);
        QCOMPARE(loop.press(3.0), Result::BRejected);
        QCOMPARE(loop.press(10.59), Result::BRejected);
        QCOMPARE(loop.a(), 10.1);
        QCOMPARE(loop.press(10.1 + 0.5), Result::BSet);
    }

    void onlyAJumpPastBEndsTheLoop()
    {
        AbLoopState loop;
        QVERIFY(!loop.seekTo(100.0));
        loop.press(10.0);
        QVERIFY(!loop.seekTo(100.0)); // only A: nothing to end
        QCOMPARE(loop.a(), 10.0);
        loop.press(20.0);
        QVERIFY(!loop.seekTo(2.0)); // before A
        QVERIFY(!loop.seekTo(15.0));
        QVERIFY(!loop.seekTo(20.0));
        QVERIFY(loop.active());
        QVERIFY(loop.seekTo(20.1));
        QVERIFY(!loop.a() && !loop.b());
    }
};

QTEST_APPLESS_MAIN(TestAbLoopState)
#include "tst_ab_loop_state.moc"
