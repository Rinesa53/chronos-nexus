#include "DynamicEventSimulator.h"

#include <cassert>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <utility>

using namespace chronos;

Galaxy makeEventGalaxy() {
    Galaxy galaxy;

    galaxy.addPlanet({1, "Earth"});
    galaxy.addPlanet({2, "Mars"});
    galaxy.addPlanet({3, "Europa"});

    Route route{};
    route.from = 1;
    route.to = 2;
    route.distance = 10.0;
    route.travelTime = 2.0;
    route.fuelCost = 3.0;
    route.risk = 0.1;
    route.capacity = 100.0;
    route.reliability = 0.99;
    route.available = true;

    galaxy.addRoute(route);

    route.from = 2;
    route.to = 3;
    route.wormhole = true;

    galaxy.addRoute(route);

    return galaxy;
}

Route readRoute(const Galaxy& galaxy, int from, int to) {
    for (const Route& route : galaxy.getNeighbors(from)) {
        if (route.to == to) {
            return route;
        }
    }

    throw std::out_of_range("Test route not found");
}

template <typename Payload>
DynamicEvent makeEvent(int id, double time, Payload payload) {
    DynamicEvent event;
    event.id = id;
    event.time = time;
    event.payload = std::move(payload);
    return event;
}

void testBlockAndReopen() {
    Galaxy galaxy = makeEventGalaxy();

    FlightSimulator flights(galaxy, {}, {});
    ConstructionSimulator construction(flights, 0);
    DynamicEventSimulator simulator(construction);

    simulator.schedule(makeEvent(
        1, 2.0,
        RouteAvailabilityEvent{1, 2, false}
    ));

    simulator.schedule(makeEvent(
        2, 4.0,
        RouteAvailabilityEvent{1, 2, true}
    ));

    simulator.advanceTo(1.0);
    assert(readRoute(galaxy, 1, 2).available);

    simulator.advanceTo(2.0);
    assert(!readRoute(galaxy, 1, 2).available);

    simulator.advanceTo(4.0);
    assert(readRoute(galaxy, 1, 2).available);

    assert(simulator.statistics().applied == 2);
    assert(simulator.statistics().failed == 0);

    std::cout << "[PASS] Block and reopen\n";
}

void testWormholeCollapse() {
    Galaxy galaxy = makeEventGalaxy();

    FlightSimulator flights(galaxy, {}, {});
    ConstructionSimulator construction(flights, 0);
    DynamicEventSimulator simulator(construction);

    simulator.schedule(makeEvent(
        1, 1.0,
        WormholeCollapseEvent{2, 3}
    ));

    // An ordinary route cannot receive a wormhole collapse.
    simulator.schedule(makeEvent(
        2, 2.0,
        WormholeCollapseEvent{1, 2}
    ));

    simulator.advanceTo(2.0);

    assert(!readRoute(galaxy, 2, 3).available);
    assert(readRoute(galaxy, 1, 2).available);

    assert(simulator.statistics().applied == 1);
    assert(simulator.statistics().failed == 1);
    assert(!simulator.history().at(1).error.empty());

    std::cout << "[PASS] Wormhole collapse validation\n";
}

void testRouteUpdateAndAddition() {
    Galaxy galaxy = makeEventGalaxy();

    FlightSimulator flights(galaxy, {}, {});
    ConstructionSimulator construction(flights, 0);
    DynamicEventSimulator simulator(construction);

    Route updated = readRoute(galaxy, 1, 2);
    updated.travelTime = 5.0;
    updated.capacity = 40.0;

    simulator.schedule(makeEvent(
        1, 1.0,
        RouteUpdateEvent{updated}
    ));

    Route added = updated;
    added.from = 3;
    added.to = 1;

    simulator.schedule(makeEvent(
        2, 2.0,
        NewRouteEvent{added}
    ));

    simulator.advanceTo(2.0);

    assert(readRoute(galaxy, 1, 2).travelTime == 5.0);
    assert(readRoute(galaxy, 1, 2).capacity == 40.0);
    assert(readRoute(galaxy, 3, 1).available);
    assert(galaxy.getRouteCount() == 3);

    assert(
        simulator.history().at(1)
            .effects.graphStructureChanged
    );

    std::cout << "[PASS] Route update and addition\n";
}

void testInvalidUpdatePreservesRoute() {
    Galaxy galaxy = makeEventGalaxy();

    FlightSimulator flights(galaxy, {}, {});
    ConstructionSimulator construction(flights, 0);
    DynamicEventSimulator simulator(construction);

    Route invalid = readRoute(galaxy, 1, 2);
    invalid.capacity = -1.0;

    simulator.schedule(makeEvent(
        1, 1.0,
        RouteUpdateEvent{invalid}
    ));

    simulator.advanceTo(1.0);

    assert(readRoute(galaxy, 1, 2).capacity == 100.0);
    assert(galaxy.getRouteCount() == 2);
    assert(simulator.statistics().failed == 1);
    assert(!simulator.history().at(0).applied);

    std::cout << "[PASS] Invalid update preserves route\n";
}

void testSameTimeInsertionOrder() {
    Galaxy galaxy = makeEventGalaxy();

    FlightSimulator flights(galaxy, {}, {});
    ConstructionSimulator construction(flights, 0);
    DynamicEventSimulator simulator(construction);

    // IDs do not determine execution order.
    simulator.schedule(makeEvent(
        20, 1.0,
        RouteAvailabilityEvent{1, 2, false}
    ));

    simulator.schedule(makeEvent(
        10, 1.0,
        RouteAvailabilityEvent{1, 2, true}
    ));

    simulator.advanceTo(1.0);

    assert(readRoute(galaxy, 1, 2).available);
    assert(simulator.history().at(0).id == 20);
    assert(simulator.history().at(1).id == 10);

    std::cout << "[PASS] Same-time insertion order\n";
}

