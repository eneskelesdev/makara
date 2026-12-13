// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QPointer>
#include <QTimer>

#include <chrono>
#include <deque>
#include <functional>

// Sliding-window request limiter (ADR-004, NFR-10): at most `maxRequests` callbacks are released within any `window`
// (TMDB: 20 per second; OpenSubtitles: 1 per second). Requests beyond that wait in FIFO order and are released by a
// timer as soon as the window allows. Main thread only.
class RateLimiter : public QObject
{
    Q_OBJECT

public:
    RateLimiter(int maxRequests, std::chrono::milliseconds window, QObject *parent = nullptr);
    ~RateLimiter() override;

    RateLimiter(const RateLimiter &) = delete;
    RateLimiter &operator=(const RateLimiter &) = delete;
    RateLimiter(RateLimiter &&) = delete;
    RateLimiter &operator=(RateLimiter &&) = delete;

    // Runs `callback` now if the window has room, otherwise later in queue order. The callback is dropped (never run)
    // if `context` is destroyed before its turn, or if the limiter itself is destroyed.
    void acquire(QObject *context, std::function<void()> callback);

    [[nodiscard]] int maxRequests() const { return m_maxRequests; }
    [[nodiscard]] std::chrono::milliseconds window() const { return m_window; }
    [[nodiscard]] qsizetype pendingCount() const { return static_cast<qsizetype>(m_queue.size()); }

private:
    struct Entry
    {
        QPointer<QObject> context;
        std::function<void()> callback;
    };

    void drain();

    int m_maxRequests;
    std::chrono::milliseconds m_window;
    QElapsedTimer m_clock;
    std::deque<qint64> m_released; // release times (ms on m_clock) within the current window
    std::deque<Entry> m_queue;
    QTimer m_timer;
};
