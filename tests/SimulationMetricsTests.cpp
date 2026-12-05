#include "SimulationMetrics.h"
#include <cassert>
#include <iostream>
using namespace chronos;
int main() {
    Galaxy galaxy; Planet p{1,"Earth"}; p.resources["energy"] = 10;
    p.storageCapacity["energy"] = 100; p.consumption["energy"] = 2; galaxy.addPlanet(p);
    FlightSimulator flights(galaxy,{},{}); flights.advanceTo(2);
    ExecutionBudget budget({100,0,0}); budget.nodesExplored = 7; budget.statesExplored = 11;
    auto metrics = collectSimulationMetrics(flights,budget);
    assert(metrics.energyConsumed == 4 && metrics.completed == 0 && metrics.failed == 0);
    assert(metrics.graphNodesExplored == 7 && metrics.statesExplored == 11);
    std::cout << "All simulation metric tests passed!\n";
}