void testDuplicateIdRejected() {
    Galaxy galaxy = makeEventGalaxy();

    FlightSimulator flights(galaxy, {}, {});
    ConstructionSimulator construction(flights, 0);
    DynamicEventSimulator simulator(construction);

    simulator.schedule(makeEvent(
        1, 1.0,
        RouteAvailabilityEvent{1, 2, false}
    ));

    simulator.schedule(makeEvent(
        2, 2.0,
        RouteAvailabilityEvent{1, 2, true}
    ));

    bool rejected = false;

    try {
        simulator.schedule(makeEvent(
            2, 3.0,
            RouteAvailabilityEvent{1, 2, false}
        ));
    } catch (const std::invalid_argument&) {
        rejected = true;
    }

    assert(rejected);
    assert(simulator.statistics().scheduled == 2);

    std::cout << "[PASS] Duplicate ID rejected\n";
}

void testInvalidTimeRejected() {
    Galaxy galaxy = makeEventGalaxy();

    FlightSimulator flights(galaxy, {}, {});
    ConstructionSimulator construction(flights, 0);
    DynamicEventSimulator simulator(construction);

    simulator.advanceTo(2.0);

    bool pastRejected = false;

    try {
        simulator.schedule(makeEvent(
            1, 1.0,
            RouteAvailabilityEvent{1, 2, false}
        ));
    } catch (const std::invalid_argument&) {
        pastRejected = true;
    }

    bool nanRejected = false;

    try {
        simulator.schedule(makeEvent(
            2,
            std::numeric_limits<double>::quiet_NaN(),
            RouteAvailabilityEvent{1, 2, false}
        ));
    } catch (const std::invalid_argument&) {
        nanRejected = true;
    }

    assert(pastRejected);
    assert(nanRejected);
    assert(simulator.statistics().scheduled == 0);

    std::cout << "[PASS] Invalid event times rejected\n";
}

void testDynamicFlightClosures() {
    for (bool blockNext : {true, false}) {
        Galaxy galaxy;

        for (int id = 1; id <= 3; ++id) {
            Planet planet{
                id,
                "P" + std::to_string(id)
            };

            planet.resources["food"] =
                id == 1 ? 100.0 : 0.0;

            planet.storageCapacity["food"] = 200.0;

            galaxy.addPlanet(planet);
        }

        galaxy.addRoute({
            1, 2,
            10.0, 2.0, 3.0, 0.0,
            100.0, 1.0
        });

        galaxy.addRoute({
            2, 3,
            10.0, 2.0, 3.0, 0.0,
            100.0, 1.0
        });

        Spacecraft ship;
        ship.id = 1;
        ship.name = "Explorer";
        ship.currentLocation = 1;
        ship.cargoCapacity = 20.0;
        ship.fuelCapacity = 20.0;
        ship.currentFuel = 20.0;

        Mission mission;
        mission.id = 1;
        mission.origin = 1;
        mission.destination = 3;
        mission.cargoType = "food";
        mission.cargoAmount = 10.0;
        mission.deadline = 10.0;

        FlightSimulator flights(
            galaxy,
            {ship},
            {mission}
        );

        ConstructionSimulator construction(flights, 0);
        DynamicEventSimulator simulator(construction);

        auto plan = MissionScheduler::plan(
            galaxy,
            flights.freeShips(),
            flights.pendingMissions(),
            0.0
        );

        assert(plan.assignments.size() == 1);

        flights.acceptPlan(plan);

        DynamicEvent event;
        event.id = 1;
        event.time = 1.0;

        event.payload = RouteAvailabilityEvent{
            blockNext ? 2 : 1,
            blockNext ? 3 : 2,
            false
        };

        simulator.schedule(event);
        simulator.advanceTo(4.0);

        assert(simulator.statistics().applied == 1);
        assert(flights.routeReservations().empty());
        assert(flights.stockReservations().empty());
        assert(!flights.isBusy(1));
        assert(flights.cargoOnboard() == 0.0);

        if (blockNext) {
            // Route 2 -> 3 closes before the ship enters it.
            assert(
                flights.getMission(1).status
                == MissionStatus::Failed
            );

            assert(
                flights.getShip(1).currentLocation == 2
            );

            assert(
                flights.getShip(1).currentFuel == 17.0
            );

            assert(
                galaxy.getPlanet(2).resources.at("food")
                == 10.0
            );

            assert(
                galaxy.getPlanet(3).resources.at("food")
                == 0.0
            );
        } else {
            // Route 1 -> 2 closes after the ship entered it.
            assert(
                flights.getMission(1).status
                == MissionStatus::Completed
            );

            assert(
                flights.getShip(1).currentLocation == 3
            );

            assert(
                flights.getShip(1).currentFuel == 14.0
            );

            assert(
                galaxy.getPlanet(3).resources.at("food")
                == 10.0
            );
        }
    }

    std::cout
        << "[PASS] Dynamic closures during active flights\n";
}
int main() {
    testBlockAndReopen();
    testWormholeCollapse();
    testRouteUpdateAndAddition();
    testInvalidUpdatePreservesRoute();
    testSameTimeInsertionOrder();
    testDuplicateIdRejected();
    testInvalidTimeRejected();
    testDynamicFlightClosures();

    std::cout << "All dynamic event tests passed!\n";
    return 0;
}