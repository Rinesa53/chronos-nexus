#include "FlightSimulator.h"

#include <cassert>
#include <iostream>

using namespace chronos;

Galaxy trackingGalaxy() {
    Galaxy galaxy;

    Planet source{1, "Earth"};
    source.resources["food"] = 100;
    source.storageCapacity["food"] = 200;

    Planet destination{2, "Mars"};
    destination.resources["food"] = 0;
    destination.storageCapacity["food"] = 200;

    galaxy.addPlanet(source);
    galaxy.addPlanet(destination);

    galaxy.addRoute({
        1, 2, 10, 2, 3, 0, 100, 1
    });

    return galaxy;
}

Spacecraft trackingShip() {
    Spacecraft ship;
    ship.id = 1;
    ship.name = "Explorer";
    ship.currentLocation = 1;
    ship.cargoCapacity = 20;
    ship.fuelCapacity = 20;
    ship.currentFuel = 20;

    return ship;
}

Mission trackingMission() {
    Mission mission;
    mission.id = 10;
    mission.origin = 1;
    mission.destination = 2;
    mission.cargoType = "food";
    mission.cargoAmount = 10;
    mission.deadline = 10;

    return mission;
}

ScheduleResult trackingPlan(
    const Galaxy& galaxy,
    const FlightSimulator& flights
) {
    auto plan = MissionScheduler::plan(
        galaxy,
        flights.freeShips(),
        flights.pendingMissions(),
        flights.currentTime()
    );

    assert(plan.assignments.size() == 1);

    return plan;
}

void testAdmissionAndCompletionTracking() {
    auto galaxy = trackingGalaxy();

    FlightSimulator flights(
        galaxy,
        {trackingShip()},
        {trackingMission()}
    );

    assert(flights.planDependencies().size() == 0);

    flights.acceptPlan(trackingPlan(galaxy, flights));

    EventEffects effects;
    effects.kind = "route_blocked";
    effects.routes.push_back({1, 2});

    assert(
        flights.planDependencies().affected(effects)
        == std::set<int>{10}
    );

    flights.advanceTo(2);

    assert(
        flights.getMission(10).status
        == MissionStatus::Completed
    );

    assert(flights.planDependencies().size() == 0);

    assert(
        flights.planDependencies()
            .affected(effects).empty()
    );

    std::cout
        << "[PASS] Admission and completion tracking\n";
}

void testFailureRemovesTracking() {
    auto galaxy = trackingGalaxy();

    FlightSimulator flights(
        galaxy,
        {trackingShip()},
        {trackingMission()}
    );

    flights.acceptPlan(trackingPlan(galaxy, flights));

    galaxy.setRouteAvailability(1, 2, false);

    flights.advanceTo(0);

    assert(
        flights.getMission(10).status
        == MissionStatus::Failed
    );

    assert(flights.planDependencies().size() == 0);
    assert(flights.routeReservations().empty());
    assert(flights.stockReservations().empty());

    std::cout << "[PASS] Failure removes tracking\n";
}

void testDestructionRemovesTracking() {
    auto galaxy = trackingGalaxy();

    FlightSimulator flights(
        galaxy,
        {trackingShip()},
        {trackingMission()}
    );

    flights.acceptPlan(trackingPlan(galaxy, flights));

    flights.advanceTo(0);
    flights.disableShip(1, true);
    flights.advanceTo(10);

    assert(flights.isDestroyed(1));
    assert(flights.planDependencies().size() == 0);
    assert(flights.statistics().failedMissions == 1);

    std::cout << "[PASS] Destruction removes tracking\n";
}

void testRejectedBatchDoesNotCommitTracking() {
    auto galaxy = trackingGalaxy();

    FlightSimulator flights(
        galaxy,
        {trackingShip()},
        {trackingMission()}
    );

    auto plan = trackingPlan(galaxy, flights);

    // The same assignment cannot appear twice.
    plan.assignments.push_back(
        plan.assignments.front()
    );

    bool rejected = false;

    try {
        flights.acceptPlan(plan);
    } catch (const std::invalid_argument&) {
        rejected = true;
    }

    assert(rejected);
    assert(flights.planDependencies().size() == 0);

    assert(
        flights.getMission(10).status
        == MissionStatus::Pending
    );

    assert(!flights.isBusy(1));
    assert(flights.routeReservations().empty());
    assert(flights.stockReservations().empty());

    std::cout
        << "[PASS] Rejected batch does not commit tracking\n";
}

int main() {
    testAdmissionAndCompletionTracking();
    testFailureRemovesTracking();
    testDestructionRemovesTracking();
    testRejectedBatchDoesNotCommitTracking();

    std::cout << "All plan tracking tests passed!\n";

    return 0;
}