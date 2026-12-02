#include "MissionCoordinator.h"

#include <cassert>
#include <iostream>
#include <limits>

using namespace chronos;

Galaxy reservedStockGalaxy(double stock) {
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
        1, 2, 1, 1, 1, 0, 100, 1
    });

    return galaxy;
}

Spacecraft reservedStockShip(int id = 1) {
    Spacecraft ship;
    ship.id = id;
    ship.name = "Explorer";
    ship.currentLocation = 1;
    ship.cargoCapacity = 20;
    ship.fuelCapacity = 20;
    ship.currentFuel = 20;

    return ship;
}

Mission reservedStockMission(int id = 1) {
    Mission mission;
    mission.id = id;
    mission.origin = 1;
    mission.destination = 2;
    mission.cargoType = "food";
    mission.cargoAmount = 10;
    mission.deadline = 20;

    return mission;
}

void testExistingHeldStockCannotBeReused() {
    auto galaxy = reservedStockGalaxy(20);

    StockReservations held{
        {{1, "food"}, 15}
    };

    SchedulerConfig config;
    config.reservedStock = &held;

    auto plan = MissionScheduler::plan(
        galaxy,
        {reservedStockShip()},
        {reservedStockMission()},
        0,
        config
    );

    assert(plan.assignments.empty());
    assert(held.at({1, "food"}) == 15);

    assert(
        galaxy.getPlanet(1).resources.at("food") == 20
    );

    std::cout
        << "[PASS] Existing held stock cannot be reused\n";
}

void testExistingAndNewReservationsAccumulate() {
    auto galaxy = reservedStockGalaxy(30);

    StockReservations held{
        {{1, "food"}, 10}
    };

    SchedulerConfig config;
    config.reservedStock = &held;

    auto plan = MissionScheduler::plan(
        galaxy,
        {
            reservedStockShip(1),
            reservedStockShip(2),
            reservedStockShip(3)
        },
        {
            reservedStockMission(1),
            reservedStockMission(2),
            reservedStockMission(3)
        },
        0,
        config
    );

    assert(plan.assignments.size() == 2);
    assert(plan.unassigned.size() == 1);

    // Planning must not modify the caller's reservations.
    assert(held.at({1, "food"}) == 10);

    assert(
        galaxy.getPlanet(1).resources.at("food") == 30
    );

    std::cout
        << "[PASS] Existing and new reservations accumulate\n";
}

void testReservationsMayExceedCurrentStockAfterConsumption() {
    auto galaxy = reservedStockGalaxy(4);

    StockReservations held{
        {{1, "food"}, 10}
    };

    SchedulerConfig config;
    config.reservedStock = &held;

    auto plan = MissionScheduler::plan(
        galaxy,
        {reservedStockShip()},
        {reservedStockMission()},
        0,
        config
    );

    assert(plan.assignments.empty());

    assert(
        galaxy.getPlanet(1).resources.at("food") == 4
    );

    std::cout
        << "[PASS] Reduced stock blocks additional allocation\n";
}

void testInvalidReservationsRejected() {
    auto galaxy = reservedStockGalaxy(20);

    for (int scenario = 0; scenario < 4; ++scenario) {
        StockReservations held;

        if (scenario == 0) {
            held[{1, "food"}] = -1;
        }

        if (scenario == 1) {
            held[{1, "food"}] =
                std::numeric_limits<double>::quiet_NaN();
        }

        if (scenario == 2) {
            held[{99, "food"}] = 1;
        }

        if (scenario == 3) {
            held[{1, ""}] = 1;
        }

        SchedulerConfig config;
        config.reservedStock = &held;

        bool rejected = false;

        try {
            MissionScheduler::plan(
                galaxy,
                {reservedStockShip()},
                {reservedStockMission()},
                0,
                config
            );
        } catch (const std::invalid_argument&) {
            rejected = true;
        }

        assert(rejected);
    }

    std::cout << "[PASS] Invalid reservations rejected\n";
}

void testCoordinatorHandlesConsumedReservedStock() {
    auto galaxy = reservedStockGalaxy(10);

    Planet source = galaxy.getPlanet(1);
    source.consumption["food"] = 6;

    galaxy.replacePlanetState(source);

    auto busy = reservedStockShip(1);
    busy.availabilityTime = 2;

    FlightSimulator flights(
        galaxy,
        {busy, reservedStockShip(2)},
        {
            reservedStockMission(1),
            reservedStockMission(2)
        }
    );

    auto initial = MissionScheduler::plan(
        galaxy,
        {busy},
        {flights.getMission(1)},
        0
    );

    assert(initial.assignments.size() == 1);

    flights.acceptPlan(initial);
    flights.advanceTo(1);

    MissionCoordinator coordinator(flights);

    auto report = coordinator.dispatchPending();

    assert(report.assigned == 0);
    assert(report.pendingAfter == 1);

    assert(
        galaxy.getPlanet(1).resources.at("food") == 4
    );

    assert(
        flights.stockReservations().at({1, "food"})
        == 10
    );

    std::cout
        << "[PASS] Coordinator handles consumed reserved stock\n";
}

int main() {
    testExistingHeldStockCannotBeReused();
    testExistingAndNewReservationsAccumulate();
    testReservationsMayExceedCurrentStockAfterConsumption();
    testInvalidReservationsRejected();
    testCoordinatorHandlesConsumedReservedStock();

    std::cout << "All stock reservation tests passed!\n";

    return 0;
}