#pragma once

#include "MissionScheduler.h"

#include <cstddef>

namespace chronos {

struct MissionDispatchReport {
    double time = 0;

    std::size_t pendingBefore = 0;
    std::size_t freeShipsBefore = 0;
    std::size_t assigned = 0;
    std::size_t pendingAfter = 0;

    ScheduleResult plan;
};

}