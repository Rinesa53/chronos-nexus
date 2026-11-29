#include "DynamicEventSimulator.h"

#include <cassert>
#include <iostream>

using namespace chronos;

Galaxy transitGalaxy(
    bool alternative = true,
    bool risky = false
) {
    Galaxy galaxy;

    for (int id = 1; id <= 5; ++id) {
        Planet planet{id, "P" + std::to_string(id)};

        planet.resources["food"] = id == 1 ? 100 : 0;
        planet.storageCapacity["food"] = 200;

        galaxy.addPlanet(planet);
    }

    galaxy.addRoute({
        1, 2, 1, 1, 1, 0, 10,
        risky ? 0.5 : 1.0
    });

    galaxy.addRoute({2, 5, 1, 1, 1, 0, 10, 1});
    galaxy.addRoute({5, 3, 1, 1, 1, 0, 10, 1});

    if (alternative) {
        galaxy.addRoute({
            2, 4, 2, 1, 1, 0, 10,
            risky ? 0.7 : 1.0
        });

        galaxy.addRoute({4, 5, 2, 1, 1, 0, 10, 1});
    }

    return galaxy;
}

Spacecraft transitShip(double fuel) {
    Spacecraft ship;
    ship.id = 1;
    ship.name = "Explorer";
    ship.currentLocation = 1;
    ship.cargoCapacity = 10;
    ship.fuelCapacity = 20;
    ship.currentFuel = fuel;

    return ship;
}

Mission transitMission() {
    Mission mission;
    mission.id = 10;
    mission.origin = 1;
    mission.destination = 3;
    mission.cargoType = "food";
    mission.cargoAmount = 10;
    mission.deadline = 20;

    return mission;
}

void runTransitScenario(int scenario) {
    const bool risky = scenario == 3;

    auto galaxy = transitGalaxy(
        scenario != 1,
        risky
    );

    FlightSimulator flights(
        galaxy,
        {transitShip(scenario == 2 ? 3 : 20)},
        {transitMission()}
    );

    ConstructionSimulator construction(flights, 0);

    SchedulerConfig config;

    if (risky) {
        config.minimumReliability = 0.4;
    }

    if (scenario == 4) {
        config.routing.maxStates = 1;
    }

    DynamicEventSimulator simulator(
        construction,
        config
    );

    // Initial planning gets its normal search budget.
    SchedulerConfig initialConfig;
    initialConfig.minimumReliability =
        config.minimumReliability;

    auto plan = MissionScheduler::plan(
        galaxy,
        flights.freeShips(),
        flights.pendingMissions(),
        0,
        initialConfig
    );

    assert(plan.assignments.size() == 1);

    flights.acceptPlan(
        plan,
        initialConfig.minimumReliability
    );

    DynamicEvent event;
    event.id = 1;
    event.time = 0.5;
    event.payload = RouteAvailabilityEvent{
        2, 5, false
    };

    simulator.schedule(event);
    simulator.advanceTo(0.5);

    assert(
        simulator.repairHistory().at(0).deferred == 1
    );

    // The current edge has not finished.
    assert(flights.getShip(1).currentLocation == 1);
    assert(flights.cargoOnboard() == 10);

    simulator.advanceTo(1);

    assert(flights.getShip(1).currentLocation == 2);

    if (scenario == 0) {
        assert(
            flights.statistics().reroutesSucceeded == 1
        );

        assert(flights.routeReservations().size() == 3);

        // This edge belongs to both the old and new path.
        assert(
            flights.routeReservations().at({5, 3}) == 10
        );

        simulator.advanceTo(4);

        assert(
            flights.getMission(10).status
            == MissionStatus::Completed
        );

        assert(
            galaxy.getPlanet(3).resources.at("food") == 10
        );

        assert(flights.getShip(1).currentFuel == 16);
        assert(flights.statistics().resourcesReturned == 0);
    } else {
        assert(
            flights.getMission(10).status
            == MissionStatus::Failed
        );

        assert(flights.statistics().reroutesFailed == 1);

        assert(
            galaxy.getPlanet(2).resources.at("food") == 10
        );

        assert(
            galaxy.getPlanet(3).resources.at("food") == 0
        );

        assert(
            flights.statistics().resourcesReturned == 10
        );

        if (scenario == 4) {
            assert(
                flights.statistics()
                    .rerouteBudgetExhaustions == 1
            );
        }

        simulator.advanceTo(4);
    }

    assert(flights.statistics().resourcesLoaded == 10);

    assert(
        galaxy.getPlanet(1).resources.at("food") == 90
    );

    assert(flights.routeReservations().empty());
    assert(flights.stockReservations().empty());
    assert(flights.planDependencies().size() == 0);
    assert(flights.cargoOnboard() == 0);
}

int main() {
    runTransitScenario(0);
    std::cout
        << "[PASS] Alternative path with shared reserved edge\n";

    runTransitScenario(1);
    std::cout
        << "[PASS] No remaining route unloads safely\n";

    runTransitScenario(2);
    std::cout
        << "[PASS] Remaining fuel limit is respected\n";

    runTransitScenario(3);
    std::cout
        << "[PASS] Reliability includes the traversed prefix\n";

    runTransitScenario(4);
    std::cout
        << "[PASS] Search budget exhaustion is reported\n";

    std::cout << "All in-transit repair tests passed!\n";

    return 0;
}