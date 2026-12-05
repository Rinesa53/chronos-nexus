#pragma once
#include "FlightSimulator.h"
namespace chronos {
struct SimulationMetrics {
    double delivered = 0, shortage = 0, waste = 0, energyConsumed = 0;
    std::size_t completed = 0, failed = 0;
    std::uint64_t graphNodesExplored = 0, statesExplored = 0;
};
inline SimulationMetrics collectSimulationMetrics(const FlightSimulator& flights, const ExecutionBudget& budget) {
    SimulationMetrics result;
    result.delivered = flights.statistics().resourcesDelivered;
    result.shortage = flights.resourceStatistics().shortage;
    result.waste = flights.resourceStatistics().waste + flights.statistics().cargoWaste;
    result.completed = flights.statistics().completedMissions; result.failed = flights.statistics().failedMissions;
    result.graphNodesExplored = budget.nodesExplored; result.statesExplored = budget.statesExplored;
    auto energy = flights.resourceStatisticsByType().find("energy");
    if (energy != flights.resourceStatisticsByType().end()) result.energyConsumed = energy->second.consumed;
    return result;
}
}
