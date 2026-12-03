#pragma once
#include "SupplySourceSelector.h"
#include <limits>
#include <optional>
#include <set>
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
    struct Policy {
        int id;
        SupplyRequest request;
        std::optional<int> activeMission;
    };
    FlightSimulator& flights;
    std::vector<Policy> policies;
    std::size_t cursor = 0;
    int nextMissionId;
    std::set<int> policyIds, knownLocations;
    std::set<std::pair<int, std::string>> policyKeys;
    std::vector<std::string> discoveryResources;
    SupplyRequest discoveryTemplate;
    std::size_t discoveredPlanetCount = static_cast<std::size_t>(-1);
    int nextPolicyId = 10000000;
    void refreshDiscovery() {
        if (discoveryResources.empty() || discoveredPlanetCount == flights.getGalaxy().getPlanetCount()) return;
        std::vector<int> ids;
        for (const auto& entry : flights.getGalaxy().getPlanets())
            if (!knownLocations.contains(entry.first)) ids.push_back(entry.first);
        std::sort(ids.begin(), ids.end());
        for (int id : ids) {
            budgetCheckpoint(discoveryTemplate.weights.budget);
            const auto& planet = flights.getGalaxy().getPlanet(id);
            for (const auto& resource : discoveryResources) {
                auto rate = planet.consumption.find(resource);
                if (rate == planet.consumption.end() || rate->second <= 0 || policyKeys.contains({id, resource})) continue;
                while (policyIds.contains(nextPolicyId)) {
                    if (nextPolicyId == std::numeric_limits<int>::max()) throw std::overflow_error("Supply policy IDs exhausted");
                    ++nextPolicyId;
                }
                auto request = discoveryTemplate;
                request.destination = id; request.resource = resource;
                addPolicy(nextPolicyId, request);
            }
            knownLocations.insert(id);
        }
        discoveredPlanetCount = flights.getGalaxy().getPlanetCount();
    }

    int unusedMissionId() {
        while (flights.hasMission(nextMissionId)) {
            if (nextMissionId == std::numeric_limits<int>::max())
                throw std::overflow_error("Supply mission IDs exhausted");
            ++nextMissionId;
        }
        return nextMissionId;
    }
public:
    explicit PreventiveSupplyCoordinator(FlightSimulator& simulator, int firstMissionId = 1000000)
        : flights(simulator), nextMissionId(firstMissionId) {
        if (firstMissionId < 0)
            throw std::invalid_argument("Invalid first supply mission ID");
    }
    PreventiveSupplyCoordinator(const PreventiveSupplyCoordinator&) = delete;
    PreventiveSupplyCoordinator& operator=(const PreventiveSupplyCoordinator&) = delete;
    FlightSimulator& getFlights() const { return flights; }
    void addPolicy(int id, SupplyRequest request) {
        if (id < 0 || !flights.getGalaxy().hasPlanet(request.destination)
            || !std::isfinite(request.horizonDays) || request.horizonDays <= 0
            || request.maxCargoRepairs == 0 || request.routing.maxStates == 0
            || request.routing.maxLabelsPerNode == 0 || request.routing.maxLabelsCreated == 0)
            throw std::invalid_argument("Invalid supply policy");
        if (policyIds.contains(id) || policyKeys.contains({request.destination, request.resource}))
            throw std::invalid_argument("Duplicate supply policy");
        SchedulerConfig validation;
        validation.weights = request.weights;
        validation.minimumReliability = request.minimumReliability;
        validation.maxCandidateChecks = request.maxCandidateChecks;
        (void)MissionScheduler::plan(flights.getGalaxy(), {}, {}, flights.currentTime(), validation);
        (void)ResourcePredictor::predict(flights.getGalaxy().getPlanet(request.destination),
            request.resource, request.horizonDays, request.safetyStock);
        request.routing.reservedCargo = nullptr;
        policyIds.insert(id);
        policyKeys.insert({request.destination, request.resource});
        policies.push_back({id, std::move(request), std::nullopt});
    }
    void enableDiscovery(std::vector<std::string> resources, SupplyRequest request) {
        discoveryResources = std::move(resources);
        discoveryTemplate = request;
        discoveryTemplate.routing.reservedCargo = nullptr;
        discoveredPlanetCount = static_cast<std::size_t>(-1);
    }
    SupplyCycleReport runCycle(std::size_t maxPolicies = 100) {
        if (maxPolicies == 0)
            throw std::invalid_argument("Supply policy budget must be positive");
        refreshDiscovery();
        SupplyCycleReport report;
        report.time = flights.currentTime();
        const std::size_t count = std::min(maxPolicies, policies.size());
        report.policyBudgetExhausted = count < policies.size();
        for (std::size_t checked = 0; checked < count; ++checked) {
            auto& policy = policies[cursor];
            cursor = (cursor + 1) % policies.size();
            ++report.policiesChecked;
            try {
                if (policy.activeMission) {
                    auto status = flights.getMission(*policy.activeMission).status;
                    if (status == MissionStatus::Pending || status == MissionStatus::Assigned
                        || status == MissionStatus::InTransit) {
                        ++report.activeSkipped;
                        continue;
                    }
                    policy.activeMission.reset();
                }
                SupplyRequest request = policy.request;
                request.missionId = unusedMissionId();
                auto choice = SupplySourceSelector::choose(flights, request);
                report.candidatesChecked += choice.candidatesChecked;
                report.routingStatesExplored += choice.routingStatesExplored;
                report.candidateBudgetExhausted |= choice.candidateBudgetExhausted;
                report.routingBudgetExhausted |= choice.routingBudgetExhausted;
                report.routingLabelsPruned |= choice.routingLabelsPruned;
                if (!choice.mission) {
                    ++report.noProposal;
                    continue;
                }
                if (!choice.spacecraftId || !choice.evaluation)
                    throw std::logic_error("Incomplete supply choice");
                MissionAssignment assignment{
                    choice.mission->id,
                    *choice.spacecraftId,
                    0,
                    *choice.evaluation
                };
                const auto& ship = flights.getShip(*choice.spacecraftId);
                assignment.operatingCost = ship.operatingCost
                    * (assignment.evaluation.arrivalTime - assignment.evaluation.departureTime);
                if (!std::isfinite(assignment.operatingCost))
                    throw std::overflow_error("Supply operating cost overflow");
                flights.addAndAcceptMission(*choice.mission, assignment, request.minimumReliability);
                policy.activeMission = choice.mission->id;
                report.createdMissionIds.push_back(choice.mission->id);
            } catch (const std::invalid_argument& error) {
                report.errors.emplace_back(policy.id, error.what());
            } catch (const std::out_of_range& error) {
                report.errors.emplace_back(policy.id, error.what());
            } catch (const std::overflow_error& error) {
                report.errors.emplace_back(policy.id, error.what());
            }
        }
        return report;
    }
};
}
