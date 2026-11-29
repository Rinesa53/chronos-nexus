#include "DynamicEventSimulator.h"

#include <cassert>
#include <iostream>
#include <limits>
#include <utility>

using namespace chronos;

Galaxy makePlanetEventGalaxy() {
    Galaxy galaxy;

    Planet earth{1, "Earth"};
    earth.resources["food"] = 20.0;
    earth.storageCapacity["food"] = 100.0;
    earth.production["food"] = 2.0;

    Planet mars{2, "Mars"};
    mars.resources["food"] = 0.0;
    mars.storageCapacity["food"] = 100.0;

    galaxy.addPlanet(earth);
    galaxy.addPlanet(mars);

    return galaxy;
}

template <typename Payload>
DynamicEvent planetEvent(
    int id,
    double time,
    Payload payload
) {
    DynamicEvent event;
    event.id = id;
    event.time = time;
    event.payload = std::move(payload);
    return event;
}

void testStockAndRateChangesFollowClock() {
    Galaxy galaxy = makePlanetEventGalaxy();

    FlightSimulator flights(galaxy, {}, {});
    ConstructionSimulator construction(flights, 0);
    DynamicEventSimulator simulator(construction);

    simulator.schedule(planetEvent(
        1,
        1.0,
        ResourceStockChangeEvent{1, "food", -5.0}
    ));

    simulator.schedule(planetEvent(
        2,
        2.0,
        ResourceRateChangeEvent{1, "food", 0.0, 3.0}
    ));

    simulator.advanceTo(1.0);

    // Initial 20 + production 2 - event removal 5.
    assert(
        galaxy.getPlanet(1).resources.at("food") == 17.0
    );

    simulator.advanceTo(2.0);

    // One more time unit using the old production rate.
    assert(
        galaxy.getPlanet(1).resources.at("food") == 19.0
    );

    assert(
        galaxy.getPlanet(1).production.at("food") == 0.0
    );

    assert(
        galaxy.getPlanet(1).consumption.at("food") == 3.0
    );

    simulator.advanceTo(4.0);

    // Two time units using the new consumption rate.
    assert(
        galaxy.getPlanet(1).resources.at("food") == 13.0
    );

    assert(simulator.statistics().applied == 2);
    assert(simulator.statistics().failed == 0);

    std::cout << "[PASS] Stock and rate changes follow clock\n";
}

void testInvalidResourceEventsPreserveState() {
    Galaxy galaxy = makePlanetEventGalaxy();

    FlightSimulator flights(galaxy, {}, {});
    ConstructionSimulator construction(flights, 0);
    DynamicEventSimulator simulator(construction);

    // Would make the stock negative.
    simulator.schedule(planetEvent(
        1,
        0.0,
        ResourceStockChangeEvent{1, "food", -21.0}
    ));

    // Would exceed storage capacity.
    simulator.schedule(planetEvent(
        2,
        0.0,
        ResourceStockChangeEvent{1, "food", 81.0}
    ));

    // A negative production rate is invalid.
    simulator.schedule(planetEvent(
        3,
        0.0,
        ResourceRateChangeEvent{1, "food", -1.0, 0.0}
    ));

    // A nonfinite stock change is invalid.
    simulator.schedule(planetEvent(
        4,
        0.0,
        ResourceStockChangeEvent{
            1,
            "food",
            std::numeric_limits<double>::quiet_NaN()
        }
    ));

    simulator.advanceTo(0.0);

    assert(
        galaxy.getPlanet(1).resources.at("food") == 20.0
    );

    assert(
        galaxy.getPlanet(1).production.at("food") == 2.0
    );

    assert(simulator.statistics().applied == 0);
    assert(simulator.statistics().failed == 4);

    for (const auto& record : simulator.history()) {
        assert(!record.applied);
        assert(!record.error.empty());
    }

    std::cout << "[PASS] Invalid resource events preserve state\n";
}

