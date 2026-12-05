#pragma once

#include "Route.h"
#include "Mission.h"
#include "Planet.h"
#include <cstddef>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace chronos {

struct RouteAvailabilityEvent {
    int from = 0;
    int to = 0;
    bool available = false;
};

struct WormholeCollapseEvent {
    int from = 0;
    int to = 0;
};

struct RouteUpdateEvent { Route route{}; };
struct NewRouteEvent { Route route{}; };

struct ResourceStockChangeEvent { int planetId = 0; std::string resource; double amountChange = 0; };
struct ResourceRateChangeEvent { int planetId = 0; std::string resource; double productionPerDay = 0; double consumptionPerDay = 0; };
struct PlanetUpdateEvent { Planet planet{}; };
struct NewPlanetEvent { Planet planet{}; };
struct NewMissionEvent { Mission mission{}; };

struct ShipBreakdownEvent { int spacecraftId = 0; };
struct ShipDestroyedEvent { int spacecraftId = 0; };
struct ShipRepairedEvent { int spacecraftId = 0; };

using DynamicEventPayload = std::variant<
    RouteAvailabilityEvent, WormholeCollapseEvent,
    RouteUpdateEvent, NewRouteEvent,
    ShipBreakdownEvent, ShipDestroyedEvent, ShipRepairedEvent, NewMissionEvent,
    ResourceStockChangeEvent, ResourceRateChangeEvent, PlanetUpdateEvent, NewPlanetEvent
>;

struct DynamicEvent {
    int id = 0;
    double time = 0;
    std::string label;
    DynamicEventPayload payload = RouteAvailabilityEvent{};
    double severity = 1;
};

struct EventEffects {
    std::string kind;
    std::vector<int> planetIds;
    std::vector<std::pair<int, int>> routes;
    std::vector<int> missionIds;
    std::vector<int> spacecraftIds;
    bool graphStructureChanged = false;
    bool mayImproveAlternatives = false;
};

struct DynamicEventRecord {
    int id = 0;
    double time = 0;
    std::string label;
    bool applied = false;
    EventEffects effects;
    std::string error;
    double severity = 1;
};

struct DynamicEventStatistics {
    std::size_t scheduled = 0;
    std::size_t applied = 0;
    std::size_t failed = 0;
};

}
