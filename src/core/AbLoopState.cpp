// SPDX-License-Identifier: GPL-3.0-or-later
#include "AbLoopState.h"

namespace {
// Positions are doubles from the engine: "A + 0.5 s" must not fail on the last bits.
constexpr double kEpsilon = 1e-6;
} // namespace

AbLoopState::Result AbLoopState::press(double position)
{
    if (m_b) {
        clear();
        return Result::Cleared;
    }
    if (!m_a) {
        m_a = position;
        return Result::ASet;
    }
    if (position + kEpsilon < *m_a + kMinLength) {
        return Result::BRejected;
    }
    m_b = position;
    return Result::BSet;
}

bool AbLoopState::seekTo(double position)
{
    if (!m_b || position <= *m_b) {
        return false;
    }
    clear();
    return true;
}

void AbLoopState::clear()
{
    m_a.reset();
    m_b.reset();
}
