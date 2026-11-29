#pragma once

#include <cmath>
#include "DynamicEvent.h"
#include "FlightSimulator.h"

#include <stdexcept>
#include <string>

namespace chronos {

class EventApplier {
private:
    Galaxy& galaxy;
    FlightSimulator& flights;

    static EventEffects routeEffects(
        const std::string& kind,
        int from,
        int to,
        bool structureChanged = false
    ) {
        EventEffects effects;

        effects.kind = kind;
        effects.routes.emplace_back(from, to);
        effects.graphStructureChanged = structureChanged;

        return effects;
    }

    EventEffects handle(const RouteAvailabilityEvent& event) {
        Route route = FlightPlanValidator::edge(
            galaxy,
            event.from,
            event.to
        );

        route.available = event.available;
        galaxy.replaceRoute(route);

        return routeEffects(
            event.available ? "route_opened" : "route_blocked",
            event.from,
            event.to
        );
    }

    EventEffects handle(const WormholeCollapseEvent& event) {
        Route route = FlightPlanValidator::edge(
            galaxy,
            event.from,
            event.to
        );

        if (!route.wormhole) {
            throw std::invalid_argument(
                "The selected route is not a wormhole"
            );
        }

        route.available = false;
        galaxy.replaceRoute(route);

        return routeEffects(
            "wormhole_collapsed",
            event.from,
            event.to
        );
    }

    EventEffects handle(const RouteUpdateEvent& event) {
        galaxy.replaceRoute(event.route);

        return routeEffects(
            "route_updated",
            event.route.from,
            event.route.to
        );
    }

    EventEffects handle(const NewRouteEvent& event) {
        galaxy.addRoute(event.route);

        return routeEffects(
            "route_added",
            event.route.from,
            event.route.to,
            true
        );
    }

          EventEffects handle(const ResourceStockChangeEvent& event) {
        if (event.resource.empty()) {
            throw std::invalid_argument(
                "Resource name must not be empty"
            );
        }

        if (!std::isfinite(event.amountChange)) {
            throw std::invalid_argument(
                "Resource stock change must be finite"
            );
        }

        // Work on a copy until all checks succeed.
        Planet updated = galaxy.getPlanet(event.planetId);

        Galaxy::validatePlanetState(updated);

        const auto stockIt = updated.resources.find(
            event.resource
        );

        const double currentStock =
            stockIt == updated.resources.end()
                ? 0.0
                : stockIt->second;

        const double newStock =
            currentStock + event.amountChange;

        if (!std::isfinite(newStock)) {
            throw std::overflow_error(
                "Resource stock overflow"
            );
        }

        if (newStock < 0.0) {
            throw std::invalid_argument(
                "Resource stock cannot become negative"
            );
        }

        const auto capacityIt = updated.storageCapacity.find(
            event.resource
        );

        const double capacity =
            capacityIt == updated.storageCapacity.end()
                ? 0.0
                : capacityIt->second;

        if (newStock > capacity) {
            throw std::invalid_argument(
                "Resource stock exceeds storage capacity"
            );
        }

        updated.resources[event.resource] = newStock;

        EventEffects effects;
        effects.kind = "resource_stock_changed";
        effects.planetIds.push_back(event.planetId);

        galaxy.replacePlanetState(std::move(updated));

        return effects;
    }
       EventEffects handle(const ResourceRateChangeEvent& event) {
        if (event.resource.empty()) {
            throw std::invalid_argument(
                "Resource name must not be empty"
            );
        }

        if (
            !std::isfinite(event.productionPerDay)
            || !std::isfinite(event.consumptionPerDay)
            || event.productionPerDay < 0.0
            || event.consumptionPerDay < 0.0
        ) {
            throw std::invalid_argument(
                "Resource rates must be finite and nonnegative"
            );
        }

        // Work on a copy until all checks succeed.
        Planet updated = galaxy.getPlanet(event.planetId);

        Galaxy::validatePlanetState(updated);

        updated.production[event.resource] =
            event.productionPerDay;

        updated.consumption[event.resource] =
            event.consumptionPerDay;

        EventEffects effects;
        effects.kind = "resource_rates_changed";
        effects.planetIds.push_back(event.planetId);

        galaxy.replacePlanetState(std::move(updated));

        return effects;
    }

       EventEffects handle(const PlanetUpdateEvent& event) {
        if (!galaxy.hasPlanet(event.planet.id)) {
            throw std::invalid_argument(
                "Cannot update an unknown planet"
            );
        }

        Galaxy::validatePlanetState(event.planet);

        EventEffects effects;
        effects.kind = "planet_updated";
        effects.planetIds.push_back(event.planet.id);

        galaxy.replacePlanetState(event.planet);

        return effects;
    }

       EventEffects handle(const NewPlanetEvent& event) {
        if (galaxy.hasPlanet(event.planet.id)) {
            throw std::invalid_argument(
                "Cannot add a planet with an existing ID"
            );
        }

        Galaxy::validatePlanetState(event.planet);

        EventEffects effects;
        effects.kind = "planet_added";
        effects.planetIds.push_back(event.planet.id);
        effects.graphStructureChanged = true;

        galaxy.addPlanet(event.planet);

        return effects;
    }
       EventEffects handle(const NewMissionEvent& event) {
        event.mission.validate(galaxy);

        if (event.mission.status != MissionStatus::Pending) {
            throw std::invalid_argument(
                "A new mission must have Pending status"
            );
        }

        if (event.mission.deadline < flights.currentTime()) {
            throw std::invalid_argument(
                "A new mission cannot have a deadline in the past"
            );
        }

        EventEffects effects;
        effects.kind = "mission_added";
        effects.missionIds.push_back(event.mission.id);

        effects.planetIds.push_back(
            event.mission.origin
        );

        if (
            event.mission.destination
            != event.mission.origin
        ) {
            effects.planetIds.push_back(
                event.mission.destination
            );
        }

        flights.addMission(event.mission);

        return effects;
    }
        EventEffects handle(const ShipBreakdownEvent& event) {
        EventEffects effects;
        effects.kind = "ship_broken";

        effects.spacecraftIds.push_back(
            event.spacecraftId
        );

        effects.missionIds = flights.disableShip(
            event.spacecraftId,
            false
        );

        return effects;
    }

    EventEffects handle(const ShipDestroyedEvent& event) {
        EventEffects effects;
        effects.kind = "ship_destroyed";

        effects.spacecraftIds.push_back(
            event.spacecraftId
        );

        effects.missionIds = flights.disableShip(
            event.spacecraftId,
            true
        );

        return effects;
    }

    EventEffects handle(const ShipRepairedEvent& event) {
        EventEffects effects;
        effects.kind = "ship_repaired";

        effects.spacecraftIds.push_back(
            event.spacecraftId
        );

        flights.repairShip(event.spacecraftId);

        return effects;
    }
public:
        explicit EventApplier(FlightSimulator& simulator)
        : galaxy(simulator.getGalaxy()),
          flights(simulator) {
    }

    EventEffects apply(const DynamicEventPayload& payload) {
        return std::visit(
            [this](const auto& event) {
                return handle(event);
            },
            payload
        );
    }
};

}