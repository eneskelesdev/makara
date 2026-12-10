// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QFuture>
#include <QTest>

#include <optional>

// Spins the event loop until `future` is finished (at most `timeoutMs`). For futures that are completed by the main
// thread's event loop (HttpClient, TmdbClient): QFuture::result() would block that loop and never return.
template <typename T>
[[nodiscard]] bool waitForFuture(const QFuture<T> &future, int timeoutMs = 15'000)
{
    return QTest::qWaitFor([&future] { return future.isFinished(); }, timeoutMs);
}

// The future's result after waitForFuture(); nullopt on timeout or if it was cancelled.
template <typename T>
[[nodiscard]] std::optional<T> awaitResult(const QFuture<T> &future, int timeoutMs = 15'000)
{
    if (!waitForFuture(future, timeoutMs) || future.isCanceled() || future.resultCount() < 1) {
        return std::nullopt;
    }
    return future.result();
}