void testPlanetUpdateValidation() {
    Galaxy galaxy = makePlanetEventGalaxy();

    FlightSimulator flights(galaxy, {}, {});
    ConstructionSimulator construction(flights, 0);
    DynamicEventSimulator simulator(construction);

    Planet updated = galaxy.getPlanet(1);
    updated.population = 500;
    updated.technologyLevel = 3;

    simulator.schedule(planetEvent(
        1,
        0.0,
        PlanetUpdateEvent{updated}
    ));

    simulator.advanceTo(0.0);

    assert(galaxy.getPlanet(1).population == 500);
    assert(galaxy.getPlanet(1).technologyLevel == 3);

    // Copying the original state preserved its resources.
    assert(
        galaxy.getPlanet(1).resources.at("food") == 20.0
    );

    Planet invalid = galaxy.getPlanet(1);
    invalid.resources["food"] = 101.0;

    simulator.schedule(planetEvent(
        2,
        0.0,
        PlanetUpdateEvent{invalid}
    ));

    simulator.advanceTo(0.0);

    assert(
        galaxy.getPlanet(1).resources.at("food") == 20.0
    );

    assert(galaxy.getPlanet(1).population == 500);
    assert(simulator.statistics().applied == 1);
    assert(simulator.statistics().failed == 1);

    std::cout << "[PASS] Planet updates are validated\n";
}

void testNewColonyAndRoute() {
    Galaxy galaxy = makePlanetEventGalaxy();

    FlightSimulator flights(galaxy, {}, {});
    ConstructionSimulator construction(flights, 0);
    DynamicEventSimulator simulator(construction);

    Planet colony{3, "Europa"};
    colony.resources["food"] = 10.0;
    colony.storageCapacity["food"] = 100.0;
    colony.production["food"] = 1.0;

    simulator.schedule(planetEvent(
        1,
        1.0,
        NewPlanetEvent{colony}
    ));

    Route route{};
    route.from = 2;
    route.to = 3;
    route.distance = 10.0;
    route.travelTime = 1.0;
    route.fuelCost = 2.0;
    route.capacity = 50.0;
    route.reliability = 1.0;

    // Same time, but registered after the colony.
    simulator.schedule(planetEvent(
        2,
        1.0,
        NewRouteEvent{route}
    ));

    simulator.advanceTo(1.0);

    assert(galaxy.hasPlanet(3));
    assert(galaxy.getPlanetCount() == 3);
    assert(galaxy.getRouteCount() == 1);
    assert(galaxy.getNeighbors(2).at(0).to == 3);

    assert(
        simulator.history().at(0)
            .effects.graphStructureChanged
    );

    simulator.advanceTo(3.0);

    // The new colony produces resources after its creation.
    assert(
        galaxy.getPlanet(3).resources.at("food") == 12.0
    );

    // An existing colony ID cannot be inserted again.
    simulator.schedule(planetEvent(
        3,
        3.0,
        NewPlanetEvent{colony}
    ));

    simulator.advanceTo(3.0);

    assert(galaxy.getPlanetCount() == 3);

    assert(
        galaxy.getPlanet(3).resources.at("food") == 12.0
    );

    assert(simulator.statistics().applied == 2);
    assert(simulator.statistics().failed == 1);

    std::cout << "[PASS] New colony, route and production\n";
}

void testNewMissionValidation() {
    Galaxy galaxy = makePlanetEventGalaxy();

    FlightSimulator flights(galaxy, {}, {});
    ConstructionSimulator construction(flights, 0);
    DynamicEventSimulator simulator(construction);

    Mission mission;
    mission.id = 10;
    mission.origin = 1;
    mission.destination = 2;
    mission.cargoType = "food";
    mission.cargoAmount = 5.0;
    mission.deadline = 10.0;

    simulator.schedule(planetEvent(
        1,
        1.0,
        NewMissionEvent{mission}
    ));

    simulator.advanceTo(1.0);

    assert(flights.pendingMissions().size() == 1);

    assert(
        flights.getMission(10).status
        == MissionStatus::Pending
    );

    // Event ID is new, but the mission ID already exists.
    simulator.schedule(planetEvent(
        2,
        1.0,
        NewMissionEvent{mission}
    ));

    Mission expired = mission;
    expired.id = 11;
    expired.deadline = 0.5;

    simulator.schedule(planetEvent(
        3,
        1.0,
        NewMissionEvent{expired}
    ));

    Mission assigned = mission;
    assigned.id = 12;
    assigned.status = MissionStatus::Assigned;

    simulator.schedule(planetEvent(
        4,
        1.0,
        NewMissionEvent{assigned}
    ));

    simulator.advanceTo(1.0);

    assert(flights.pendingMissions().size() == 1);
    assert(simulator.statistics().applied == 1);
    assert(simulator.statistics().failed == 3);

    std::cout << "[PASS] New mission validation\n";
}

int main() {
    testStockAndRateChangesFollowClock();
    testInvalidResourceEventsPreserveState();
    testPlanetUpdateValidation();
    testNewColonyAndRoute();
    testNewMissionValidation();

    std::cout << "All planet event tests passed!\n";
    return 0;
}