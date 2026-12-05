#pragma once
#include "FlightSimulator.h"
#include "PreventiveSupplyPlanner.h"
#include <algorithm>
#include <cmath>
#include <optional>
#include <ranges>
#include <string>
#include <tuple>
#include <unordered_set>

namespace chronos {
struct SupplySourceChoice {
    std::optional<Mission> mission;
    std::optional<int> spacecraftId;
    std::optional<MissionEvaluation> evaluation;
    std::size_t candidatesChecked = 0;
    std::size_t routingStatesExplored = 0;
    bool candidateBudgetExhausted = false;
    bool routingBudgetExhausted = false;
    bool routingLabelsPruned = false;
    std::string reason;
};
class SupplySourceSelector {
    static std::optional<std::unordered_set<int>> reachableOrigins(
        const Galaxy& galaxy, const SupplyRequest& request, double deadline, double maximumSpeed) {
        const double minimumLegTime = galaxy.getTravelTimeLowerBound() / maximumSpeed;
        if (!(minimumLegTime > 0) || !std::isfinite(minimumLegTime))
            return std::nullopt;

        // Every actual leg is at least this slow, even on the fastest ship.
        const double maximumWindow = deadline - request.currentTime;
        constexpr std::size_t maxIndexedHops = 32;
        std::size_t hops = 0;
        double optimisticTime = 0;
        while (hops < maxIndexedHops) {
            optimisticTime += minimumLegTime;
            if (optimisticTime > maximumWindow) break;
            ++hops;
        }
        if (hops == maxIndexedHops) return std::nullopt;

        // Following all incoming edges deliberately ignores closures and capacity.
        // This is a superset of the routes that can actually meet the deadline.
        constexpr std::size_t maxIndexedLocations = 4096;
        std::unordered_set<int> reached{request.destination};
        std::vector<int> queue{request.destination};
        std::size_t first = 0;
        for (std::size_t level = 0; level < hops && first < queue.size(); ++level) {
            const std::size_t end = queue.size();
            for (; first < end; ++first) {
                budgetCheckpoint(request.weights.budget);
                for (int origin : galaxy.getIncomingOrigins(queue[first])) {
                    if (!reached.insert(origin).second) continue;
                    if (reached.size() > maxIndexedLocations) return std::nullopt;
                    queue.push_back(origin);
                }
            }
        }
        return reached;
    }

