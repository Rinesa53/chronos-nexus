#pragma once

#include "Route.h"

#include <cstddef>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace chronos {

// Block or reopen an existing directed route.
struct RouteAvailabilityEvent {
    int from = 0;
    int to = 0;
    bool available = false;
};

// Collapse an existing route marked as a wormhole.
struct WormholeCollapseEvent {
    int from = 0;
    int to = 0;
};

// Replace the parameters of an existing directed route.
struct RouteUpdateEvent {
    Route route{};
};

// Add a new directed route.
struct NewRouteEvent {
    Route route{};
};

using DynamicEventPayload = std::variant<
    RouteAvailabilityEvent,
    WormholeCollapseEvent,
    RouteUpdateEvent,
    NewRouteEvent
>;

struct DynamicEvent {
    int id = 0;
    double time = 0.0;
    std::string label;

    DynamicEventPayload payload = RouteAvailabilityEvent{};
};

// Describe which entities were affected by an applied event.
struct EventEffects {
    std::string kind;

    std::vector<int> planetIds;
    std::vector<std::pair<int, int>> routes;
    std::vector<int> missionIds;
    std::vector<int> spacecraftIds;

    bool graphStructureChanged = false;
};

// Store the outcome of an attempted event application.
struct DynamicEventRecord {
    int id = 0;
    double time = 0.0;
    std::string label;

    bool applied = false;
    EventEffects effects;
    std::string error;
};

struct DynamicEventStatistics {
    std::size_t scheduled = 0;
    std::size_t applied = 0;
    std::size_t failed = 0;
};

}