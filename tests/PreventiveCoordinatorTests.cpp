#include "CivilizationSimulator.h"

#include <cassert>
#include <iostream>

using namespace chronos;

Galaxy policyGalaxy() {
    Galaxy galaxy;

    Planet source{1, "Earth"};
    source.resources["food"] = 100;
    source.storageCapacity["food"] = 200;
    source.consumption["food"] = 1;

    Planet target{2, "Mars"};
    target.resources["food"] = 10;
    target.storageCapacity["food"] = 100;
    target.consumption["food"] = 2;

    galaxy.addPlanet(source);
    galaxy.addPlanet(target);

    galaxy.addRoute({
        1, 2, 1, 1, 1, 0, 100, 1
    });

    return galaxy;
}

Spacecraft policyShip(int id = 1) {
    Spacecraft ship;
    ship.id = id;
    ship.name = "Supplier";
    ship.currentLocation = 1;
    ship.cargoCapacity = 50;
    ship.fuelCapacity = 50;
    ship.currentFuel = 50;

    return ship;
}

SupplyRequest policyRequest() {
    SupplyRequest request;
    request.destination = 2;
    request.resource = "food";
    request.horizonDays = 10;

    return request;
}

void testOneActiveMissionPerPolicy() {
    auto galaxy = policyGalaxy();

    FlightSimulator flights(
        galaxy,
        {policyShip()},
        {}
    );

    PreventiveSupplyCoordinator coordinator(
        flights,
        1000
    );

    coordinator.addPolicy(1, policyRequest());

    auto first = coordinator.runCycle();

    assert(first.createdMissionIds.size() == 1);
    assert(first.createdMissionIds.at(0) == 1000);

    assert(
        flights.getMission(1000).status
        == MissionStatus::Assigned
    );

    auto second = coordinator.runCycle();

    assert(second.createdMissionIds.empty());
    assert(second.activeSkipped == 1);
    assert(flights.missionSnapshot().size() == 1);

    assert(
        flights.stockReservations().at({1, "food"})
        == 10
    );

    assert(
        galaxy.getPlanet(1).resources.at("food") == 100
    );

    std::cout << "[PASS] One active mission per policy\n";
}

void testAutomaticSupplyExecution() {
    auto galaxy = policyGalaxy();

    FlightSimulator flights(
        galaxy,
        {policyShip()},
        {}
    );

    ConstructionSimulator construction(flights, 0);
    DynamicEventSimulator events(construction);

    PreventiveSupplyCoordinator supplies(
        flights,
        1000
    );

    supplies.addPolicy(1, policyRequest());

    CivilizationSimulator simulator(events);
    simulator.setSupplyCoordinator(supplies);

    simulator.advanceTo(1);

    assert(
        flights.getMission(1000).status
        == MissionStatus::Completed
    );

    assert(flights.statistics().resourcesLoaded == 10);

    assert(
        galaxy.getPlanet(2).resources.at("food") == 18
    );

    assert(!simulator.supplyHistory().empty());

    assert(
        simulator.supplyHistory().at(0)
            .createdMissionIds.size() == 1
    );

    std::cout << "[PASS] Automatic supply execution\n";
}

void testRejectedAdmissionLeavesNoMission() {
    auto galaxy = policyGalaxy();

    FlightSimulator flights(
        galaxy,
        {policyShip()},
        {}
    );

    auto request = policyRequest();
    request.missionId = 1000;

    auto choice = SupplySourceSelector::choose(
        flights,
        request
    );

    assert(choice.mission.has_value());

    MissionAssignment assignment{
        1000,
        *choice.spacecraftId,
        0,
        *choice.evaluation
    };

    galaxy.setRouteAvailability(1, 2, false);

    bool rejected = false;

    try {
        flights.addAndAcceptMission(
            *choice.mission,
            assignment
        );
    } catch (const std::invalid_argument&) {
        rejected = true;
    }

    assert(rejected);
    assert(!flights.hasMission(1000));
    assert(!flights.isBusy(1));
    assert(flights.routeReservations().empty());
    assert(flights.stockReservations().empty());
    assert(flights.planDependencies().size() == 0);

    std::cout
        << "[PASS] Rejected admission leaves no mission\n";
}

void testIdCollisionIsSkipped() {
    auto galaxy = policyGalaxy();

    Mission existing;
    existing.id = 1000;
    existing.origin = 1;
    existing.destination = 2;
    existing.cargoType = "food";
    existing.cargoAmount = 1;
    existing.deadline = 20;

    FlightSimulator flights(
        galaxy,
        {policyShip()},
        {existing}
    );

    PreventiveSupplyCoordinator coordinator(
        flights,
        1000
    );

    coordinator.addPolicy(1, policyRequest());

    auto report = coordinator.runCycle();

    assert(report.createdMissionIds.size() == 1);
    assert(report.createdMissionIds.at(0) == 1001);

    assert(
        flights.getMission(1000).status
        == MissionStatus::Pending
    );

    std::cout << "[PASS] Existing mission ID skipped\n";
}

