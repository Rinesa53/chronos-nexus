#pragma once
#include "ExecutionBudget.h"
#include "ResourceSimulationOptions.h"
#include <cstdint>

namespace chronos {
struct FlightExecutionOptions {
    bool stochastic = false;
    std::uint64_t seed = 1;
    bool sampleSpacecraftFailure = true;
    ExecutionBudget* budget = nullptr;
    ResourceSimulationOptions resources;
};
}
