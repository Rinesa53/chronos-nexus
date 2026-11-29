#include "FlightSimulator.h"

#include <cassert>
#include <iostream>

using namespace chronos;

Galaxy repairGalaxy() {
    Galaxy galaxy;

    for (int id = 1; id <= 3; ++id) {
        Planet planet{
            id,
            "P" + std::to_string(id)
        };

        planet.resources["food"] =
            id == 1 ? 100.0 : 0.0;

        planet.storageCapacity["food"] = 200;

        galaxy.addPlanet(planet);
    }

    // Original shortest route.
    galaxy.addRoute({
        1, 3, 1, 1, 1, 0, 20, 1
    });

    // Alternative through planet 2.
    galaxy.addRoute({
        1, 2, 2, 1, 1, 0, 20, 1
    });

    galaxy.addRoute({
        2, 3, 2, 1, 1, 0, 20, 1
    });

    return galaxy;
}

Spacecraft repairShip(double departure) {
    Spacecraft ship;
    ship.id = 1;
    ship.name = "Explorer";
    ship.currentLocation = 1;
    ship.cargoCapacity = 20;
    ship.fuelCapacity = 20;
    ship.currentFuel = 20;
    ship.availabilityTime = departure;

    return ship;
}

Mission repairMission() {
    Mission mission;
    mission.id = 10;
    mission.origin = 1;
    mission.destination = 3;
    mission.cargoType = "food";
    mission.cargoAmount = 10;
    mission.deadline = 20;

    return mission;
}

struct WaitingFixture {
    Galaxy galaxy = repairGalaxy();
    FlightSimulator flights;

    explicit WaitingFixture(double departure = 2)
        : flights(
            galaxy,
            {repairShip(departure)},
            {repairMission()}
        ) {
        auto plan = MissionScheduler::plan(
            galaxy,
            flights.freeShips(),
            flights.pendingMissions(),
            0
        );

        assert(plan.assignments.size() == 1);

        flights.acceptPlan(plan);
    }
};

void testAlternativeRouteAndSingleLoading() {
    WaitingFixture test;

    test.flights.advanceTo(1);
    test.galaxy.setRouteAvailability(1, 3, false);

    assert(test.flights.repairWaitingPlan(10));

    // Cargo must not be loaded before departure.
    assert(
        test.galaxy.getPlanet(1).resources.at("food")
        == 100
    );

    assert(test.flights.getShip(1).currentFuel == 20);

    assert(
        test.flights.routeReservations().size() == 2
    );

    assert(
        test.flights.stockReservations().at({1, "food"})
        == 10
    );

    EventEffects oldRoute;
    oldRoute.routes.push_back({1, 3});

    assert(
        test.flights.planDependencies()
            .affected(oldRoute).empty()
    );

    test.flights.advanceTo(3);

    // Departure remains at time 2.
    // At time 3 the ship reaches the intermediate planet.
    assert(
        test.flights.getMission(10).status
        == MissionStatus::InTransit
    );

    assert(
        test.flights.getShip(1).currentLocation == 2
    );

    test.flights.advanceTo(4);

    assert(
        test.flights.getMission(10).status
        == MissionStatus::Completed
    );

    assert(
        test.flights.statistics().resourcesLoaded == 10
    );

    assert(test.flights.getShip(1).currentFuel == 18);

    assert(
        test.galaxy.getPlanet(3).resources.at("food")
        == 10
    );

    assert(test.flights.routeReservations().empty());
    assert(test.flights.stockReservations().empty());

    std::cout
        << "[PASS] Alternative route and single loading\n";
}

void testNoRouteLeavesPending() {
    WaitingFixture test;

    test.galaxy.setRouteAvailability(1, 3, false);
    test.galaxy.setRouteAvailability(1, 2, false);

    assert(!test.flights.repairWaitingPlan(10));

    test.flights.advanceTo(10);

    assert(
        test.flights.getMission(10).status
        == MissionStatus::Pending
    );

    assert(!test.flights.isBusy(1));
    assert(test.flights.getShip(1).currentFuel == 20);

    assert(
        test.flights.statistics().failedMissions == 0
    );

    assert(test.flights.planDependencies().size() == 0);
    assert(test.flights.routeReservations().empty());
    assert(test.flights.stockReservations().empty());

    std::cout << "[PASS] No route leaves mission pending\n";
}

void testLoadedFlightIsNotChanged() {
    WaitingFixture test(0);

    test.flights.advanceTo(0);

    assert(!test.flights.repairWaitingPlan(10));
    assert(test.flights.cargoOnboard() == 10);

    test.flights.advanceTo(1);

    assert(
        test.flights.getMission(10).status
        == MissionStatus::Completed
    );

    assert(
        test.flights.statistics().resourcesLoaded == 10
    );

    std::cout << "[PASS] Loaded flight is not changed\n";
}

void testInvalidConfigPreservesOldPlan() {
    WaitingFixture test;

    SchedulerConfig config;
    config.maxCandidateChecks = 0;

    bool rejected = false;

    try {
        test.flights.repairWaitingPlan(10, config);
    } catch (const std::invalid_argument&) {
        rejected = true;
    }

    assert(rejected);

    assert(
        test.flights.getMission(10).status
        == MissionStatus::Assigned
    );

    assert(test.flights.isBusy(1));

    assert(
        test.flights.planDependencies().contains(10)
    );

    test.flights.advanceTo(3);

    assert(
        test.flights.getMission(10).status
        == MissionStatus::Completed
    );

    std::cout
        << "[PASS] Invalid configuration preserves old plan\n";
}

int main() {
    testAlternativeRouteAndSingleLoading();
    testNoRouteLeavesPending();
    testLoadedFlightIsNotChanged();
    testInvalidConfigPreservesOldPlan();

    std::cout << "All waiting repair tests passed!\n";

    return 0;
}