#pragma once

#include "DynamicEvent.h"
#include "FlightSimulator.h"

#include <stdexcept>
#include <string>

namespace chronos {

class EventApplier {
private:
    Galaxy& galaxy;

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

        EventEffects handle(const ResourceStockChangeEvent&) {
        throw std::invalid_argument(
            "Resource stock events are not implemented yet"
        );
    }

    EventEffects handle(const ResourceRateChangeEvent&) {
        throw std::invalid_argument(
            "Resource rate events are not implemented yet"
        );
    }

    EventEffects handle(const PlanetUpdateEvent&) {
        throw std::invalid_argument(
            "Planet update events are not implemented yet"
        );
    }

    EventEffects handle(const NewPlanetEvent&) {
        throw std::invalid_argument(
            "New planet events are not implemented yet"
        );
    }

    EventEffects handle(const NewMissionEvent&) {
        throw std::invalid_argument(
            "New mission events are not implemented yet"
        );
    }
    
public:
    explicit EventApplier(FlightSimulator& flights)
        : galaxy(flights.getGalaxy()) {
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