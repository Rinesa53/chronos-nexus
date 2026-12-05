#include "DynamicEventSimulator.h"

#include <cassert>
#include <iostream>

using namespace chronos;

Galaxy automaticGalaxy(bool alternative = true) {
    Galaxy galaxy;

    for (int id = 1; id <= 4; ++id) {
        Planet planet{id, "P" + std::to_string(id)};

        planet.resources["food"] =
            (id == 1 || id == 4) ? 100 : 0;

        planet.storageCapacity["food"] = 200;

        galaxy.addPlanet(planet);
    }

    galaxy.addRoute({1, 3, 1, 1, 1, 0, 20, 1});
    galaxy.addRoute({4, 3, 1, 1, 1, 0, 20, 1});

    if (alternative) {
        galaxy.addRoute({1, 2, 2, 1, 1, 0, 20, 1});
        galaxy.addRoute({2, 3, 2, 1, 1, 0, 20, 1});
    }

    return galaxy;
}

Spacecraft automaticShip(
    int id,
    int location,
    double departure = 2
) {
    Spacecraft ship;
    ship.id = id;
    ship.name = "Explorer";
    ship.currentLocation = location;
    ship.cargoCapacity = 20;
    ship.fuelCapacity = 20;
    ship.currentFuel = 20;
    ship.availabilityTime = departure;

    return ship;
}

Mission automaticMission(int id, int origin) {
    Mission mission;
    mission.id = id;
    mission.origin = origin;
    mission.destination = 3;
    mission.cargoType = "food";
    mission.cargoAmount = 10;
    mission.deadline = 20;

    return mission;
}

void automaticAdmission(
    Galaxy& galaxy,
    FlightSimulator& flights,
    std::size_t expectedCount
) {
    auto plan = MissionScheduler::plan(
        galaxy,
        flights.freeShips(),
        flights.pendingMissions(),
        0
    );

    assert(plan.assignments.size() == expectedCount);

    flights.acceptPlan(plan);
}

void testOnlyAffectedWaitingPlanIsRepaired() {
    auto galaxy = automaticGalaxy();

    FlightSimulator flights(
        galaxy,
        {
            automaticShip(1, 1),
            automaticShip(2, 4)
        },
        {
            automaticMission(10, 1),
            automaticMission(20, 4)
        }
    );

    ConstructionSimulator construction(flights, 0);
    DynamicEventSimulator simulator(construction);

    automaticAdmission(galaxy, flights, 2);

    DynamicEvent event;
    event.id = 1;
    event.time = 1;
    event.payload = RouteAvailabilityEvent{1, 3, false};

    simulator.schedule(event);
    simulator.advanceTo(1);

    const auto& report = simulator.repairHistory().at(0);

    assert(report.candidates == 1);
    assert(report.attempted == 1);
    assert(report.reassigned == 1);
    assert(report.completed);
    assert(report.decisions.size() == 1);
    assert(report.decisions.front().missionId == 10);
    assert(report.decisions.front().action == "reassigned");

    // Two original assignments and one replacement.
    assert(flights.statistics().scheduledMissions == 3);

    simulator.advanceTo(3);

    assert(
        flights.getMission(20).status
        == MissionStatus::Completed
    );

    assert(
        flights.getMission(10).status
        == MissionStatus::InTransit
    );

    simulator.advanceTo(4);

    assert(
        flights.getMission(10).status
        == MissionStatus::Completed
    );

    assert(flights.statistics().resourcesLoaded == 20);
    assert(flights.statistics().completedMissions == 2);

    std::cout
        << "[PASS] Only affected waiting plan repaired\n";
}

void testNoAlternativeLeavesPending() {
    auto galaxy = automaticGalaxy(false);

    FlightSimulator flights(
        galaxy,
        {automaticShip(1, 1)},
        {automaticMission(10, 1)}
    );

    ConstructionSimulator construction(flights, 0);
    DynamicEventSimulator simulator(construction);

    automaticAdmission(galaxy, flights, 1);

    DynamicEvent event;
    event.id = 1;
    event.time = 1;
    event.payload = RouteAvailabilityEvent{1, 3, false};

    simulator.schedule(event);
    simulator.advanceTo(5);

    assert(
        flights.getMission(10).status
        == MissionStatus::Pending
    );

    assert(simulator.repairHistory().at(0).pending == 1);
    assert(flights.routeReservations().empty());
    assert(flights.stockReservations().empty());
    assert(flights.statistics().resourcesLoaded == 0);

    std::cout << "[PASS] No alternative leaves pending\n";
}

void testFailedEventDoesNotRepair() {
    auto galaxy = automaticGalaxy();

    FlightSimulator flights(
        galaxy,
        {automaticShip(1, 1)},
        {automaticMission(10, 1)}
    );

    ConstructionSimulator construction(flights, 0);
    DynamicEventSimulator simulator(construction);

    automaticAdmission(galaxy, flights, 1);

    DynamicEvent event;
    event.id = 1;
    event.time = 1;

    // This route is not a wormhole.
    event.payload = WormholeCollapseEvent{1, 3};

    simulator.schedule(event);
    simulator.advanceTo(3);

    assert(simulator.statistics().failed == 1);

    assert(
        simulator.repairHistory().at(0).attempted == 0
    );

    assert(flights.statistics().scheduledMissions == 1);

    assert(
        flights.getMission(10).status
        == MissionStatus::Completed
    );

    std::cout << "[PASS] Failed event does not repair\n";
}

void testLoadedFlightIsSkipped() {
    auto galaxy = automaticGalaxy();

    FlightSimulator flights(
        galaxy,
        {automaticShip(1, 1, 0)},
        {automaticMission(10, 1)}
    );

    ConstructionSimulator construction(flights, 0);
    DynamicEventSimulator simulator(construction);

    automaticAdmission(galaxy, flights, 1);

    DynamicEvent event;
    event.id = 1;
    event.time = 0.5;
    event.payload = RouteAvailabilityEvent{1, 3, false};

    simulator.schedule(event);
    simulator.advanceTo(1);

    assert(
        simulator.repairHistory().at(0).skipped == 1
    );

    assert(
        simulator.repairHistory().at(0).attempted == 0
    );

    assert(
        flights.getMission(10).status
        == MissionStatus::Completed
    );

    assert(flights.statistics().resourcesLoaded == 10);

    std::cout << "[PASS] Loaded flight is skipped\n";
}

int main() {
    testOnlyAffectedWaitingPlanIsRepaired();
    testNoAlternativeLeavesPending();
    testFailedEventDoesNotRepair();
    testLoadedFlightIsSkipped();

    std::cout << "All automatic repair tests passed!\n";

    return 0;
}