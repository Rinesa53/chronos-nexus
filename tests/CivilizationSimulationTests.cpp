#include "CivilizationSimulator.h"

#include <cassert>
#include <iostream>

using namespace chronos;

Galaxy civilizationGalaxy(
    double travelTime = 1,
    double stock = 100,
    double production = 0
) {
    Galaxy galaxy;

    Planet source{1, "Earth"};
    source.resources["food"] = stock;
    source.storageCapacity["food"] = 200;
    source.production["food"] = production;

    Planet destination{2, "Mars"};
    destination.resources["food"] = 0;
    destination.storageCapacity["food"] = 200;

    galaxy.addPlanet(source);
    galaxy.addPlanet(destination);

    galaxy.addRoute({
        1, 2, 1, travelTime, 1, 0, 100, 1
    });

    galaxy.addRoute({
        2, 1, 1, travelTime, 1, 0, 100, 1
    });

    return galaxy;
}

Spacecraft civilizationShip() {
    Spacecraft ship;
    ship.id = 1;
    ship.name = "Explorer";
    ship.currentLocation = 1;
    ship.cargoCapacity = 20;
    ship.fuelCapacity = 20;
    ship.currentFuel = 20;

    return ship;
}

Mission civilizationMission(
    int id,
    int origin = 1,
    int destination = 2,
    double amount = 10
) {
    Mission mission;
    mission.id = id;
    mission.origin = origin;
    mission.destination = destination;
    mission.cargoType = "food";
    mission.cargoAmount = amount;
    mission.deadline = 20;

    return mission;
}

void testShipReuseAndTimePartition() {
    for (bool split : {false, true}) {
        auto galaxy = civilizationGalaxy();

        FlightSimulator flights(
            galaxy,
            {civilizationShip()},
            {
                civilizationMission(1),
                civilizationMission(2, 2, 1, 5)
            }
        );

        ConstructionSimulator construction(flights, 0);
        DynamicEventSimulator events(construction);
        CivilizationSimulator simulator(events, 5);

        if (split) {
            simulator.advanceTo(0.5);
            simulator.advanceTo(1.5);
        }

        simulator.advanceTo(10);

        assert(
            flights.statistics().completedMissions == 2
        );

        assert(flights.getShip(1).currentLocation == 1);
        assert(flights.getShip(1).currentFuel == 18);

        assert(
            galaxy.getPlanet(1).resources.at("food") == 95
        );

        assert(
            galaxy.getPlanet(2).resources.at("food") == 5
        );
    }

    std::cout << "[PASS] Ship reuse and time partition\n";
}

void testNewMissionIsDispatchedAtEventTime() {
    auto galaxy = civilizationGalaxy();

    FlightSimulator flights(
        galaxy,
        {civilizationShip()},
        {}
    );

    ConstructionSimulator construction(flights, 0);
    DynamicEventSimulator events(construction);

    DynamicEvent event;
    event.id = 1;
    event.time = 2;
    event.payload = NewMissionEvent{
        civilizationMission(1)
    };

    events.schedule(event);

    CivilizationSimulator simulator(events, 10);
    simulator.advanceTo(3);

    assert(
        flights.getMission(1).status
        == MissionStatus::Completed
    );

    assert(flights.statistics().resourcesLoaded == 10);

    std::cout
        << "[PASS] New mission dispatched at event time\n";
}

void testReopenedRouteRetriesPendingMission() {
    auto galaxy = civilizationGalaxy();

    galaxy.setRouteAvailability(1, 2, false);

    FlightSimulator flights(
        galaxy,
        {civilizationShip()},
        {civilizationMission(1)}
    );

    ConstructionSimulator construction(flights, 0);
    DynamicEventSimulator events(construction);

    DynamicEvent event;
    event.id = 1;
    event.time = 2;
    event.payload = RouteAvailabilityEvent{
        1, 2, true
    };

    events.schedule(event);

    CivilizationSimulator simulator(events, 10);
    simulator.advanceTo(3);

    assert(
        flights.getMission(1).status
        == MissionStatus::Completed
    );

    std::cout
        << "[PASS] Reopened route retries pending mission\n";
}

void testPeriodicRetryAfterProduction() {
    auto galaxy = civilizationGalaxy(1, 0, 5);

    FlightSimulator flights(
        galaxy,
        {civilizationShip()},
        {civilizationMission(1)}
    );

    ConstructionSimulator construction(flights, 0);
    DynamicEventSimulator events(construction);
    CivilizationSimulator simulator(events, 1);

    simulator.advanceTo(1.5);

    assert(
        flights.getMission(1).status
        == MissionStatus::Pending
    );

    assert(
        galaxy.getPlanet(1).resources.at("food") == 7.5
    );

    simulator.advanceTo(3);

    assert(
        flights.getMission(1).status
        == MissionStatus::Completed
    );

    assert(flights.statistics().resourcesLoaded == 10);

    std::cout << "[PASS] Periodic retry after production\n";
}

void testConstructionCompletionTriggersDecision() {
    auto galaxy = civilizationGalaxy();

    FlightSimulator flights(galaxy, {}, {});
    ConstructionSimulator construction(flights, 1);

    Facility facility;
    facility.id = 1;
    facility.planetId = 1;
    facility.name = "Farm";
    facility.constructionCost = 1;
    facility.constructionTime = 1;
    facility.productionImpact["food"] = 5;

    InfrastructurePlan plan;
    plan.facilityIds = {1};

    construction.startPlan({facility}, plan);

    DynamicEventSimulator events(construction);
    CivilizationSimulator simulator(events, 10);

    simulator.advanceTo(2);

    assert(construction.statistics().completed == 1);

    assert(
        galaxy.getPlanet(1).resources.at("food") == 105
    );

    bool decisionAtCompletion = false;

    for (const auto& report : simulator.dispatchHistory()) {
        if (report.time == 1) {
            decisionAtCompletion = true;
        }
    }

    assert(decisionAtCompletion);

    std::cout
        << "[PASS] Construction completion triggers decision\n";
}

void testZeroTimeMissionChain() {
    auto galaxy = civilizationGalaxy(0);

    FlightSimulator flights(
        galaxy,
        {civilizationShip()},
        {
            civilizationMission(1),
            civilizationMission(2, 2, 1, 5)
        }
    );

    ConstructionSimulator construction(flights, 0);
    DynamicEventSimulator events(construction);
    CivilizationSimulator simulator(events);

    simulator.advanceTo(0);

    assert(simulator.currentTime() == 0);
    assert(flights.statistics().completedMissions == 2);
    assert(flights.statistics().resourcesLoaded == 15);

    std::cout << "[PASS] Zero-time mission chain\n";
}

int main() {
    testShipReuseAndTimePartition();
    testNewMissionIsDispatchedAtEventTime();
    testReopenedRouteRetriesPendingMission();
    testPeriodicRetryAfterProduction();
    testConstructionCompletionTriggersDecision();
    testZeroTimeMissionChain();

    std::cout
        << "All civilization simulation tests passed!\n";

    return 0;
}