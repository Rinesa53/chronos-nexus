#include "SupplySourceSelector.h"

#include <cassert>
#include <iostream>

using namespace chronos;

Galaxy sourceGalaxy(double firstCapacity = 100) {
    Galaxy galaxy;

    for (int id = 1; id <= 4; ++id) {
        Planet planet{id, "P" + std::to_string(id)};

        planet.resources["food"] =
            id <= 2 ? 100 : (id == 3 ? 10 : 0);

        planet.storageCapacity["food"] = 200;

        planet.consumption["food"] =
            id <= 2 ? 1 : (id == 3 ? 2 : 0);

        galaxy.addPlanet(planet);
    }

    galaxy.addRoute({
        1, 3, 1, 3, 1, 0, firstCapacity, 1
    });

    galaxy.addRoute({2, 3, 2, 1, 1, 0, 100, 1});
    galaxy.addRoute({3, 4, 1, 1, 1, 0, 100, 1});

    return galaxy;
}

Spacecraft sourceShip(int id, int location) {
    Spacecraft ship;
    ship.id = id;
    ship.name = "Supplier";
    ship.currentLocation = location;
    ship.cargoCapacity = 50;
    ship.fuelCapacity = 50;
    ship.currentFuel = 50;

    return ship;
}

SupplyRequest sourceRequest() {
    SupplyRequest request;
    request.missionId = 100;
    request.destination = 3;
    request.resource = "food";
    request.horizonDays = 10;

    return request;
}

void testEarliestArrivalForEqualQuantity() {
    auto galaxy = sourceGalaxy();

    FlightSimulator flights(
        galaxy,
        {sourceShip(1, 1), sourceShip(2, 2)},
        {}
    );

    auto result = SupplySourceSelector::choose(
        flights,
        sourceRequest()
    );

    assert(result.mission.has_value());
    assert(result.mission->origin == 2);
    assert(result.mission->cargoAmount == 10);
    assert(result.spacecraftId == 2);
    assert(result.evaluation->arrivalTime == 1);

    // Selection must not register or execute a mission.
    assert(flights.pendingMissions().empty());

    assert(
        galaxy.getPlanet(2).resources.at("food") == 100
    );

    std::cout
        << "[PASS] Earliest arrival for equal quantity\n";
}

void testLargerDeliveryBeforeEarlierArrival() {
    auto galaxy = sourceGalaxy();

    Route restricted = galaxy.getNeighbors(2).at(0);
    restricted.capacity = 3;

    galaxy.replaceRoute(restricted);

    FlightSimulator flights(
        galaxy,
        {sourceShip(1, 1), sourceShip(2, 2)},
        {}
    );

    auto result = SupplySourceSelector::choose(
        flights,
        sourceRequest()
    );

    assert(result.mission.has_value());
    assert(result.mission->origin == 1);
    assert(result.mission->cargoAmount == 10);
    assert(result.evaluation->arrivalTime == 3);

    std::cout
        << "[PASS] Larger delivery before earlier arrival\n";
}

void testDonorSafetyStock() {
    auto galaxy = sourceGalaxy();

    Planet donor = galaxy.getPlanet(2);
    donor.resources["food"] = 20;

    galaxy.replacePlanetState(donor);

    FlightSimulator flights(
        galaxy,
        {sourceShip(2, 2)},
        {}
    );

    auto request = sourceRequest();
    request.safetyStock = 5;

    auto result = SupplySourceSelector::choose(
        flights,
        request
    );

    assert(result.mission.has_value());
    assert(result.mission->cargoAmount == 5);

    // 20 stock - 10 days of consumption - shipment = 5.
    assert(20 - 10 - result.mission->cargoAmount == 5);

    std::cout << "[PASS] Donor safety stock protected\n";
}

void testLiveRouteReservation() {
    auto galaxy = sourceGalaxy(10);

    Mission existing;
    existing.id = 9;
    existing.origin = 1;
    existing.destination = 4;
    existing.cargoType = "food";
    existing.cargoAmount = 10;
    existing.deadline = 20;

    auto busy = sourceShip(9, 1);
    busy.availabilityTime = 1;

    FlightSimulator flights(
        galaxy,
        {
            sourceShip(1, 1),
            sourceShip(2, 2),
            busy
        },
        {existing}
    );

    auto plan = MissionScheduler::plan(
        galaxy,
        {busy},
        {existing},
        0
    );

    assert(plan.assignments.size() == 1);

    flights.acceptPlan(plan);

    auto result = SupplySourceSelector::choose(
        flights,
        sourceRequest()
    );

    assert(result.mission.has_value());
    assert(result.mission->origin == 2);

    assert(
        flights.routeReservations().at({1, 3}) == 10
    );

    assert(
        flights.stockReservations().at({1, "food"}) == 10
    );

    std::cout << "[PASS] Live route reservations respected\n";
}

void testPendingIncomingIsNotGuaranteedSupply() {
    auto galaxy = sourceGalaxy();

    Mission pending;
    pending.id = 7;
    pending.origin = 1;
    pending.destination = 3;
    pending.cargoType = "food";
    pending.cargoAmount = 10;
    pending.deadline = 3;

    FlightSimulator flights(
        galaxy,
        {sourceShip(2, 2)},
        {pending}
    );

    auto result = SupplySourceSelector::choose(
        flights,
        sourceRequest()
    );

    assert(result.mission.has_value());
    assert(result.mission->origin == 2);

    std::cout
        << "[PASS] Pending incoming is not guaranteed supply\n";
}

void testCandidateBudgetIsReported() {
    auto galaxy = sourceGalaxy();

    FlightSimulator flights(
        galaxy,
        {sourceShip(1, 1), sourceShip(2, 2)},
        {}
    );

    auto request = sourceRequest();
    request.maxCandidateChecks = 1;

    auto result = SupplySourceSelector::choose(
        flights,
        request
    );

    assert(result.candidatesChecked == 1);
    assert(result.candidateBudgetExhausted);
    assert(result.mission.has_value());
    assert(result.mission->origin == 1);

    std::cout << "[PASS] Candidate budget reported\n";
}

void testDuplicateMissionIdIsRejected() {
    auto galaxy = sourceGalaxy();

    Mission existing;
    existing.id = 100;
    existing.origin = 1;
    existing.destination = 3;
    existing.cargoType = "food";
    existing.cargoAmount = 10;
    existing.deadline = 20;

    FlightSimulator flights(
        galaxy,
        {sourceShip(1, 1)},
        {existing}
    );

    bool rejected = false;

    try {
        SupplySourceSelector::choose(
            flights,
            sourceRequest()
        );
    } catch (const std::invalid_argument&) {
        rejected = true;
    }

    assert(rejected);

    std::cout << "[PASS] Duplicate mission ID rejected\n";
}

int main() {
    testEarliestArrivalForEqualQuantity();
    testLargerDeliveryBeforeEarlierArrival();
    testDonorSafetyStock();
    testLiveRouteReservation();
    testPendingIncomingIsNotGuaranteedSupply();
    testCandidateBudgetIsReported();
    testDuplicateMissionIdIsRejected();

    std::cout << "All supply source tests passed!\n";

    return 0;
}