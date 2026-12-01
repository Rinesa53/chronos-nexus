#pragma once

#include "Route.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
#include <stdexcept>
#include <utility>

namespace chronos {

struct TravelSample {
    double duration = 0;
    bool routeFailed = false;
};

class UncertaintyModel {
private:
    std::mt19937_64 engine;

    double unit() {
        return static_cast<double>(
            engine() >> 11
        ) * 0x1.0p-53;
    }

public:
    explicit UncertaintyModel(
        std::uint64_t seed = 1
    )
        : engine(seed) {
    }

    void reset(std::uint64_t seed) {
        engine.seed(seed);
    }

    static void validateRoute(const Route& route) {
        if (
            !std::isfinite(route.travelTime)
            || route.travelTime < 0
            || !std::isfinite(route.minimumTravelTime)
            || route.minimumTravelTime < 0
            || !std::isfinite(route.maximumTravelTime)
            || route.maximumTravelTime < 0
            || !std::isfinite(route.reliability)
            || route.reliability < 0
            || route.reliability > 1
        ) {
            throw std::invalid_argument(
                "Invalid route uncertainty parameters"
            );
        }

        const bool fixed =
            route.minimumTravelTime == 0
            && route.maximumTravelTime == 0;

        if (
            !fixed
            && (
                route.minimumTravelTime > route.travelTime
                || route.travelTime > route.maximumTravelTime
            )
        ) {
            throw std::invalid_argument(
                "Expected travel time must lie within bounds"
            );
        }
    }

    static std::pair<double, double> bounds(
        const Route& route
    ) {
        validateRoute(route);

        if (
            route.minimumTravelTime == 0
            && route.maximumTravelTime == 0
        ) {
            return {
                route.travelTime,
                route.travelTime
            };
        }

        return {
            route.minimumTravelTime,
            route.maximumTravelTime
        };
    }

    TravelSample sampleRoute(
        const Route& route,
        double speed = 1
    ) {
        const auto [low, high] = bounds(route);

        if (
            !route.available
            || !std::isfinite(speed)
            || speed <= 0
        ) {
            throw std::invalid_argument(
                "Cannot sample an unavailable route or invalid speed"
            );
        }

        const bool failed =
            unit() >= route.reliability;

        const double branch = unit();
        const double position = unit();

        double time = route.travelTime;

        if (high > low) {
            // Preserve travelTime as the expected value.
            const double leftProbability =
                (high - route.travelTime)
                / (high - low);

            time = branch < leftProbability
                ? low
                    + (route.travelTime - low) * position
                : route.travelTime
                    + (high - route.travelTime) * position;

            time = std::clamp(time, low, high);
        }

        const double duration = time / speed;

        if (!std::isfinite(duration)) {
            throw std::overflow_error(
                "Sampled travel duration overflow"
            );
        }

        return {duration, failed};
    }

    bool spacecraftSurvives(double reliability) {
        if (
            !std::isfinite(reliability)
            || reliability < 0
            || reliability > 1
        ) {
            throw std::invalid_argument(
                "Invalid spacecraft reliability"
            );
        }

        return unit() < reliability;
    }
};

}