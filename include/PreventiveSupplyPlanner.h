#pragma once

#include "MissionEvaluator.h"
#include "ResourcePredictor.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <set>
#include <span>
#include <unordered_map>
#include <unordered_set>
#include <stdexcept>
#include <string>
#include <vector>

namespace chronos {

struct SupplyRequest {
    int missionId = 0;
    int source = 0;
    int destination = 0;
    std::string resource;
    double currentTime = 0;
    double horizonDays = 10;
    double safetyStock = 0;
    double minimumReliability = 0;
    RouteWeights weights;
    RoutingOptions routing;
    std::size_t maxCandidateChecks = 1000;
    std::size_t maxCargoRepairs = 3;
    bool creditPendingIncoming = true;
};

struct SupplyProposal {
    std::optional<Mission> mission;
    std::optional<MissionEvaluation> evaluation;
    double uncoveredNeed = 0;
    std::string reason;
    std::size_t candidateChecks = 0;
    std::size_t routingStatesExplored = 0;
    bool routingBudgetExhausted = false;
    bool routingLabelsPruned = false;
};

class PreventiveSupplyPlanner {

    friend class SupplySourceSelector;

    struct Commitments {
        double deadline;
        double need;
        double incoming;
        std::unordered_map<int, double> outgoing;
    };

    template<class Missions>
    static Commitments collectCommitments(const Galaxy& galaxy,
        const Missions& existingMissions, const SupplyRequest& request, const ResourceForecast& receiver) {
        double timeWindow = request.horizonDays;
        if (receiver.daysUntilSafetyStock && *receiver.daysUntilSafetyStock > 0)
            timeWindow = std::min(timeWindow, *receiver.daysUntilSafetyStock);
        else if (receiver.daysUntilEmpty && *receiver.daysUntilEmpty > 0)
            timeWindow = std::min(timeWindow, *receiver.daysUntilEmpty);
        const double deadline = request.currentTime + timeWindow;
        if (!std::isfinite(deadline))
            throw std::overflow_error("Supply deadline overflow");

        Commitments result{deadline, 0, 0, {}};
        std::unordered_set<int> missionIds;
        missionIds.reserve(existingMissions.size());
        for (const auto& mission : existingMissions) {
            mission.validate(galaxy);
            if (!missionIds.insert(mission.id).second || mission.id == request.missionId)
                throw std::invalid_argument("Duplicate supply mission ID");
            const bool waiting = mission.status == MissionStatus::Pending ||
                                 mission.status == MissionStatus::Assigned;
            const bool active = waiting || mission.status == MissionStatus::InTransit;
            if (!active || mission.cargoType != request.resource || mission.deadline < request.currentTime)
                continue;
            if (mission.destination == request.destination && mission.deadline <= deadline
                && (mission.status != MissionStatus::Pending || request.creditPendingIncoming))
                result.incoming += mission.cargoAmount;
            if (waiting && mission.origin != request.destination)
                result.outgoing[mission.origin] += mission.cargoAmount;
        }
        if (!std::isfinite(result.incoming))
            throw std::overflow_error("Supply commitments overflow");
        result.need = std::max(0.0, receiver.requiredDelivery - result.incoming);
        return result;
    }

    static double roomAtArrival(const Planet& destination,
        const SupplyRequest& request, double arrival, double incoming) {
        auto forecast = ResourcePredictor::predict(destination,
            request.resource, arrival - request.currentTime);
        auto entry = destination.storageCapacity.find(request.resource);
        double capacity = entry == destination.storageCapacity.end() ? 0.0 : entry->second;
        double projectedStock = forecast.stockAtHorizon;
        if (request.weights.timePolicy == TravelTimePolicy::UpperBound)
            projectedStock = std::max(projectedStock, forecast.currentStock);
        return std::max(0.0, capacity - projectedStock - incoming);
    }

    static void validateRequest(const Galaxy& galaxy, const SupplyRequest& request) {
        if (request.missionId < 0 || request.source == request.destination ||
            !galaxy.hasPlanet(request.source) || !galaxy.hasPlanet(request.destination) ||
            !std::isfinite(request.currentTime) || request.currentTime < 0 ||
            !std::isfinite(request.horizonDays) || request.horizonDays <= 0 ||
            !std::isfinite(request.minimumReliability) || request.minimumReliability < 0 ||
            request.minimumReliability > 1 || request.maxCandidateChecks == 0 ||
            request.maxCargoRepairs == 0 || request.routing.maxStates == 0 ||
            request.routing.maxLabelsPerNode == 0 || request.routing.maxLabelsCreated == 0) {
            throw std::invalid_argument("Invalid preventive supply request");
        }
        validateTravelTimePolicy(request.weights.timePolicy);
        for (double weight : {request.weights.distance, request.weights.fuel,
                              request.weights.time, request.weights.risk}) {
            if (!std::isfinite(weight) || weight < 0)
                throw std::invalid_argument("Invalid supply route weights");
        }
    }

