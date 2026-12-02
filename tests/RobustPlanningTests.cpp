#include "CivilizationSimulator.h"

#include <cassert>
#include <iostream>

using namespace chronos;

Galaxy robustGalaxy() {
    Galaxy galaxy;

    for (int id = 1; id <= 4; ++id) {
        Planet planet{id, "P" + std::to_string(id)};

        planet.resources["food"] =
            id == 1 ? 100 : (id == 3 ? 10 : 0);

        planet.storageCapacity["food"] = 200;
        planet.consumption["food"] = id == 3 ? 2 : 0;

        galaxy.addPlanet(planet);
    }

    Route direct{1, 3, 1, 10, 1, 0, 100, 1};
    direct.minimumTravelTime = 8;
    direct.maximumTravelTime = 15;

    galaxy.addRoute(direct);
    galaxy.addRoute({1, 2, 1, 6, 1, 0, 100, 1});
    galaxy.addRoute({2, 3, 1, 6, 1, 0, 100, 1});

    return galaxy;
}

Spacecraft robustShip() {
    Spacecraft ship;
    ship.id = 1;
    ship.name = "Explorer";
    ship.currentLocation = 1;
    ship.cargoCapacity = 50;
    ship.fuelCapacity = 50;
    ship.currentFuel = 50;

    return ship;
}

Mission robustMission(double deadline = 12) {
    Mission mission;
    mission.id = 10;
    mission.origin = 1;
    mission.destination = 3;
    mission.cargoType = "food";
    mission.cargoAmount = 10;
    mission.deadline = deadline;

    return mission;
}

void testBothRoutersUseSelectedTimePolicy() {
    auto galaxy = robustGalaxy();
    auto ship = robustShip();
    auto mission = robustMission();

    RouteWeights weights;
    weights.distance = 0;
    weights.time = 1;

    for (
        auto mode : {
            RoutingMode::Constrained,
            RoutingMode::WeightedDijkstra
        }
    ) {
        RoutingOptions routing;
        routing.mode = mode;

        weights.timePolicy = TravelTimePolicy::Expected;

        auto expected = MissionEvaluator::evaluate(
            galaxy, ship, mission, 0,
            weights, 0, routing
        );

        assert(expected.feasible);
        assert(expected.route.path.size() == 2);
        assert(expected.arrivalTime == 10);

        weights.timePolicy = TravelTimePolicy::UpperBound;

        auto robust = MissionEvaluator::evaluate(
            galaxy, ship, mission, 0,
            weights, 0, routing
        );

        assert(robust.feasible);
        assert(robust.route.path.size() == 3);
        assert(robust.arrivalTime == 12);

        assert(
            robust.route.timePolicy
            == TravelTimePolicy::UpperBound
        );
    }

    std::cout
        << "[PASS] Both routers use selected time policy\n";
}

void testAdmissionPreservesUpperBound() {
    auto galaxy = robustGalaxy();

    FlightSimulator flights(
        galaxy,
        {robustShip()},
        {robustMission(15)}
    );

    SchedulerConfig config;
    config.weights.timePolicy = TravelTimePolicy::UpperBound;

    auto plan = MissionScheduler::plan(
        galaxy,
        flights.freeShips(),
        flights.pendingMissions(),
        0,
        config
    );

    assert(plan.assignments.size() == 1);

    assert(
        plan.assignments.at(0).evaluation.arrivalTime == 15
    );

    flights.acceptPlan(plan);

    assert(flights.getShip(1).availabilityTime == 15);

    // Actual deterministic traversal uses the reference time.
    flights.advanceTo(10);

    assert(
        flights.getMission(10).status
        == MissionStatus::Completed
    );

    std::cout << "[PASS] Admission preserves upper bound\n";
}

void testWaitingRepairDoesNotDowngradePolicy() {
    auto galaxy = robustGalaxy();

    FlightSimulator flights(
        galaxy,
        {robustShip()},
        {robustMission(15)}
    );

    SchedulerConfig config;
    config.weights.timePolicy = TravelTimePolicy::UpperBound;

    auto plan = MissionScheduler::plan(
        galaxy,
        flights.freeShips(),
        flights.pendingMissions(),
        0,
        config
    );

    flights.acceptPlan(plan);

    assert(flights.repairWaitingPlan(10));
    assert(flights.getShip(1).availabilityTime == 15);

    std::cout
        << "[PASS] Waiting repair does not downgrade policy\n";
}

