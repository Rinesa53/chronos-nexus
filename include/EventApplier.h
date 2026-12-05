#pragma once

#include "DynamicEvent.h"
#include "FlightSimulator.h"
#include <stdexcept>

namespace chronos {

class EventApplier {
    Galaxy& galaxy;
    FlightSimulator& flights;

    static EventEffects routeEffect(const std::string& kind, int from, int to,
                                    bool structural = false) {
        EventEffects effects;
        effects.kind = kind;
        effects.routes.push_back({from, to});
        effects.graphStructureChanged = structural;
        return effects;
    }

    EventEffects handle(const RouteAvailabilityEvent& event) {
        Route route = FlightPlanValidator::edge(galaxy, event.from, event.to);
        const bool reopened = !route.available && event.available;
        route.available = event.available;
        galaxy.replaceRoute(route);
        auto effects = routeEffect(event.available ? "route_opened" : "route_blocked",
            event.from, event.to);
        effects.mayImproveAlternatives = reopened;
        return effects;
    }
    EventEffects handle(const WormholeCollapseEvent& event) {
        Route route = FlightPlanValidator::edge(galaxy, event.from, event.to);
        if (!route.wormhole)
            throw std::invalid_argument("Collapse event requires a wormhole route");
        route.available = false;
        galaxy.replaceRoute(route);
        return routeEffect("wormhole_collapsed", event.from, event.to);
    }
    EventEffects handle(const RouteUpdateEvent& event) {
        const Route previous = FlightPlanValidator::edge(galaxy, event.route.from, event.route.to);
        const Route& updated = event.route;
        galaxy.replaceRoute(updated);
        auto effects = routeEffect("route_updated", updated.from, updated.to);
        effects.mayImproveAlternatives = updated.available && (
            !previous.available || updated.distance < previous.distance ||
            updated.fuelCost < previous.fuelCost || updated.risk < previous.risk ||
            updated.capacity > previous.capacity || updated.reliability > previous.reliability ||
            updated.travelTime < previous.travelTime ||
            UncertaintyModel::bounds(updated).second < UncertaintyModel::bounds(previous).second
        );
        return effects;
    }
    EventEffects handle(const NewRouteEvent& event) {
        galaxy.addRoute(event.route);
        return routeEffect("route_added", event.route.from, event.route.to, true);
    }

    EventEffects handle(const ShipBreakdownEvent& event) {
        EventEffects effects;
        effects.kind = "ship_broken";
        effects.spacecraftIds.push_back(event.spacecraftId);
        effects.missionIds = flights.disableShip(event.spacecraftId, false);
        return effects;
    }
    EventEffects handle(const ShipDestroyedEvent& event) {
        EventEffects effects;
        effects.kind = "ship_destroyed";
        effects.spacecraftIds.push_back(event.spacecraftId);
        effects.missionIds = flights.disableShip(event.spacecraftId, true);
        return effects;
    }
    EventEffects handle(const ShipRepairedEvent& event) {
        EventEffects effects;
        effects.kind = "ship_repaired";
        effects.spacecraftIds.push_back(event.spacecraftId);
        flights.repairShip(event.spacecraftId);
        return effects;
    }
    EventEffects handle(const NewMissionEvent& event) {
        event.mission.validate(galaxy);
        if (event.mission.status != MissionStatus::Pending
            || event.mission.deadline < flights.currentTime())
            throw std::invalid_argument("Invalid new mission status or deadline");
        EventEffects effects;
        effects.kind = "mission_added";
        effects.missionIds.push_back(event.mission.id);
        effects.planetIds.push_back(event.mission.origin);
        if (event.mission.destination != event.mission.origin)
            effects.planetIds.push_back(event.mission.destination);
        flights.addMission(event.mission);
        return effects;
    }
    EventEffects handle(const ResourceStockChangeEvent& event) {
        if (event.resource.empty() || !std::isfinite(event.amountChange))
            throw std::invalid_argument("Invalid resource stock change");
        Planet next = galaxy.getPlanet(event.planetId);
        Galaxy::validatePlanetState(next);
        double value = next.resources[event.resource] + event.amountChange;
        if (!std::isfinite(value)) throw std::overflow_error("Resource stock overflow");
        next.resources[event.resource] = value;
        EventEffects effects;
        effects.kind = "resource_stock_changed";
        effects.planetIds.push_back(event.planetId);
        galaxy.replacePlanetState(std::move(next));
        return effects;
    }
    EventEffects handle(const ResourceRateChangeEvent& event) {
        if (event.resource.empty() || !std::isfinite(event.productionPerDay)
            || !std::isfinite(event.consumptionPerDay) || event.productionPerDay < 0 || event.consumptionPerDay < 0)
            throw std::invalid_argument("Invalid resource rates");
        Planet next = galaxy.getPlanet(event.planetId);
        Galaxy::validatePlanetState(next);
        next.production[event.resource] = event.productionPerDay;
        next.consumption[event.resource] = event.consumptionPerDay;
        EventEffects effects;
        effects.kind = "resource_rates_changed";
        effects.planetIds.push_back(event.planetId);
        galaxy.replacePlanetState(std::move(next));
        return effects;
    }
    EventEffects handle(const PlanetUpdateEvent& event) {
        if (!galaxy.hasPlanet(event.planet.id)) throw std::invalid_argument("Unknown replacement planet");
        Galaxy::validatePlanetState(event.planet);
        EventEffects effects;
        effects.kind = "planet_updated";
        effects.planetIds.push_back(event.planet.id);
        galaxy.replacePlanetState(event.planet);
        return effects;
    }
    EventEffects handle(const NewPlanetEvent& event) {
        if (galaxy.hasPlanet(event.planet.id)) throw std::invalid_argument("Duplicate planet");
        Galaxy::validatePlanetState(event.planet);
        EventEffects effects;
        effects.kind = "planet_added";
        effects.planetIds.push_back(event.planet.id);
        effects.graphStructureChanged = true;
        galaxy.addPlanet(event.planet);
        return effects;
    }
public:
    explicit EventApplier(FlightSimulator& simulator)
        : galaxy(simulator.getGalaxy()), flights(simulator) {}

    EventEffects apply(const DynamicEventPayload& payload) {
        return std::visit([&](const auto& event) { return handle(event); }, payload);
    }
};

}
