// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QtTypes>

#include <optional>

// A-B repeat (US-012): the points of the loop and the rules of the L key. Pure state, in seconds; the caller applies
// the points to the engine and shows the messages. Speed changes and seeks inside or before the range do not touch it.
class AbLoopState
{
public:
    // B must be at least this far after A.
    static constexpr double kMinLength = 0.5;

    enum class Result : quint8 {
        ASet,      // no loop: the position became A
        BSet,      // A was set: the position became B, the loop runs
        BRejected, // A was set, but the position is not at least kMinLength after it; nothing changed
        Cleared,   // the loop ran: both points are gone
    };

    // The L key / A-B button at `position`.
    Result press(double position);
    // The user jumped to `position`. true: the jump went past B, which ended the running loop (points cleared).
    bool seekTo(double position);
    void clear();

    [[nodiscard]] std::optional<double> a() const { return m_a; }
    [[nodiscard]] std::optional<double> b() const { return m_b; }
    [[nodiscard]] bool active() const { return m_b.has_value(); }

private:
    std::optional<double> m_a;
    std::optional<double> m_b;
};
