#pragma once

#include "SupplySourceSelector.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace chronos {

struct SupplyCycleReport {
    double time = 0;

    std::size_t policiesChecked = 0;
    std::size_t activeSkipped = 0;
    std::size_t noProposal = 0;

    bool policyBudgetExhausted = false;

    std::size_t candidatesChecked = 0;
    std::size_t routingStatesExplored = 0;

    bool candidateBudgetExhausted = false;
    bool routingBudgetExhausted = false;
    bool routingLabelsPruned = false;

    std::vector<int> createdMissionIds;

    std::vector<std::pair<int, std::string>> errors;
};

class PreventiveSupplyCoordinator {
private:
    struct Policy {
        int id;
        SupplyRequest request;
        std::optional<int> activeMission;
    };

    FlightSimulator& flights;

    std::vector<Policy> policies;
    std::size_t cursor = 0;
    int nextMissionId;

    int unusedMissionId() {
        while (flights.hasMission(nextMissionId)) {
            if (
                nextMissionId
                == std::numeric_limits<int>::max()
            ) {
                throw std::overflow_error(
                    "Supply mission IDs exhausted"
                );
            }

            ++nextMissionId;
        }

        return nextMissionId;
    }

public:
    explicit PreventiveSupplyCoordinator(
        FlightSimulator& simulator,
        int firstMissionId = 1000000
    )
        : flights(simulator),
          nextMissionId(firstMissionId) {
        if (firstMissionId < 0) {
            throw std::invalid_argument(
                "Invalid first supply mission ID"
            );
        }
    }

    PreventiveSupplyCoordinator(
        const PreventiveSupplyCoordinator&
    ) = delete;

    PreventiveSupplyCoordinator& operator=(
        const PreventiveSupplyCoordinator&
    ) = delete;

    FlightSimulator& getFlights() const {
        return flights;
    }

    void addPolicy(int id, SupplyRequest request) {
        if (
            id < 0
            || !flights.getGalaxy().hasPlanet(
                request.destination
            )
            || !std::isfinite(request.horizonDays)
            || request.horizonDays <= 0
            || request.maxCargoRepairs == 0
            || request.routing.maxStates == 0
            || request.routing.maxLabelsPerNode == 0
            || request.routing.maxLabelsCreated == 0
        ) {
            throw std::invalid_argument(
                "Invalid supply policy"
            );
        }

        for (const auto& policy : policies) {
            if (
                policy.id == id
                || (
                    policy.request.destination
                        == request.destination
                    && policy.request.resource
                        == request.resource
                )
            ) {
                throw std::invalid_argument(
                    "Duplicate supply policy"
                );
            }
        }

        SchedulerConfig validation;
        validation.weights = request.weights;

        validation.minimumReliability =
            request.minimumReliability;

        validation.maxCandidateChecks =
            request.maxCandidateChecks;

        (void)MissionScheduler::plan(
            flights.getGalaxy(),
            {},
            {},
            flights.currentTime(),
            validation
        );

        (void)ResourcePredictor::predict(
            flights.getGalaxy().getPlanet(
                request.destination
            ),
            request.resource,
            request.horizonDays,
            request.safetyStock
        );

        request.routing.reservedCargo = nullptr;

        policies.push_back({
            id,
            std::move(request),
            std::nullopt
        });
    }

    SupplyCycleReport runCycle(
        std::size_t maxPolicies = 100
    ) {
        if (maxPolicies == 0) {
            throw std::invalid_argument(
                "Supply policy budget must be positive"
            );
        }

        SupplyCycleReport report;
        report.time = flights.currentTime();

        const std::size_t count = std::min(
            maxPolicies,
            policies.size()
        );

        report.policyBudgetExhausted =
            count < policies.size();

        for (
            std::size_t checked = 0;
            checked < count;
            ++checked
        ) {
            auto& policy = policies[cursor];

            cursor = (cursor + 1) % policies.size();

            ++report.policiesChecked;

            try {
                if (policy.activeMission) {
                    auto status = flights.getMission(
                        *policy.activeMission
                    ).status;

                    if (
                        status == MissionStatus::Pending
                        || status == MissionStatus::Assigned
                        || status == MissionStatus::InTransit
                    ) {
                        ++report.activeSkipped;
                        continue;
                    }

                    policy.activeMission.reset();
                }

                SupplyRequest request = policy.request;
                request.missionId = unusedMissionId();

                auto choice = SupplySourceSelector::choose(
                    flights,
                    request
                );

                report.candidatesChecked +=
                    choice.candidatesChecked;

                report.routingStatesExplored +=
                    choice.routingStatesExplored;

                report.candidateBudgetExhausted |=
                    choice.candidateBudgetExhausted;

                report.routingBudgetExhausted |=
                    choice.routingBudgetExhausted;

                report.routingLabelsPruned |=
                    choice.routingLabelsPruned;

                if (!choice.mission) {
                    ++report.noProposal;
                    continue;
                }

                if (
                    !choice.spacecraftId
                    || !choice.evaluation
                ) {
                    throw std::logic_error(
                        "Incomplete supply choice"
                    );
                }

                MissionAssignment assignment{
                    choice.mission->id,
                    *choice.spacecraftId,
                    0,
                    *choice.evaluation
                };

                const auto& ship = flights.getShip(
                    *choice.spacecraftId
                );

                assignment.operatingCost =
                    ship.operatingCost
                    * (
                        assignment.evaluation.arrivalTime
                        - assignment.evaluation.departureTime
                    );

                if (
                    !std::isfinite(
                        assignment.operatingCost
                    )
                ) {
                    throw std::overflow_error(
                        "Supply operating cost overflow"
                    );
                }

                flights.addAndAcceptMission(
                    *choice.mission,
                    assignment,
                    request.minimumReliability
                );

                policy.activeMission =
                    choice.mission->id;

                report.createdMissionIds.push_back(
                    choice.mission->id
                );
            } catch (const std::invalid_argument& error) {
                report.errors.emplace_back(
                    policy.id,
                    error.what()
                );
            } catch (const std::out_of_range& error) {
                report.errors.emplace_back(
                    policy.id,
                    error.what()
                );
            } catch (const std::overflow_error& error) {
                report.errors.emplace_back(
                    policy.id,
                    error.what()
                );
            }
        }

        return report;
    }
};

}