void testSupplyUsesUpperTimeAndSafeStorage() {
    auto galaxy = robustGalaxy();

    Route direct = galaxy.getNeighbors(1).at(0);
    direct.travelTime = 1;
    direct.minimumTravelTime = 0.5;
    direct.maximumTravelTime = 4;

    galaxy.replaceRoute(direct);

    Planet target = galaxy.getPlanet(3);
    target.resources["food"] = 90;
    target.storageCapacity["food"] = 100;
    target.consumption["food"] = 10;

    galaxy.replacePlanetState(target);

    FlightSimulator flights(
        galaxy,
        {robustShip()},
        {}
    );

    SupplyRequest request;
    request.missionId = 100;
    request.destination = 3;
    request.resource = "food";
    request.horizonDays = 20;
    request.weights.timePolicy = TravelTimePolicy::UpperBound;

    auto choice = SupplySourceSelector::choose(
        flights,
        request
    );

    assert(choice.mission.has_value());
    assert(choice.evaluation->arrivalTime == 4);
    assert(choice.mission->cargoAmount == 10);

    std::cout
        << "[PASS] Supply uses upper time and safe storage\n";
}

void testInTransitRepairPreservesUpperPolicy() {
    Galaxy galaxy;

    for (int id = 1; id <= 4; ++id) {
        Planet planet{id, "P" + std::to_string(id)};

        planet.resources["food"] = id == 1 ? 100 : 0;
        planet.storageCapacity["food"] = 200;

        galaxy.addPlanet(planet);
    }

    galaxy.addRoute({1, 2, 1, 1, 1, 0, 100, 1});
    galaxy.addRoute({2, 3, 1, 1, 1, 0, 100, 1});
    galaxy.addRoute({2, 4, 2, 1, 1, 0, 100, 1});
    galaxy.addRoute({4, 3, 2, 1, 1, 0, 100, 1});

    FlightSimulator flights(
        galaxy,
        {robustShip()},
        {robustMission(5)}
    );

    SchedulerConfig config;
    config.weights.timePolicy = TravelTimePolicy::UpperBound;

    auto plan = MissionScheduler::plan(
        galaxy,
        flights.freeShips(),
        flights.pendingMissions(),
        0,
        config
    );

    flights.acceptPlan(plan);

    ConstructionSimulator construction(flights, 0);
    DynamicEventSimulator events(construction);

    Route changed = galaxy.getNeighbors(2).at(0);
    changed.minimumTravelTime = 0.5;
    changed.maximumTravelTime = 10;

    DynamicEvent event;
    event.id = 1;
    event.time = 0.5;
    event.payload = RouteUpdateEvent{changed};

    events.schedule(event);
    events.advanceTo(1);

    assert(
        flights.routeReservations().contains({2, 4})
    );

    assert(
        !flights.routeReservations().contains({2, 3})
    );

    events.advanceTo(3);

    assert(
        flights.getMission(10).status
        == MissionStatus::Completed
    );

    std::cout
        << "[PASS] In-transit repair preserves upper policy\n";
}

void testInvalidTimePolicyRejected() {
    auto galaxy = robustGalaxy();

    RouteWeights weights;

    weights.timePolicy =
        static_cast<TravelTimePolicy>(999);

    bool rejected = false;

    try {
        Dijkstra::findShortestPath(
            galaxy,
            1,
            1,
            weights
        );
    } catch (const std::invalid_argument&) {
        rejected = true;
    }

    assert(rejected);

    std::cout << "[PASS] Invalid time policy rejected\n";
}

int main() {
    testBothRoutersUseSelectedTimePolicy();
    testAdmissionPreservesUpperBound();
    testWaitingRepairDoesNotDowngradePolicy();
    testSupplyUsesUpperTimeAndSafeStorage();
    testInTransitRepairPreservesUpperPolicy();
    testInvalidTimePolicyRejected();

    std::cout << "All robust planning tests passed!\n";

    return 0;
}