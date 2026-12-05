#include "Dijkstra.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory_resource>
#include <functional>
#include <queue>
#include <stdexcept>
#include <unordered_map>
#include <utility>
#include <vector>

namespace chronos {

namespace {

bool validWeight(double value) {
    return std::isfinite(value) && value >= 0.0;
}

double calculateCost(
    const Route& route,
    const RouteWeights& weights
) {
    double cost =
        weights.distance * route.distance +
        weights.fuel * route.fuelCost +
        weights.time * planningTravelTime(route, weights.timePolicy) +
        weights.risk * route.risk;

    if (!std::isfinite(cost)) {
        throw std::overflow_error("Route cost is too large");
    }

    return cost;
}

}

PathResult Dijkstra::findShortestPath(
    const Galaxy& galaxy,
    int start,
    int destination,
    const RouteWeights& weights
) {
    if (!galaxy.hasPlanet(start) ||
        !galaxy.hasPlanet(destination)) {
        throw std::invalid_argument(
            "Unknown start or destination planet"
        );
    }

    if (!validWeight(weights.distance) ||
        !validWeight(weights.fuel) ||
        !validWeight(weights.time) ||
        !validWeight(weights.risk)) {
        throw std::invalid_argument(
            "Weights must be finite and non-negative"
        );
    }

    validateTravelTimePolicy(weights.timePolicy);
    PathResult result;
    result.timePolicy = weights.timePolicy;

    using QueueEntry = std::pair<double, int>;

    // Small searches can keep both work containers in one local allocation arena.
    alignas(std::max_align_t) std::byte buffer[2048];
    std::pmr::monotonic_buffer_resource scratch(buffer, sizeof(buffer));
    using Queue = std::priority_queue<QueueEntry, std::pmr::vector<QueueEntry>, std::greater<QueueEntry>>;
    Queue queue(std::greater<QueueEntry>{}, std::pmr::vector<QueueEntry>(&scratch));

    struct ReachedNode {
        double cost;
        const Route* previous;
    };
    std::pmr::unordered_map<int, ReachedNode> reached(&scratch);
    reached.emplace(start, ReachedNode{0.0, nullptr});
    queue.push({0.0, start});

    while (!queue.empty()) {
        if (weights.budget && weights.budget->stopRequested()) {
            result.budgetExhausted = true;
            result.found = reached.contains(destination);
            break;
        }
        auto [currentCost, current] = queue.top();
        queue.pop();

        if (currentCost > reached.at(current).cost) {
            continue;
        }

        ++result.exploredNodes;
        if (weights.budget) { ++weights.budget->nodesExplored; ++weights.budget->statesExplored; }

        if (current == destination) {
            result.found = true;
            result.optimal = true;
            break;
        }

        for (const auto& route : galaxy.getNeighbors(current)) {
            if (weights.budget && weights.budget->stopRequested()) {
                result.budgetExhausted = true;
                result.found = reached.contains(destination);
                break;
            }
            if (!route.available) {
                if (weights.budget) ++weights.budget->candidatesPruned;
                continue;
            }

            double candidate =
                currentCost + calculateCost(route, weights);

            if (!std::isfinite(candidate)) {
                throw std::overflow_error(
                    "Path cost is too large"
                );
            }

            auto [entry, inserted] = reached.try_emplace(route.to, ReachedNode{candidate, &route});
            if (!inserted) {
                if (candidate >= entry->second.cost) continue;
                entry->second = {candidate, &route};
            }
            queue.push({candidate, route.to});
            if (weights.budget) ++weights.budget->labelsCreated;
        }
        if (result.budgetExhausted) break;
    }

    if (!result.found) {
        return result;
    }

    result.totalCost = reached.at(destination).cost;

    int current = destination;
    result.path.push_back(current);

    while (current != start) {
        // The const galaxy keeps its adjacency vectors stable throughout the search.
        const Route& route = *reached.at(current).previous;

        result.totalDistance += route.distance;
        result.totalFuel += route.fuelCost;
        result.totalTime += planningTravelTime(route, weights.timePolicy);
        result.totalRisk += route.risk;
        result.totalReliability *= route.reliability;

        current = route.from;
        result.path.push_back(current);
    }

    std::reverse(result.path.begin(), result.path.end());

    return result;
}

}
