// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "platform/SleepInhibitor.h"

class FakeSleepInhibitor final : public SleepInhibitor
{
public:
    void inhibit() override { active = true; }
    void release() override { active = false; }

    bool active = false;
};
