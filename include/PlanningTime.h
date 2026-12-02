#pragma once

#include "UncertaintyModel.h"

#include <stdexcept>

namespace chronos {

enum class TravelTimePolicy {
    Expected,
    UpperBound
};

inline void validateTravelTimePolicy(
    TravelTimePolicy policy
) {
    if (
        policy != TravelTimePolicy::Expected
        && policy != TravelTimePolicy::UpperBound
    ) {
        throw std::invalid_argument(
            "Invalid travel time policy"
        );
    }
}

inline double planningTravelTime(
    const Route& route,
    TravelTimePolicy policy
) {
    validateTravelTimePolicy(policy);

    if (policy == TravelTimePolicy::UpperBound) {
        return UncertaintyModel::bounds(route).second;
    }

    return route.travelTime;
}

}
