#include "ConstrainedRouter.h"
#include <cassert>
#include <iostream>
using namespace chronos;
int main() {
    auto now = ExecutionBudget::Clock::time_point{};
    ExecutionBudget time({5, 0, 0}, [&] { return now; }, [] { return 0; });
    assert(!time.stopRequested());
    now += std::chrono::milliseconds(5);
    assert(time.stopRequested()); assert(time.reason() == BudgetStopReason::Time);
    ExecutionBudget memory({100, 50, 0}, [&] { return now; }, [] { return 60; });
    assert(memory.stopRequested()); assert(memory.reason() == BudgetStopReason::Memory);
    Galaxy galaxy; for (int id : {1, 2, 3}) galaxy.addPlanet({id, "P"});
    galaxy.addRoute({1, 2, 1, 1, 1, 0, 100, 1}); galaxy.addRoute({1, 3, 2, 1, 1, 0, 100, 1});
    ExecutionBudget dijkstra({100, 0, 2}, [&] { return now; }, [] { return 0; });
    RouteWeights weights; weights.budget = &dijkstra;
    auto path = Dijkstra::findShortestPath(galaxy, 1, 2, weights);
    assert(path.found && path.budgetExhausted && !path.optimal);
    assert(path.path == std::vector<int>({1, 2}));
    Spacecraft ship; ship.id = 1; ship.name = "S"; ship.currentLocation = 1;
    ship.cargoCapacity = 20; ship.fuelCapacity = 20; ship.currentFuel = 20;
    ExecutionBudget constrained({100, 0, 2}, [&] { return now; }, [] { return 0; });
    ConstrainedRouteRequest request; request.origin = 1; request.destination = 2;
    request.cargoAmount = 10; request.timeLimit = 10; request.weights.budget = &constrained;
    auto result = ConstrainedRouter::find(galaxy, ship, request);
    assert(result.path.found && result.budgetExhausted && !result.optimal);
    std::cout << "All execution budget tests passed!\n";
}