    static SupplyProposal proposeWithCommitments(const Galaxy& galaxy,
        std::span<const Spacecraft> ships, const SupplyRequest& request,
        const Commitments& commitments, bool canReach = true) {
        const auto& destination = galaxy.getPlanet(request.destination);
        const auto donor = ResourcePredictor::predict(galaxy.getPlanet(request.source), request.resource,
            request.horizonDays, request.safetyStock);
        const auto held = commitments.outgoing.find(request.source);
        const double outgoing = held == commitments.outgoing.end() ? 0 : held->second;
        if (!std::isfinite(outgoing))
            throw std::overflow_error("Supply commitments overflow");
        const double deadline = commitments.deadline;
        const double incoming = commitments.incoming;

        std::vector<const Spacecraft*> candidates;
        std::set<int> shipIds;
        for (const auto& ship : ships) {
            ship.validate(galaxy);
            if (!shipIds.insert(ship.id).second)
                throw std::invalid_argument("Duplicate spacecraft ID");
            if (ship.operational && ship.currentLocation == request.source && ship.cargoCapacity > 0)
                candidates.push_back(&ship);
        }
        std::sort(candidates.begin(), candidates.end(),
            [](const Spacecraft* a, const Spacecraft* b) { return a->id < b->id; });

        SupplyProposal result;
        const double need = commitments.need;
        result.uncoveredNeed = need;
        double surplus = std::max(0.0, donor.currentStock +
            std::min(0.0, donor.netChangePerDay) * request.horizonDays -
            request.safetyStock - outgoing);
        if (need <= 0) { result.reason = "No uncovered supply requirement"; return result; }
        if (surplus <= 0) { result.reason = "Source has no safe surplus"; return result; }

        for (const Spacecraft* ship : candidates) {
            budgetCheckpoint(request.weights.budget);
            if (result.candidateChecks >= request.maxCandidateChecks) {
                result.reason = "Supply candidate budget exhausted";
                return result;
            }
            ++result.candidateChecks;
            if (!canReach) continue;
            double departure = std::max(request.currentTime, ship->availabilityTime);
            if (departure > deadline) continue;

            // A zero-cargo probe finds a corridor with positive free capacity.
            // This is a search query, not a zero-cargo Mission.
            ConstrainedRouteRequest probe;
            probe.origin = request.source;
            probe.destination = request.destination;
            probe.cargoAmount = 0;
            probe.requirePositiveCapacity = true;
            probe.timeLimit = deadline - departure;
            probe.minimumReliability = request.minimumReliability;
            probe.weights = request.weights;
            probe.reservedCargo = request.routing.reservedCargo;
            probe.dominancePruning = request.routing.dominancePruning;
            probe.maxStates = request.routing.maxStates;
            probe.maxLabelsPerNode = request.routing.maxLabelsPerNode;
            probe.maxLabelsCreated = request.routing.maxLabelsCreated;
            auto search = ConstrainedRouter::find(galaxy, *ship, probe);
            result.routingStatesExplored += search.statesExplored;
            result.routingBudgetExhausted |= search.budgetExhausted;
            result.routingLabelsPruned |= search.labelsPruned;
            if (!search.path.found) continue;

            double arrival = departure + search.path.totalTime;
            double room = roomAtArrival(destination, request, arrival, incoming);
            double quantity = std::min({need, surplus, ship->cargoCapacity, room});
            const auto& path = search.path.path;
            for (std::size_t i = 1; i < path.size(); ++i) {
                const auto& edges = galaxy.getNeighbors(path[i - 1]);
                int target = path[i];
                auto edge = std::find_if(edges.begin(), edges.end(),
                    [target](const Route& e) { return e.to == target; });
                if (edge == edges.end()) throw std::logic_error("Missing supply route edge");
                quantity = std::min(quantity,
                    availableRouteCapacity(*edge, request.routing.reservedCargo));
            }
            if (quantity <= 0) continue;

            Mission mission;
            mission.id = request.missionId;
            mission.origin = request.source;
            mission.destination = request.destination;
            mission.cargoType = request.resource;
            mission.deadline = deadline;
            mission.priority = 10;
            mission.importance = std::max(1, destination.strategicImportance);
            mission.routingPolicy = MissionRoutingPolicy{request.weights.distance, request.weights.fuel,
                request.weights.time, request.weights.risk, request.minimumReliability};
            if (request.resource == "medicine")
                mission.requiredCapabilities = {"cargo", "medical"};

            for (std::size_t repair = 0; repair < request.maxCargoRepairs; ++repair) {
                mission.cargoAmount = quantity;
                auto evaluation = MissionEvaluator::evaluate(galaxy, *ship, mission,
                    request.currentTime, request.weights,
                    request.minimumReliability, request.routing);
                result.routingStatesExplored += evaluation.routingStatesExplored;
                result.routingBudgetExhausted |= evaluation.routingBudgetExhausted;
                result.routingLabelsPruned |= evaluation.routingLabelsPruned;
                if (!evaluation.feasible) break;
                double actualRoom = roomAtArrival(destination, request,
                    evaluation.arrivalTime, incoming);
                if (quantity <= actualRoom) {
                    result.mission = std::move(mission);
                    result.evaluation = std::move(evaluation);
                    result.reason = "Supply mission proposed";
                    return result;
                }
                quantity = std::min(quantity, actualRoom);
                if (quantity <= 0) break;
            }
        }
        result.reason = "No feasible supply candidate found within limits";
        return result;
    }

public:
    static SupplyProposal propose(const Galaxy& galaxy, const std::vector<Spacecraft>& ships,
        const std::vector<Mission>& existingMissions, const SupplyRequest& request) {
        validateRequest(galaxy, request);
        const auto receiver = ResourcePredictor::predict(galaxy.getPlanet(request.destination),
            request.resource, request.horizonDays, request.safetyStock);
        const auto commitments = collectCommitments(galaxy, existingMissions, request, receiver);
        return proposeWithCommitments(galaxy, ships, request, commitments);
    }
};
}
