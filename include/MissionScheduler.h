#pragma once

#include "MissionEvaluator.h"
#include "StockReservations.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <map>
#include <unordered_map>
#include <unordered_set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace chronos {

enum class SchedulingStrategy { Greedy, Hybrid, Adaptive };
enum class MissionOrdering { Priority, SmallCargo, ValueDensity };

struct SchedulerConfig {
    RouteWeights weights;
    RoutingOptions routing;
    double minimumReliability = 0.0;
    std::size_t maxCandidateChecks = 100000;
    const StockReservations* reservedStock = nullptr;
    bool groupByOrigin = true;
    bool incrementalReplanning = true;
    SchedulingStrategy strategy = SchedulingStrategy::Greedy;
    std::size_t hybridPasses = 3;
    MissionOrdering ordering = MissionOrdering::Priority;
};

struct MissionAssignment {
    int missionId;
    int spacecraftId;
    double operatingCost;
    MissionEvaluation evaluation;
};

struct UnassignedMission {
    int missionId;
    std::string reason;
};

struct ScheduleResult {
    std::vector<MissionAssignment> assignments;
    std::vector<UnassignedMission> unassigned;
    std::size_t candidateChecks = 0;
    bool budgetExhausted = false;
    std::size_t hybridPasses = 0;
    std::string schedulingAlgorithm = "greedy";
};

class MissionScheduler {
    using Reservations = RouteReservations;

