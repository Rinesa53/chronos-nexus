#include "CivilizationSimulator.h"

#include <cassert>
#include <cmath>
#include <iostream>

using namespace chronos;

Galaxy stochasticGalaxy(
    bool variable = false,
    double reliability = 1
) {
    Galaxy galaxy;

    Planet source{1, "Earth"};
    source.resources["food"] = 100;
    source.storageCapacity["food"] = 200;

    Planet destination{2, "Mars"};
    destination.resources["food"] = 0;
    destination.storageCapacity["food"] = 200;

    galaxy.addPlanet(source);
    galaxy.addPlanet(destination);

    Route route{
        1,
        2,
        1,
        variable ? 10.0 : 1.0,
        1,
        0,
        100,
        reliability
    };

    if (variable) {
        route.minimumTravelTime = 8;
        route.maximumTravelTime = 15;
    }

    galaxy.addRoute(route);
    galaxy.addRoute({2, 1, 1, 1, 1, 0, 100, 1});

    return galaxy;
}

Spacecraft stochasticShip(double reliability = 1) {
    Spacecraft ship;
    ship.id = 1;
    ship.name = "Explorer";
    ship.currentLocation = 1;
    ship.cargoCapacity = 20;
    ship.fuelCapacity = 20;
    ship.currentFuel = 20;
    ship.operatingCost = 2;
    ship.reliability = reliability;

    return ship;
}

Mission stochasticMission(double deadline = 20) {
    Mission mission;
    mission.id = 10;
    mission.origin = 1;
    mission.destination = 2;
    mission.cargoType = "food";
    mission.cargoAmount = 10;
    mission.deadline = deadline;

    return mission;
}

FlightExecutionOptions stochasticOptions() {
    FlightExecutionOptions options;
    options.stochastic = true;
    options.seed = 2;

    // Isolate route uncertainty in these tests.
    options.sampleSpacecraftFailure = false;

    return options;
}

void admitStochasticPlan(
    Galaxy& galaxy,
    FlightSimulator& flights
) {
    auto plan = MissionScheduler::plan(
        galaxy,
        flights.freeShips(),
        flights.pendingMissions(),
        flights.currentTime()
    );

    assert(plan.assignments.size() == 1);

    flights.acceptPlan(plan);
}

void testDeterministicModeKeepsExpectedTime() {
    auto galaxy = stochasticGalaxy(true, 0.5);

    FlightSimulator flights(
        galaxy,
        {stochasticShip(0.5)},
        {stochasticMission()}
    );

    admitStochasticPlan(galaxy, flights);

    flights.advanceTo(10);

    assert(
        flights.getMission(10).status
        == MissionStatus::Completed
    );

    assert(flights.statistics().randomRouteFailures == 0);

    assert(
        flights.statistics().randomSpacecraftFailures == 0
    );

    std::cout
        << "[PASS] Deterministic mode keeps expected time\n";
}

void testSampledArrivalAndRepeatability() {
    for (bool split : {false, true}) {
        auto galaxy = stochasticGalaxy(true);

        UncertaintyModel reference(2);

        const double duration = reference.sampleRoute(
            galaxy.getNeighbors(1).at(0)
        ).duration;

        assert(duration > 10);

        FlightSimulator flights(
            galaxy,
            {stochasticShip()},
            {stochasticMission()},
            0,
            stochasticOptions()
        );

        admitStochasticPlan(galaxy, flights);

        if (split) {
            flights.advanceTo(2);
        }

        flights.advanceTo(duration - 0.001);

        assert(
            flights.getMission(10).status
            == MissionStatus::InTransit
        );

        flights.advanceTo(duration);

        assert(
            flights.getMission(10).status
            == MissionStatus::Completed
        );

        assert(
            std::abs(
                flights.statistics().operatingCost
                - 2 * duration
            ) < 1e-10
        );

        assert(
            flights.statistics().resourcesLoaded == 10
        );
    }

    std::cout
        << "[PASS] Sampled arrival and repeatability\n";
}