    static bool hasSameRoutingState(const Spacecraft& first, const Spacecraft& second) {
        return std::tie(first.currentLocation, first.cargoCapacity, first.fuelCapacity, first.currentFuel,
                        first.speed, first.reliability, first.availabilityTime, first.operational, first.capabilities)
            == std::tie(second.currentLocation, second.cargoCapacity, second.fuelCapacity, second.currentFuel,
                        second.speed, second.reliability, second.availabilityTime, second.operational, second.capabilities);
    }

public:
    static SupplySourceChoice choose(
        const FlightSimulator& flights, SupplyRequest request
    ) {
        const auto& galaxy = flights.getGalaxy();
        request.currentTime = flights.currentTime();
        request.routing.reservedCargo = &flights.routeReservations();
        request.creditPendingIncoming = false;
        if (request.missionId < 0 || !galaxy.hasPlanet(request.destination)
            || !std::isfinite(request.horizonDays) || request.horizonDays <= 0
            || request.maxCargoRepairs == 0 || request.routing.maxStates == 0
            || request.routing.maxLabelsPerNode == 0 || request.routing.maxLabelsCreated == 0)
            throw std::invalid_argument("Invalid source selection request");
        SchedulerConfig validation;
        validation.weights = request.weights;
        validation.minimumReliability = request.minimumReliability;
        validation.maxCandidateChecks = request.maxCandidateChecks;
        (void)MissionScheduler::plan(galaxy, {}, {}, request.currentTime, validation);
        const auto receiver = ResourcePredictor::predict(galaxy.getPlanet(request.destination),
            request.resource, request.horizonDays, request.safetyStock);
        if (flights.hasMission(request.missionId))
            throw std::invalid_argument("Supply mission ID already exists");
        std::optional<PreventiveSupplyPlanner::Commitments> commitments;
        auto ships = flights.freeShips();
        std::sort(ships.begin(), ships.end(), [](const Spacecraft& a, const Spacecraft& b) {
            return std::tie(a.currentLocation, a.id) < std::tie(b.currentLocation, b.id);
        });
        double maximumSpeed = 0;
        for (const auto& ship : ships) maximumSpeed = std::max(maximumSpeed, ship.speed);
        std::optional<std::unordered_set<int>> reachable;
        SupplySourceChoice result;
        using Score = std::tuple<double, double, double, int, int>;
        std::optional<Score> bestScore;
        const Spacecraft* previousFailure = nullptr;
        for (const auto& ship : ships) {
            budgetCheckpoint(request.weights.budget);
            if (ship.currentLocation == request.destination || ship.cargoCapacity <= 0) continue;
            if (result.candidatesChecked >= request.maxCandidateChecks) {
                result.candidateBudgetExhausted = true;
                break;
            }
            ++result.candidatesChecked;
            // Search inputs and reservations stay fixed while comparing these ships.
            // Reuse only a completed, unpruned failure. The ship still counts against the candidate limit.
            if (previousFailure && hasSameRoutingState(*previousFailure, ship)) {
                ship.validate(galaxy);
                continue;
            }
            previousFailure = nullptr;
            const auto& donor = galaxy.getPlanet(ship.currentLocation);
            auto cap = donor.storageCapacity.find(request.resource);
            const double capacity = cap == donor.storageCapacity.end() ? 0.0 : cap->second;
            if (capacity < request.safetyStock) continue;
            SupplyRequest trial = request;
            trial.source = ship.currentLocation;
            trial.maxCandidateChecks = 1;
            PreventiveSupplyPlanner::validateRequest(galaxy, trial);
            if (!commitments) {
                commitments = PreventiveSupplyPlanner::collectCommitments(
                    galaxy, flights.missionStates() | std::views::values, request, receiver);
                reachable = reachableOrigins(galaxy, request, commitments->deadline, maximumSpeed);
            }
            const bool canReach = !reachable || reachable->contains(ship.currentLocation);
            auto proposal = PreventiveSupplyPlanner::proposeWithCommitments(
                galaxy, std::span<const Spacecraft>(&ship, 1), trial, *commitments, canReach);
            result.routingStatesExplored += proposal.routingStatesExplored;
            result.routingBudgetExhausted |= proposal.routingBudgetExhausted;
            result.routingLabelsPruned |= proposal.routingLabelsPruned;
            if (!proposal.mission) {
                if (!proposal.routingBudgetExhausted && !proposal.routingLabelsPruned)
                    previousFailure = &ship;
                continue;
            }
            const auto& evaluation = *proposal.evaluation;
            const double transport = ship.operatingCost * evaluation.route.totalTime;
            if (!std::isfinite(transport)) continue;
            const double coverage = std::min(1.0, proposal.mission->cargoAmount / proposal.uncoveredNeed);
            const double reliability = evaluation.combinedReliability;
            const double residualShortage = 1 - coverage * reliability;
            const double expectedWaste = coverage * (1 - reliability);
            const double risk = evaluation.route.totalRisk;
            const double loss = 4 * residualShortage + transport / (1 + transport)
                + risk / (1 + risk) + expectedWaste;
            Score score{loss, evaluation.arrivalTime, evaluation.route.totalCost, ship.currentLocation, ship.id};
            if (!bestScore || score < *bestScore) {
                bestScore = score;
                result.mission = std::move(proposal.mission);
                result.spacecraftId = ship.id;
                result.evaluation = std::move(proposal.evaluation);
            }
        }
        result.reason = result.mission
            ? "Best supply proposal among checked candidates"
            : "No feasible supply proposal found within limits";
        return result;
    }
};
}