void testCommittedIncomingCoversDemand() {
    auto galaxy = policyGalaxy();

    Mission incoming;
    incoming.id = 7;
    incoming.origin = 1;
    incoming.destination = 2;
    incoming.cargoType = "food";
    incoming.cargoAmount = 10;
    incoming.deadline = 5;

    auto busy = policyShip(1);
    busy.availabilityTime = 2;

    FlightSimulator flights(
        galaxy,
        {busy, policyShip(2)},
        {incoming}
    );

    auto plan = MissionScheduler::plan(
        galaxy,
        {busy},
        {incoming},
        0
    );

    assert(plan.assignments.size() == 1);

    flights.acceptPlan(plan);

    PreventiveSupplyCoordinator coordinator(
        flights,
        1000
    );

    coordinator.addPolicy(1, policyRequest());

    auto report = coordinator.runCycle();

    assert(report.createdMissionIds.empty());
    assert(report.noProposal == 1);
    assert(flights.missionSnapshot().size() == 1);

    std::cout
        << "[PASS] Committed incoming covers demand\n";
}

void testDuplicatePolicyRejected() {
    auto galaxy = policyGalaxy();

    FlightSimulator flights(
        galaxy,
        {policyShip()},
        {}
    );

    PreventiveSupplyCoordinator coordinator(flights);

    coordinator.addPolicy(1, policyRequest());

    bool rejected = false;

    try {
        coordinator.addPolicy(2, policyRequest());
    } catch (const std::invalid_argument&) {
        rejected = true;
    }

    assert(rejected);

    std::cout
        << "[PASS] Duplicate destination-resource policy rejected\n";
}

void testPolicyBudgetRotates() {
    auto galaxy = policyGalaxy();

    FlightSimulator flights(
        galaxy,
        {policyShip()},
        {}
    );

    PreventiveSupplyCoordinator coordinator(
        flights,
        1000
    );

    coordinator.addPolicy(1, policyRequest());

    auto secondPolicy = policyRequest();
    secondPolicy.destination = 1;

    coordinator.addPolicy(2, secondPolicy);

    auto first = coordinator.runCycle(1);

    assert(first.policiesChecked == 1);
    assert(first.policyBudgetExhausted);
    assert(first.createdMissionIds.size() == 1);

    auto second = coordinator.runCycle(1);

    assert(second.policiesChecked == 1);
    assert(second.activeSkipped == 0);
    assert(second.noProposal == 1);

    auto third = coordinator.runCycle(1);

    assert(third.activeSkipped == 1);

    std::cout << "[PASS] Policy budget rotates fairly\n";
}

void testCompetingColoniesPrioritizeEarlierShortage() {
    auto galaxy = policyGalaxy();
    Planet source = galaxy.getPlanet(1);
    source.resources["food"] = 23;
    galaxy.replacePlanetState(source);
    Planet urgent = galaxy.getPlanet(2);
    urgent.id = 3;
    urgent.name = "Urgent colony";
    urgent.resources["food"] = 4;
    galaxy.addPlanet(urgent);
    galaxy.addRoute({1, 3, 1, 1, 1, 0, 100, 1});

    FlightSimulator flights(galaxy, {policyShip(1), policyShip(2)}, {});
    PreventiveSupplyCoordinator coordinator(flights, 1000);
    coordinator.addPolicy(1, policyRequest());
    auto urgentRequest = policyRequest();
    urgentRequest.destination = 3;
    coordinator.addPolicy(2, urgentRequest);

    const auto report = coordinator.runCycle();
    assert(report.createdMissionIds.size() == 1);
    const auto& mission = flights.getMission(report.createdMissionIds.front());
    assert(mission.destination == 3);
    assert(mission.cargoAmount == 13);
    assert(flights.stockReservations().at({1, "food"}) == 13);
    assert(report.noProposal == 1);
}

void testDiscoveryAfterNewDemandAtKnownPlanet() {
    auto galaxy = policyGalaxy();
    Planet target = galaxy.getPlanet(2);
    target.consumption["food"] = 0;
    galaxy.replacePlanetState(target);
    FlightSimulator flights(galaxy, {policyShip()}, {});
    ConstructionSimulator construction(flights, 0);
    DynamicEventSimulator events(construction);
    PreventiveSupplyCoordinator supplies(flights, 1000);
    supplies.enableDiscovery({"food"}, policyRequest());
    CivilizationSimulator simulator(events);
    simulator.setSupplyCoordinator(supplies);

    events.schedule({1, 1, "New food demand", ResourceRateChangeEvent{2, "food", 0, 2}});
    simulator.advanceTo(2);
    assert(simulator.supplyHistory().front().createdMissionIds.empty());
    assert(flights.getMission(1000).destination == 2);
    assert(flights.getMission(1000).status == MissionStatus::Completed);
}

int main() {
    testCompetingColoniesPrioritizeEarlierShortage();
    testDiscoveryAfterNewDemandAtKnownPlanet();
    testOneActiveMissionPerPolicy();
    testAutomaticSupplyExecution();
    testRejectedAdmissionLeavesNoMission();
    testIdCollisionIsSkipped();
    testCommittedIncomingCoversDemand();
    testDuplicatePolicyRejected();
    testPolicyBudgetRotates();

    std::cout
        << "All preventive coordinator tests passed!\n";

    return 0;
}