void testRouteFailureLosesCargoOnce() {
    auto galaxy = stochasticGalaxy(false, 0.5);

    UncertaintyModel reference(2);

    assert(
        reference.sampleRoute(
            galaxy.getNeighbors(1).at(0)
        ).routeFailed
    );

    FlightSimulator flights(
        galaxy,
        {stochasticShip()},
        {stochasticMission()},
        0,
        stochasticOptions()
    );

    admitStochasticPlan(galaxy, flights);

    flights.advanceTo(10);

    assert(flights.isDestroyed(1));

    assert(
        flights.getMission(10).status
        == MissionStatus::Failed
    );

    assert(flights.statistics().randomRouteFailures == 1);
    assert(flights.statistics().failedMissions == 1);
    assert(flights.statistics().cargoWaste == 10);

    assert(
        galaxy.getPlanet(1).resources.at("food") == 90
    );

    assert(
        galaxy.getPlanet(2).resources.at("food") == 0
    );

    assert(flights.routeReservations().empty());
    assert(flights.stockReservations().empty());
    assert(flights.planDependencies().size() == 0);

    std::cout
        << "[PASS] Route failure loses cargo once\n";
}

void testSpacecraftFailureAtLaunch() {
    auto galaxy = stochasticGalaxy();

    auto options = stochasticOptions();
    options.sampleSpacecraftFailure = true;

    FlightSimulator flights(
        galaxy,
        {stochasticShip(0)},
        {stochasticMission()},
        0,
        options
    );

    admitStochasticPlan(galaxy, flights);

    flights.advanceTo(0);

    assert(flights.isDestroyed(1));

    assert(
        flights.statistics().randomSpacecraftFailures == 1
    );

    assert(flights.statistics().randomRouteFailures == 0);
    assert(flights.statistics().edgesEntered == 0);
    assert(flights.statistics().cargoWaste == 10);
    assert(flights.getShip(1).currentFuel == 20);
    assert(flights.routeReservations().empty());
    assert(flights.stockReservations().empty());

    std::cout
        << "[PASS] Spacecraft failure at launch\n";
}

void testUnexpectedDelayCanMissDeadline() {
    auto galaxy = stochasticGalaxy(true);

    FlightSimulator flights(
        galaxy,
        {stochasticShip()},
        {stochasticMission(10)},
        0,
        stochasticOptions()
    );

    admitStochasticPlan(galaxy, flights);

    flights.advanceTo(20);

    assert(
        flights.getMission(10).status
        == MissionStatus::Failed
    );

    assert(!flights.isDestroyed(1));

    // Goods arrive, but the mission misses its deadline.
    assert(flights.statistics().resourcesDelivered == 10);
    assert(flights.statistics().randomRouteFailures == 0);

    std::cout
        << "[PASS] Unexpected delay can miss deadline\n";
}

void testCoordinatorUsesActualArrival() {
    auto galaxy = stochasticGalaxy(true);

    UncertaintyModel reference(2);

    const double arrival = reference.sampleRoute(
        galaxy.getNeighbors(1).at(0)
    ).duration;

    Mission second = stochasticMission(40);
    second.id = 20;
    second.origin = 2;
    second.destination = 1;
    second.cargoAmount = 5;

    FlightSimulator flights(
        galaxy,
        {stochasticShip()},
        {stochasticMission(30), second},
        0,
        stochasticOptions()
    );

    ConstructionSimulator construction(flights, 0);
    DynamicEventSimulator events(construction);
    CivilizationSimulator simulator(events, 100);

    simulator.advanceTo(arrival + 1);

    assert(flights.statistics().completedMissions == 2);
    assert(flights.getShip(1).currentLocation == 1);

    assert(
        galaxy.getPlanet(1).resources.at("food") == 95
    );

    std::cout
        << "[PASS] Coordinator uses actual arrival\n";
}

int main() {
    testDeterministicModeKeepsExpectedTime();
    testSampledArrivalAndRepeatability();
    testRouteFailureLosesCargoOnce();
    testSpacecraftFailureAtLaunch();
    testUnexpectedDelayCanMissDeadline();
    testCoordinatorUsesActualArrival();

    std::cout << "All stochastic flight tests passed!\n";

    return 0;
}