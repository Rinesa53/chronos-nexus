#pragma once

#include "Route.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <stdexcept>
#include <utility>

namespace chronos {

struct RouteEndpointsHash {
    std::size_t operator()(const std::pair<int, int>& endpoints) const noexcept {
        const auto from = static_cast<std::uint32_t>(endpoints.first);
        const auto to = static_cast<std::uint32_t>(endpoints.second);
        std::uint64_t key = (static_cast<std::uint64_t>(from) << 32) | to;
        key ^= key >> 33;
        key *= 0xff51afd7ed558ccdULL;
        key ^= key >> 33;
        return static_cast<std::size_t>(key);
    }
};

using RouteReservations = std::unordered_map<std::pair<int, int>, double, RouteEndpointsHash>;

inline double availableRouteCapacity(
    const Route& route,
    const RouteReservations* reservations = nullptr
) {
    double used = 0.0;
    if (reservations != nullptr) {
        auto entry = reservations->find({route.from, route.to});
        if (entry != reservations->end()) used = entry->second;
    }
    if (!std::isfinite(used) || used < 0.0) {
        throw std::invalid_argument("Reserved cargo must be finite and non-negative");
    }
    return std::max(0.0, route.capacity - used);
}

}
