// SPDX-License-Identifier: GPL-3.0-or-later
#include "ProgressPolicy.h"

ProgressPolicy::Action ProgressPolicy::actionFor(double positionS, double durationS)
{
    // 90 % without the rounding of 0.9.
    if (durationS > 0.0 && positionS * 10.0 >= durationS * 9.0) {
        return Action::MarkWatched;
    }
    return positionS >= kMinSavedSeconds ? Action::Save : Action::Keep;
}
