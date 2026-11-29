#include "MissionCoordinator.h"

#include <cassert>
#include <iostream>

using namespace chronos;

Galaxy coordinatorGalaxy(
    double stock,
    double routeCapacity = 100
) {
    Galaxy galaxy;

    Planet source{1, "Earth"};
    source.resources["food"] = stock;
    source.storageCapacity["food"] = 200;

    Planet destination{2, "Mars"};
    destination.resources["food"] = 0;
    destination.storageCapacity["food"] = 200;

    galaxy.addPlanet(source);
    galaxy.addPlanet(destination);

    galaxy.addRoute({
        1, 2, 1, 1, 1, 0, routeCapacity, 1
    });

    return galaxy;
}

Spacecraft coordinatorShip(int id) {
    Spacecraft ship;
    ship.id = id;
    ship.name = "Explorer";
    ship.currentLocation = 1;
    ship.cargoCapacity = 10;
    ship.fuelCapacity = 20;
    ship.currentFuel = 20;
    ship.availabilityTime = 2;

    return ship;
}

Mission coordinatorMission(int id) {
    Mission mission;
    mission.id = id;
    mission.origin = 1;
    mission.destination = 2;
    mission.cargoType = "food";
    mission.cargoAmount = 10;
    mission.deadline = 20;

    return mission;
}

void admitFirst(
    Galaxy& galaxy,
    FlightSimulator& flights
) {
    auto plan = MissionScheduler::plan(
        galaxy,
        {flights.getShip(1)},
        {flights.getMission(1)},
        0
    );

    assert(plan.assignments.size() == 1);

    flights.acceptPlan(plan);
}

void testExistingStockReservationIsRespected() {
    auto galaxy = coordinatorGalaxy(10);

    FlightSimulator flights(
        galaxy,
        {
            coordinatorShip(1),
            coordinatorShip(2)
        },
        {
            coordinatorMission(1),
            coordinatorMission(2)
        }
    );

    admitFirst(galaxy, flights);

    MissionCoordinator coordinator(flights);

    auto report = coordinator.dispatchPending();

    assert(report.pendingBefore == 1);
    assert(report.freeShipsBefore == 1);
    assert(report.assigned == 0);
    assert(report.pendingAfter == 1);

    assert(
        galaxy.getPlanet(1).resources.at("food") == 10
    );

    assert(
        flights.stockReservations().at({1, "food"})
        == 10
    );

    assert(
        flights.getMission(2).status
        == MissionStatus::Pending
    );

    std::cout
        << "[PASS] Existing stock reservation respected\n";
}

void testRemainingStockIsAssignedOnce() {
    auto galaxy = coordinatorGalaxy(20);

    FlightSimulator flights(
        galaxy,
        {
            coordinatorShip(1),
            coordinatorShip(2)
        },
        {
            coordinatorMission(1),
            coordinatorMission(2)
        }
    );

    admitFirst(galaxy, flights);

    MissionCoordinator coordinator(flights);

    assert(
        coordinator.dispatchPending().assigned == 1
    );

    // Calling it again must not duplicate assignments.
    assert(
        coordinator.dispatchPending().assigned == 0
    );

    assert(
        galaxy.getPlanet(1).resources.at("food") == 20
    );

    assert(
        flights.stockReservations().at({1, "food"})
        == 20
    );

    flights.advanceTo(3);

    assert(flights.statistics().completedMissions == 2);
    assert(flights.statistics().resourcesLoaded == 20);

    assert(
        galaxy.getPlanet(1).resources.at("food") == 0
    );

    assert(
        galaxy.getPlanet(2).resources.at("food") == 20
    );

    std::cout
        << "[PASS] Remaining stock assigned once\n";
}

void testExistingRouteReservationIsRespected() {
    auto galaxy = coordinatorGalaxy(100, 10);

    FlightSimulator flights(
        galaxy,
        {
            coordinatorShip(1),
            coordinatorShip(2)
        },
        {
            coordinatorMission(1),
            coordinatorMission(2)
        }
    );

    admitFirst(galaxy, flights);

    MissionCoordinator coordinator(flights);

    assert(
        coordinator.dispatchPending().assigned == 0
    );

    assert(
        flights.routeReservations().at({1, 2}) == 10
    );

    assert(
        flights.getMission(2).status
        == MissionStatus::Pending
    );

    std::cout
        << "[PASS] Existing route reservation respected\n";
}

void testNewMissionCanBeDispatched() {
    auto galaxy = coordinatorGalaxy(10);

    FlightSimulator flights(
        galaxy,
        {coordinatorShip(1)},
        {}
    );

    MissionCoordinator coordinator(flights);

    assert(
        coordinator.dispatchPending().assigned == 0
    );

    flights.addMission(coordinatorMission(1));

    auto report = coordinator.dispatchPending();

    assert(report.assigned == 1);
    assert(report.pendingAfter == 0);

    assert(
        flights.getMission(1).status
        == MissionStatus::Assigned
    );

    flights.advanceTo(3);

    assert(
        flights.getMission(1).status
        == MissionStatus::Completed
    );

    std::cout << "[PASS] New mission dispatched\n";
}

int main() {
    testExistingStockReservationIsRespected();
    testRemainingStockIsAssignedOnce();
    testExistingRouteReservationIsRespected();
    testNewMissionCanBeDispatched();

    std::cout << "All mission coordinator tests passed!\n";

    return 0;
}