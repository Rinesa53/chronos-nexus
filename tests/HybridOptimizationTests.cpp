#include "MissionScheduler.h"
#include <cassert>
#include <iostream>
using namespace chronos;
int main() {
    Galaxy galaxy; Planet source{1, "Earth"}; source.resources["food"] = 10; source.storageCapacity["food"] = 100;
    galaxy.addPlanet(source); galaxy.addPlanet({2, "Mars"});
    galaxy.addRoute({1, 2, 1, 1, 1, 0, 10, 1});
    std::vector<Spacecraft> ships;
    std::vector<Mission> missions;
    for (int id = 1; id <= 3; ++id) {
        Spacecraft ship; ship.id = id; ship.name = "S"; ship.currentLocation = 1;
        ship.cargoCapacity = 20; ship.fuelCapacity = 20; ship.currentFuel = 20; ships.push_back(ship);
        Mission mission; mission.id = id; mission.origin = 1; mission.destination = 2;
        mission.cargoType = "food"; mission.cargoAmount = id == 1 ? 10 : 5; mission.deadline = 10; missions.push_back(mission);
    }
    SchedulerConfig greedy;
    auto first = MissionScheduler::plan(galaxy, ships, missions, 0, greedy);
    assert(first.assignments.size() == 1);
    SchedulerConfig hybrid; hybrid.strategy = SchedulingStrategy::Hybrid;
    auto improved = MissionScheduler::plan(galaxy, ships, missions, 0, hybrid);
    assert(improved.assignments.size() == 2 && improved.hybridPasses == 3);
    hybrid.maxCandidateChecks = 4;
    auto limited = MissionScheduler::plan(galaxy, ships, missions, 0, hybrid);
    assert(limited.candidateChecks <= 4);
    SchedulerConfig meta; meta.strategy = SchedulingStrategy::Adaptive;
    auto chosenSmall = MissionScheduler::plan(galaxy, ships, missions, 0, meta);
    assert(chosenSmall.assignments.size() == 2 && chosenSmall.schedulingAlgorithm == "adaptive:hybrid");
    std::vector<Spacecraft> manyShips;
    for (int id = 1; id <= 20; ++id) { auto ship = ships.at(0); ship.id = id; manyShips.push_back(ship); }
    auto chosenLarge = MissionScheduler::plan(galaxy, manyShips, missions, 0, meta);
    assert(chosenLarge.schedulingAlgorithm == "adaptive:greedy");
    RoutingOptions adaptive; adaptive.mode = RoutingMode::Adaptive;
    auto evaluation = MissionEvaluator::evaluate(galaxy, ships.at(0), missions.at(0), 0, {}, 0, adaptive);
    assert(evaluation.feasible && evaluation.algorithm == "adaptive:dijkstra");
    // Direct cheapest route is fuel-infeasible; the adaptive method must repair it.
    Galaxy fallback; fallback.addPlanet(source); fallback.addPlanet({2, "Mars"}); fallback.addPlanet({3, "Europa"});
    fallback.addRoute({1, 2, 1, 1, 50, 0, 100, 1});
    fallback.addRoute({1, 3, 2, 1, 1, 0, 100, 1}); fallback.addRoute({3, 2, 2, 1, 1, 0, 100, 1});
    auto repaired = MissionEvaluator::evaluate(fallback, ships.at(0), missions.at(0), 0, {}, 0, adaptive);
    assert(repaired.feasible && repaired.algorithm == "adaptive:dijkstra+constraint-repair");
    std::cout << "All hybrid optimization tests passed!\n";
}
