#pragma once

#include "FlightSimulator.h"
#include "PreventiveSupplyPlanner.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>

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
public:
    static SupplySourceChoice choose(
        const FlightSimulator& flights,
        SupplyRequest request
    ) {
        const auto& galaxy = flights.getGalaxy();

        request.currentTime = flights.currentTime();

        request.routing.reservedCargo =
            &flights.routeReservations();

        request.creditPendingIncoming = false;

        if (
            request.missionId < 0
            || !galaxy.hasPlanet(request.destination)
            || !std::isfinite(request.horizonDays)
            || request.horizonDays <= 0
            || request.maxCargoRepairs == 0
            || request.routing.maxStates == 0
            || request.routing.maxLabelsPerNode == 0
            || request.routing.maxLabelsCreated == 0
        ) {
            throw std::invalid_argument(
                "Invalid source selection request"
            );
        }

        SchedulerConfig validation;
        validation.weights = request.weights;

        validation.minimumReliability =
            request.minimumReliability;

        validation.maxCandidateChecks =
            request.maxCandidateChecks;

        (void)MissionScheduler::plan(
            galaxy,
            {},
            {},
            request.currentTime,
            validation
        );

        (void)ResourcePredictor::predict(
            galaxy.getPlanet(request.destination),
            request.resource,
            request.horizonDays,
            request.safetyStock
        );

        auto existing = flights.missionSnapshot();

        for (const auto& mission : existing) {
            if (mission.id == request.missionId) {
                throw std::invalid_argument(
                    "Supply mission ID already exists"
                );
            }
        }

        auto ships = flights.freeShips();

        std::sort(
            ships.begin(),
            ships.end(),
            [](const Spacecraft& a, const Spacecraft& b) {
                return std::tie(a.currentLocation, a.id)
                    < std::tie(b.currentLocation, b.id);
            }
        );

        SupplySourceChoice result;

        using Score = std::tuple<
            double,
            double,
            double,
            int,
            int
        >;

        std::optional<Score> bestScore;

        for (const auto& ship : ships) {
            if (
                ship.currentLocation == request.destination
                || ship.cargoCapacity <= 0
            ) {
                continue;
            }

            if (
                result.candidatesChecked
                >= request.maxCandidateChecks
            ) {
                result.candidateBudgetExhausted = true;
                break;
            }

            ++result.candidatesChecked;

            const auto& donor = galaxy.getPlanet(
                ship.currentLocation
            );

            auto cap = donor.storageCapacity.find(
                request.resource
            );

            const double capacity =
                cap == donor.storageCapacity.end()
                    ? 0.0
                    : cap->second;

            if (capacity < request.safetyStock) {
                continue;
            }

            SupplyRequest trial = request;
            trial.source = ship.currentLocation;
            trial.maxCandidateChecks = 1;

            auto proposal = PreventiveSupplyPlanner::propose(
                galaxy,
                {ship},
                existing,
                trial
            );

            result.routingStatesExplored +=
                proposal.routingStatesExplored;

            result.routingBudgetExhausted |=
                proposal.routingBudgetExhausted;

            result.routingLabelsPruned |=
                proposal.routingLabelsPruned;

            if (!proposal.mission) {
                continue;
            }

            auto evaluation = MissionEvaluator::evaluate(
                galaxy,
                ship,
                *proposal.mission,
                request.currentTime,
                request.weights,
                request.minimumReliability,
                request.routing
            );

            result.routingStatesExplored +=
                evaluation.routingStatesExplored;

            result.routingBudgetExhausted |=
                evaluation.routingBudgetExhausted;

            result.routingLabelsPruned |=
                evaluation.routingLabelsPruned;

            if (!evaluation.feasible) {
                continue;
            }

            Score score{
                -proposal.mission->cargoAmount,
                evaluation.arrivalTime,
                evaluation.route.totalCost,
                ship.currentLocation,
                ship.id
            };

            if (!bestScore || score < *bestScore) {
                bestScore = score;

                result.mission = *proposal.mission;
                result.spacecraftId = ship.id;
                result.evaluation = std::move(evaluation);
            }
        }

        result.reason = result.mission
            ? "Best supply proposal among checked candidates"
            : "No feasible supply proposal found within limits";

        return result;
    }
};

}