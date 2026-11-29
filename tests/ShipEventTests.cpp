#include "DynamicEventSimulator.h"

#include <cassert>
#include <iostream>

using namespace chronos;

Galaxy shipEventGalaxy() {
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
        1, 2, 10, 2, 3, 0, 100, 1
    });

    galaxy.addRoute({
        2, 3, 10, 2, 3, 0, 100, 1
    });

    return galaxy;
}

Spacecraft eventShip(double available = 0) {
    Spacecraft ship;
    ship.id = 1;
    ship.name = "Explorer";
    ship.currentLocation = 1;
    ship.cargoCapacity = 20;
    ship.fuelCapacity = 20;
    ship.currentFuel = 20;
    ship.availabilityTime = available;

    return ship;
}

Mission eventMission(int id = 1, int origin = 1) {
    Mission mission;
    mission.id = id;
    mission.origin = origin;
    mission.destination = 3;
    mission.cargoType = "food";
    mission.cargoAmount = 10;
    mission.deadline = 20;

    return mission;
}

template <typename Payload>
DynamicEvent shipEvent(
    int id,
    double time,
    Payload payload
) {
    DynamicEvent event;
    event.id = id;
    event.time = time;
    event.payload = payload;

    return event;
}

void admitShipPlan(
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

void testDestructionDuringFlight() {
    auto galaxy = shipEventGalaxy();

    FlightSimulator flights(
        galaxy,
        {eventShip()},
        {eventMission()}
    );

    ConstructionSimulator construction(flights, 0);
    DynamicEventSimulator simulator(construction);

    admitShipPlan(galaxy, flights);

    simulator.schedule(
        shipEvent(1, 1, ShipDestroyedEvent{1})
    );

    simulator.advanceTo(10);

    assert(flights.isDestroyed(1));
    assert(!flights.isBusy(1));
    assert(flights.freeShips().empty());

    assert(
        flights.getMission(1).status
        == MissionStatus::Failed
    );

    assert(
        galaxy.getPlanet(1).resources.at("food") == 90
    );

    assert(
        galaxy.getPlanet(2).resources.at("food") == 0
    );

    assert(
        galaxy.getPlanet(3).resources.at("food") == 0
    );

    assert(flights.statistics().cargoWaste == 10);
    assert(flights.statistics().failedMissions == 1);
    assert(flights.cargoOnboard() == 0);
    assert(flights.routeReservations().empty());
    assert(flights.stockReservations().empty());

    assert(
        simulator.history().at(0)
            .effects.missionIds.at(0) == 1
    );

    std::cout << "[PASS] Destruction during flight\n";
}

void testDestructionBeforeDeparture() {
    auto galaxy = shipEventGalaxy();

    FlightSimulator flights(
        galaxy,
        {eventShip(2)},
        {eventMission()}
    );

    ConstructionSimulator construction(flights, 0);
    DynamicEventSimulator simulator(construction);

    admitShipPlan(galaxy, flights);

    simulator.schedule(
        shipEvent(1, 1, ShipDestroyedEvent{1})
    );

    simulator.advanceTo(10);

    assert(
        galaxy.getPlanet(1).resources.at("food") == 100
    );

    assert(flights.getShip(1).currentFuel == 20);
    assert(flights.statistics().resourcesLoaded == 0);
    assert(flights.statistics().cargoWaste == 0);
    assert(flights.statistics().failedMissions == 1);
    assert(flights.routeReservations().empty());
    assert(flights.stockReservations().empty());

    std::cout << "[PASS] Destruction before departure\n";
}

void testBreakdownAndRepair() {
    auto galaxy = shipEventGalaxy();

    FlightSimulator flights(
        galaxy,
        {eventShip()},
        {eventMission()}
    );

    ConstructionSimulator construction(flights, 0);
    DynamicEventSimulator simulator(construction);

    admitShipPlan(galaxy, flights);

    simulator.schedule(
        shipEvent(1, 1, ShipBreakdownEvent{1})
    );

    // Repair during the active edge must be rejected.
    simulator.schedule(
        shipEvent(2, 1.5, ShipRepairedEvent{1})
    );

    simulator.schedule(
        shipEvent(3, 3, ShipRepairedEvent{1})
    );

    simulator.advanceTo(2);

    assert(flights.isBroken(1));
    assert(!flights.getShip(1).operational);
    assert(flights.getShip(1).currentLocation == 2);
    assert(flights.getShip(1).currentFuel == 17);

    assert(
        flights.getMission(1).status
        == MissionStatus::Failed
    );

    assert(
        galaxy.getPlanet(2).resources.at("food") == 10
    );

    assert(flights.statistics().resourcesReturned == 10);
    assert(flights.routeReservations().empty());
    assert(flights.stockReservations().empty());

    simulator.advanceTo(3);

    assert(!flights.isBroken(1));
    assert(flights.getShip(1).operational);
    assert(simulator.statistics().applied == 2);
    assert(simulator.statistics().failed == 1);

    // Reuse the repaired ship from its actual location.
    flights.addMission(eventMission(2, 2));

    admitShipPlan(galaxy, flights);

    simulator.advanceTo(5);

    assert(
        flights.getMission(2).status
        == MissionStatus::Completed
    );

    assert(
        galaxy.getPlanet(3).resources.at("food") == 10
    );

    std::cout
        << "[PASS] Breakdown, repair and ship reuse\n";
}

void testInvalidShipEvents() {
    auto galaxy = shipEventGalaxy();

    FlightSimulator flights(
        galaxy,
        {eventShip()},
        {}
    );

    ConstructionSimulator construction(flights, 0);
    DynamicEventSimulator simulator(construction);

    simulator.schedule(
        shipEvent(1, 0, ShipRepairedEvent{1})
    );

    simulator.schedule(
        shipEvent(2, 0, ShipBreakdownEvent{99})
    );

    simulator.schedule(
        shipEvent(3, 0, ShipDestroyedEvent{1})
    );

    simulator.schedule(
        shipEvent(4, 0, ShipRepairedEvent{1})
    );

    simulator.schedule(
        shipEvent(5, 0, ShipDestroyedEvent{1})
    );

    simulator.advanceTo(0);

    assert(simulator.statistics().applied == 1);
    assert(simulator.statistics().failed == 4);
    assert(flights.isDestroyed(1));
    assert(flights.freeShips().empty());

    std::cout << "[PASS] Invalid ship events\n";
}

int main() {
    testDestructionDuringFlight();
    testDestructionBeforeDeparture();
    testBreakdownAndRepair();
    testInvalidShipEvents();

    std::cout << "All ship event tests passed!\n";

    return 0;
}