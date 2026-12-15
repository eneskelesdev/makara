// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QtTypes>

// What a playback position means for the stored progress (US-016, US-017).
namespace ProgressPolicy {

constexpr double kMinSavedSeconds = 30.0; // less than this is "not started"

enum class Action : quint8 {
    Keep,        // too early: whatever is stored stays (also the position saved before a "Start over")
    Save,        // store the position
    MarkWatched, // watched, no saved position
};

// `durationS` <= 0: unknown, nothing is ever watched then. The 90 % limit is fixed (G2) and goes before the 30 s one,
// so a short clip can be watched too.
[[nodiscard]] Action actionFor(double positionS, double durationS);

} // namespace ProgressPolicy
