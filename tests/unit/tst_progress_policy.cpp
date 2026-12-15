// SPDX-License-Identifier: GPL-3.0-or-later
// T-026 (US-016, US-017): what a position means, at the limits.
#include "ProgressPolicy.h"

#include <QtTest>

using ProgressPolicy::Action;

class TestProgressPolicy : public QObject
{
    Q_OBJECT

private slots:
    void limits_data()
    {
        QTest::addColumn<double>("position");
        QTest::addColumn<double>("duration");
        QTest::addColumn<int>("action");
        const auto row = [](const char *name, double position, double duration, Action action) {
            QTest::newRow(name) << position << duration << static_cast<int>(action);
        };
        row("start", 0.0, 6000.0, Action::Keep);
        row("29.9 s", 29.9, 6000.0, Action::Keep);
        row("30.0 s", 30.0, 6000.0, Action::Save);
        row("89.9 %", 5394.0, 6000.0, Action::Save);
        row("90.0 %", 5400.0, 6000.0, Action::MarkWatched);
        row("end", 6000.0, 6000.0, Action::MarkWatched);
        row("90 % of an odd duration", 1318.5, 1465.0, Action::MarkWatched);
        row("short clip, 90 %", 18.0, 20.0, Action::MarkWatched);
        row("short clip, before", 17.9, 20.0, Action::Keep);
        row("unknown duration", 5000.0, 0.0, Action::Save);
    }

    void limits()
    {
        QFETCH(double, position);
        QFETCH(double, duration);
        QFETCH(int, action);
        QCOMPARE(static_cast<int>(ProgressPolicy::actionFor(position, duration)), action);
    }
};

QTEST_APPLESS_MAIN(TestProgressPolicy)
#include "tst_progress_policy.moc"
