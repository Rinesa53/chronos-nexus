#pragma once

#include <cstdint>

namespace chronos {

struct FlightExecutionOptions {
    bool stochastic = false;
    std::uint64_t seed = 1;
    bool sampleSpacecraftFailure = true;
};

}