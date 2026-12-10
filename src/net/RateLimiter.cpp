// SPDX-License-Identifier: GPL-3.0-or-later
#include "RateLimiter.h"

#include <algorithm>
#include <utility>

RateLimiter::RateLimiter(int maxRequests, std::chrono::milliseconds window, QObject *parent)
    : QObject(parent)
    , m_maxRequests(std::max(1, maxRequests))
    , m_window(std::max(std::chrono::milliseconds(1), window))
{
    m_clock.start();
    m_timer.setSingleShot(true);
    m_timer.setTimerType(Qt::PreciseTimer);
    connect(&m_timer, &QTimer::timeout, this, &RateLimiter::drain);
}

RateLimiter::~RateLimiter() = default;

void RateLimiter::acquire(QObject *context, std::function<void()> callback)
{
    m_queue.push_back(Entry{.context = context, .callback = std::move(callback)});
    drain();
}

void RateLimiter::drain()
{
    const qint64 window = m_window.count();
    while (!m_queue.empty()) {
        const qint64 now = m_clock.elapsed();
        while (!m_released.empty() && m_released.front() + window <= now) {
            m_released.pop_front();
        }
        if (std::cmp_greater_equal(m_released.size(), m_maxRequests)) {
            // The oldest release leaves the window at front + window; wait until then.
            m_timer.start(static_cast<int>(std::max<qint64>(1, m_released.front() + window - now)));
            return;
        }
        Entry entry = std::move(m_queue.front());
        m_queue.pop_front();
        if (!entry.context) {
            continue; // its owner is gone: does not use a slot
        }
        m_released.push_back(now);
        entry.callback(); // may call acquire() again (re-entrant: the queue state is consistent here)
    }
}