    static bool hasCapacity(
        const Galaxy& galaxy,
        const PathResult& path,
        double amount,
        const Reservations& reserved
    ) {
        for (std::size_t i = 1; i < path.path.size(); ++i) {
            int from = path.path[i - 1];
            int to = path.path[i];
            const auto& neighbors = galaxy.getNeighbors(from);
            auto edge = std::find_if(
                neighbors.begin(), neighbors.end(),
                [to](const Route& route) { return route.to == to; }
            );
            if (edge == neighbors.end()) {
                throw std::logic_error("Missing scheduled route");
            }
            auto entry = reserved.find({from, to});
            double used = entry == reserved.end() ? 0.0 : entry->second;
            if (used + amount > edge->capacity) {
                return false;
            }
        }
        return true;
    }

public:
    static ScheduleResult planGreedy(
        const Galaxy& galaxy,
        const std::vector<Spacecraft>& ships,
        const std::vector<Mission>& missions,
        double currentTime,
        const SchedulerConfig& config = SchedulerConfig{}
    ) {
        validateTravelTimePolicy(config.weights.timePolicy);
        if (!std::isfinite(currentTime) || currentTime < 0.0 ||
            !std::isfinite(config.minimumReliability) ||
            config.minimumReliability < 0.0 ||
            config.minimumReliability > 1.0 ||
            config.maxCandidateChecks == 0) {
            throw std::invalid_argument("Invalid scheduler configuration");
        }
        for (double weight : {config.weights.distance, config.weights.fuel,
                              config.weights.time, config.weights.risk}) {
            if (!std::isfinite(weight) || weight < 0.0) {
                throw std::invalid_argument("Invalid route weight");
            }
        }

        std::unordered_set<int> shipIds;
        shipIds.reserve(ships.size());
        std::unordered_map<int, std::vector<const Spacecraft*>> shipsAtOrigin;
        std::vector<const Spacecraft*> allShipPointers;
        for (const auto& ship : ships) {
            budgetCheckpoint(config.weights.budget);
            ship.validate(galaxy);
            if (config.groupByOrigin) shipsAtOrigin[ship.currentLocation].push_back(&ship);
            else allShipPointers.push_back(&ship);
            if (!shipIds.insert(ship.id).second) {
                throw std::invalid_argument("Duplicate spacecraft ID");
            }
        }

        std::unordered_set<int> missionIds;
        missionIds.reserve(missions.size());
        std::vector<const Mission*> pending;
        for (const auto& mission : missions) {
            budgetCheckpoint(config.weights.budget);
            mission.validate(galaxy);
            if (!missionIds.insert(mission.id).second) {
                throw std::invalid_argument("Duplicate mission ID");
            }
            if (mission.status == MissionStatus::Pending) {
                pending.push_back(&mission);
            }
        }

        std::sort(pending.begin(), pending.end(),
            [&config](const Mission* a, const Mission* b) {
                if (a->priority != b->priority)
                    return a->priority > b->priority;
                if (config.ordering == MissionOrdering::ValueDensity) {
                    double av = static_cast<double>(a->importance) / a->cargoAmount;
                    double bv = static_cast<double>(b->importance) / b->cargoAmount;
                    if (av != bv) return av > bv;
                }
                if (a->importance != b->importance)
                    return a->importance > b->importance;
                if (config.ordering == MissionOrdering::SmallCargo && a->cargoAmount != b->cargoAmount)
                    return a->cargoAmount < b->cargoAmount;
                if (a->deadline != b->deadline)
                    return a->deadline < b->deadline;
                return a->id < b->id;
            });

        ScheduleResult result;
        std::unordered_set<int> usedShips;
        Reservations reserved;
        if (config.routing.reservedCargo != nullptr) {
            reserved = *config.routing.reservedCargo;
        }
        StockReservations allocated;
        if (config.reservedStock != nullptr) {
            for (const auto& [key, held] : *config.reservedStock) {
                if (!galaxy.hasPlanet(key.first) || key.second.empty()
                    || !std::isfinite(held) || held < 0) {
                    throw std::invalid_argument("Invalid existing stock reservation");
                }
            }
            allocated = *config.reservedStock;
        }

        const std::vector<const Spacecraft*> noCandidates;
        for (const Mission* mission : pending) {
            if (config.weights.budget && config.weights.budget->stopRequested()) {
                result.budgetExhausted = true;
                result.unassigned.push_back({mission->id, "Global execution budget exhausted"});
                continue;
            }
            auto resourceKey = std::make_pair(
                mission->origin, mission->cargoType
            );
            const auto& inventory = galaxy.getPlanet(mission->origin).resources;
            auto stockEntry = inventory.find(mission->cargoType);
            double stock = stockEntry == inventory.end() ? 0.0 : stockEntry->second;
            if (!std::isfinite(stock) || stock < 0.0) {
                throw std::invalid_argument("Invalid source inventory");
            }
            if (mission->cargoAmount > stock - allocated[resourceKey]) {
                result.unassigned.push_back({mission->id, "Insufficient source inventory"});
                continue;
            }

            const Spacecraft* bestShip = nullptr;
            MissionEvaluation bestEvaluation;
            double bestCost = std::numeric_limits<double>::infinity();

            const auto atOrigin = shipsAtOrigin.find(mission->origin);
            const auto& local = atOrigin == shipsAtOrigin.end() ? noCandidates : atOrigin->second;
            const auto& candidates = config.groupByOrigin ? local : allShipPointers;
            if (config.weights.budget && config.groupByOrigin)
                config.weights.budget->schedulingCandidatesPruned += ships.size() - candidates.size();
            for (const Spacecraft* shipPointer : candidates) {
                const auto& ship = *shipPointer;
                if (config.weights.budget && config.weights.budget->stopRequested()) {
                    result.budgetExhausted = true;
                    break;
                }
                if (usedShips.contains(ship.id))
                    continue;
                if (result.candidateChecks >= config.maxCandidateChecks)
                    break;
                ++result.candidateChecks;
                if (config.weights.budget) ++config.weights.budget->candidatesEvaluated;

                RoutingOptions routing = config.routing;
                routing.reservedCargo = &reserved;

                auto evaluation = MissionEvaluator::evaluate(
                    galaxy, ship, *mission, currentTime,
                    config.weights, config.minimumReliability, routing
                );
                if (!evaluation.feasible ||
                    !hasCapacity(galaxy, evaluation.route,
                                 mission->cargoAmount, reserved)) {
                    continue;
                }
                double cost = ship.operatingCost * evaluation.route.totalTime;
                if (!std::isfinite(cost))
                    continue;

                if (bestShip == nullptr || cost < bestCost ||
                    (cost == bestCost && ship.id < bestShip->id)) {
                    bestShip = &ship;
                    bestCost = cost;
                    bestEvaluation = std::move(evaluation);
                }
            }

            if (bestShip == nullptr) {
                result.unassigned.push_back({mission->id,
                    result.candidateChecks >= config.maxCandidateChecks
                        ? "Candidate budget exhausted"
                        : "No feasible candidate found by current routing"});
                continue;
            }

            usedShips.insert(bestShip->id);
            allocated[resourceKey] += mission->cargoAmount;
            const auto& path = bestEvaluation.route.path;
            for (std::size_t i = 1; i < path.size(); ++i) {
                reserved[{path[i - 1], path[i]}] += mission->cargoAmount;
            }
            result.assignments.push_back({
                mission->id, bestShip->id, bestCost, std::move(bestEvaluation)
            });
        }
        return result;
    }

