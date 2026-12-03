#pragma once

#include "Galaxy.h"
#include "PlanningTime.h"
#include "ExecutionBudget.h"

#include <cstddef>
#include <vector>

namespace chronos {

struct RouteWeights {
    double distance = 1.0;
    double fuel = 0.0;
    double time = 0.0;
    double risk = 0.0;
    TravelTimePolicy timePolicy = TravelTimePolicy::Expected;
    ExecutionBudget* budget = nullptr;
};

struct PathResult {
    bool found = false;

    double totalCost = 0.0;
    double totalDistance = 0.0;
    double totalFuel = 0.0;
    double totalTime = 0.0;
    double totalRisk = 0.0;
    double totalReliability = 1.0;

    std::vector<int> path;
    std::size_t exploredNodes = 0;
    bool budgetExhausted = false;
    bool optimal = false;
    TravelTimePolicy timePolicy = TravelTimePolicy::Expected;
};

class Dijkstra {
public:
    static PathResult findShortestPath(
        const Galaxy& galaxy,
        int start,
        int destination,
        const RouteWeights& weights = RouteWeights{}
    );
};

}
