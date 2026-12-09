// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDateTime>
#include <QtTypes>

// Wall-clock time source (ADR-010): everything that stores or compares timestamps takes a Clock, so tests can use a
// fixed or manually advanced time. Timestamps are Unix epoch seconds (architecture: data model).
class Clock
{
public:
    Clock() = default;
    virtual ~Clock() = default;
    Clock(const Clock &) = delete;
    Clock &operator=(const Clock &) = delete;
    Clock(Clock &&) = delete;
    Clock &operator=(Clock &&) = delete;

    [[nodiscard]] virtual qint64 nowSecs() const = 0;
};

class SystemClock final : public Clock
{
public:
    [[nodiscard]] qint64 nowSecs() const override { return QDateTime::currentSecsSinceEpoch(); }

    // Process-wide instance for production wiring.
    [[nodiscard]] static const SystemClock &instance()
    {
        static const SystemClock clock;
        return clock;
    }
};

// A clock that only moves when told to (tests; also usable for deterministic tools).
class ManualClock final : public Clock
{
public:
    explicit ManualClock(qint64 nowSecs = 1'700'000'000)
        : m_now(nowSecs)
    {}

    [[nodiscard]] qint64 nowSecs() const override { return m_now; }
    void set(qint64 nowSecs) { m_now = nowSecs; }
    void advance(qint64 seconds) { m_now += seconds; }

private:
    qint64 m_now;
};