    static ScheduleResult plan(
        const Galaxy& galaxy,
        const std::vector<Spacecraft>& ships,
        const std::vector<Mission>& missions,
        double currentTime,
        const SchedulerConfig& config = SchedulerConfig{}
    ) {
        if (config.maxCandidateChecks == 0) throw std::invalid_argument("Invalid candidate budget");
        if (config.strategy == SchedulingStrategy::Adaptive) {
            SchedulerConfig chosen = config;
            const bool enoughTime = !config.weights.budget || config.weights.budget->remainingMilliseconds() >= 10;
            const bool small = !missions.empty() && !ships.empty() && missions.size() <= 16 && ships.size() <= 16;
            chosen.strategy = small && enoughTime ? SchedulingStrategy::Hybrid : SchedulingStrategy::Greedy;
            auto result = plan(galaxy, ships, missions, currentTime, chosen);
            result.schedulingAlgorithm = chosen.strategy == SchedulingStrategy::Hybrid
                ? "adaptive:hybrid" : "adaptive:greedy";
            return result;
        }
        if (config.strategy == SchedulingStrategy::Greedy)
            return planGreedy(galaxy, ships, missions, currentTime, config);
        if (config.strategy != SchedulingStrategy::Hybrid || config.hybridPasses == 0)
            throw std::invalid_argument("Invalid scheduling strategy");
        std::map<int, double> values;
        for (const auto& mission : missions) {
            budgetCheckpoint(config.weights.budget);
            values[mission.id] = static_cast<double>(std::max(1.0, mission.importance))
                * (1.0 + std::max(0, mission.priority));
        }
        ScheduleResult best;
        double bestValue = -1, bestCost = std::numeric_limits<double>::infinity();
        std::size_t spent = 0, passes = 0;
        for (std::size_t pass = 0; pass < std::min<std::size_t>(3, config.hybridPasses); ++pass) {
            if ((config.weights.budget && config.weights.budget->stopRequested())
                || spent >= config.maxCandidateChecks) { best.budgetExhausted = true; break; }
            SchedulerConfig trial = config;
            trial.strategy = SchedulingStrategy::Greedy;
            trial.maxCandidateChecks = config.maxCandidateChecks - spent;
            trial.ordering = pass == 0 ? MissionOrdering::Priority
                : (pass == 1 ? MissionOrdering::SmallCargo : MissionOrdering::ValueDensity);
            ScheduleResult candidate;
            try { candidate = planGreedy(galaxy, ships, missions, currentTime, trial); }
            catch (const BudgetStopped&) { best.budgetExhausted = true; break; }
            spent += candidate.candidateChecks;
            ++passes;
            double value = 0, cost = 0;
            for (const auto& assignment : candidate.assignments) {
                value += values.at(assignment.missionId);
                cost += assignment.operatingCost;
            }
            if (value > bestValue || (value == bestValue && cost < bestCost)) {
                bestValue = value; bestCost = cost; best = std::move(candidate);
            }
        }
        best.candidateChecks = spent;
        best.hybridPasses = passes;
        best.schedulingAlgorithm = "hybrid:priority+small-cargo+value-density";
        if (config.weights.budget && config.weights.budget->stopRequested()) best.budgetExhausted = true;
        return best;
    }
};

}
