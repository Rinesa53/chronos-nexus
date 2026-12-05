#pragma once
#include "Scenario.h"
#include "JsonWriter.h"
#include "SimulationMetrics.h"
#include <iomanip>
#include <ostream>

namespace chronos {
inline const char* missionStatusName(MissionStatus status) {
    switch (status) {
        case MissionStatus::Pending: return "pending";
        case MissionStatus::Assigned: return "assigned";
        case MissionStatus::InTransit: return "in_transit";
        case MissionStatus::Completed: return "completed";
        case MissionStatus::Failed: return "failed";
        default: return "cancelled";
    }
}
struct RunMetadata {
    std::string inputFile, routing = "adaptive", strategy = "hybrid";
    std::uint64_t seed = 1, memoryBudgetBytes = 0;
    double timeBudgetMs = 1000;
    bool stochastic = false, robust = false, pruning = true, hardMemoryLimit = false;
    std::size_t initialPlanets = 0, initialRoutes = 0, hybridPasses = 3;
    std::chrono::steady_clock::time_point started = std::chrono::steady_clock::now();
};
inline void writeResult(std::ostream& out, const Scenario& scenario,
    const FlightSimulator& flights, const ConstructionSimulator& construction,
    const DynamicEventSimulator& dynamic, const CivilizationSimulator& civilization,
    const InfrastructurePlan& infrastructure, const CivilizationBaseline& baseline,
    const ExecutionBudget& budget, const RunMetadata& metadata, bool summaryOnly = false
) {
    out << std::setprecision(17);
    const double runtime = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - metadata.started).count();
    const auto score = scoreCivilization(flights, baseline, scenario.resources, ScoreConfig{},
        runtime, metadata.timeBudgetMs, peakMemoryBytes(), metadata.memoryBudgetBytes, scenario.horizon);
    const auto measured = collectSimulationMetrics(flights, budget);
    const auto& stats = flights.statistics();
    const auto& resources = flights.resourceStatistics();
    JsonObject root(out);
    root.text("schema", "chronos-nexus-result-v1");
    root.text("status", budget.reason() == BudgetStopReason::None ? "completed" : "budget_exhausted");
    root.text("budget_stop_reason", budget.reasonName());
    root.boolean("input_complete", true);
    root.boolean("summary_only", summaryOnly);
    root.boolean("horizon_reached", flights.currentTime() >= scenario.horizon);
    root.number("simulation_time", flights.currentTime());
    root.number("requested_horizon", scenario.horizon);
    root.raw("configuration", [&](std::ostream& stream) {
        JsonObject object(stream);
        object.text("input", metadata.inputFile); object.text("routing", metadata.routing);
        object.text("strategy", metadata.strategy); object.number("seed", metadata.seed);
        object.boolean("stochastic", metadata.stochastic); object.boolean("robust_time", metadata.robust);
        object.boolean("pruning", metadata.pruning); object.number("time_budget_ms", metadata.timeBudgetMs);
        object.number("memory_budget_bytes", metadata.memoryBudgetBytes);
        object.boolean("os_memory_limit_enforced", metadata.hardMemoryLimit);
        object.number("search_time_fraction", 0.9);
        object.number("hybrid_passes_limit", metadata.hybridPasses);
#ifdef __VERSION__
        object.text("compiler", __VERSION__);
#else
        object.text("compiler", "MSVC");
#endif
        object.number("initial_planets", metadata.initialPlanets); object.number("initial_routes", metadata.initialRoutes);
        object.number("initial_missions", scenario.missions.size());
    });
    root.raw("civilization_score", [&](std::ostream& stream) {
        JsonObject object(stream);
        object.number("total", score.total); object.number("benefits", score.benefits);
        object.number("penalties", score.penalties); object.number("horizon_coverage", score.horizonCoverage);
        object.number("population_survival_rate", score.populationSurvivalRate);
        object.number("resource_security", score.resourceSecurity); object.number("economic_growth", score.economicGrowth);
        object.number("scientific_progress", score.scientificProgress); object.number("territorial_expansion", score.territorialExpansion);
        object.number("mission_success", score.missionSuccess);
    });
    root.raw("infrastructure_decisions", [&](std::ostream& stream) {
        JsonObject object(stream);
        object.text("method", infrastructure.method); object.boolean("exact", infrastructure.exact);
        object.number("selected_cost", infrastructure.totalCost); object.number("selected_value", infrastructure.totalValue);
        object.number("completed", construction.statistics().completed); object.number("failed", construction.statistics().failed);
        object.raw("facility_ids", [&](std::ostream& array) {
            jsonArray(array, infrastructure.facilityIds, [](std::ostream& item, int id) { item << id; });
        });
    });
    if (!summaryOnly) {
        root.raw("spacecraft_assignments", [&](std::ostream& stream) {
            jsonArray(stream, flights.planHistory(), [](std::ostream& item, const PlanRecord& plan) {
                JsonObject object(item); object.number("mission_id", plan.missionId); object.number("spacecraft_id", plan.spacecraftId);
                object.number("decision_time", plan.time); object.boolean("reroute", plan.reroute);
            });
        });
        root.raw("mission_schedule", [&](std::ostream& stream) {
            jsonArray(stream, flights.planHistory(), [](std::ostream& item, const PlanRecord& plan) {
                JsonObject object(item); object.number("mission_id", plan.missionId); object.number("spacecraft_id", plan.spacecraftId);
                object.number("departure", plan.departureTime); object.number("planned_arrival", plan.arrivalTime);
                object.text("time_policy", plan.timePolicy == TravelTimePolicy::UpperBound ? "upper_bound" : "expected");
            });
        });
        root.raw("route_selections", [&](std::ostream& stream) {
            jsonArray(stream, flights.planHistory(), [](std::ostream& item, const PlanRecord& plan) {
                JsonObject object(item); object.number("mission_id", plan.missionId); object.boolean("reroute", plan.reroute);
                object.raw("path", [&](std::ostream& path) { jsonArray(path, plan.path, [](std::ostream& node, int id) { node << id; }); });
            });
        });
        root.raw("resource_allocation_plan", [&](std::ostream& stream) {
            jsonArray(stream, flights.missionStates(), [](std::ostream& item, const auto& entry) {
                const auto& mission = entry.second;
                JsonObject object(item); object.number("mission_id", mission.id); object.number("origin", mission.origin);
                object.number("destination", mission.destination); object.text("resource", mission.cargoType);
                object.number("amount", mission.cargoAmount); object.number("deadline", mission.deadline);
                object.number("priority", mission.priority); object.number("importance", mission.importance); object.text("status", missionStatusName(mission.status));
                if (const auto& policy = mission.routingPolicy) {
                    object.raw("routing_policy", [&](std::ostream& policyStream) {
                        JsonObject routing(policyStream);
                        routing.number("distance", policy->distance); routing.number("fuel", policy->fuel);
                        routing.number("time", policy->time); routing.number("risk", policy->risk);
                        routing.number("minimum_reliability", policy->minimumReliability);
                    });
                }
            });
        });
        root.raw("civilization_plan", [&](std::ostream& stream) {
            JsonObject object(stream);
            object.raw("locations", [&](std::ostream& array) {
                jsonArray(array, scenario.galaxy.getPlanets(), [](std::ostream& item, const auto& entry) {
                    const auto& planet = entry.second;
                    JsonObject location(item); location.number("id", planet.id); location.text("name", planet.name);
                    location.number("kind", static_cast<int>(planet.kind)); location.number("population", planet.population);
                    location.number("technology", planet.technologyLevel); location.number("defense", planet.defenseLevel);
                    location.raw("resources", [&](std::ostream& stock) {
                        JsonObject inventory(stock);
                        for (const auto& resource : planet.resources) inventory.number(resource.first, resource.second);
                    });
                });
            });
            object.raw("spacecraft", [&](std::ostream& array) {
                jsonArray(array, flights.spacecraftStates(), [&](std::ostream& item, const auto& entry) {
                    const auto& ship = entry.second;
                    JsonObject spacecraft(item); spacecraft.number("id", ship.id); spacecraft.number("location", ship.currentLocation);
                    spacecraft.number("fuel", ship.currentFuel); spacecraft.boolean("operational", ship.operational);
                    spacecraft.boolean("busy", flights.isBusy(ship.id)); spacecraft.boolean("destroyed", flights.isDestroyed(ship.id));
                });
            });
            object.raw("fleets", [&](std::ostream& array) {
                jsonArray(array, scenario.fleets, [](std::ostream& item, const Fleet& fleet) {
                    JsonObject record(item); record.number("id", fleet.id); record.text("name", fleet.name);
                    record.raw("spacecraft_ids", [&](std::ostream& ids) { jsonArray(ids, fleet.spacecraftIds, [](std::ostream& id, int value) { id << value; }); });
                });
            });
        });
        root.raw("predicted_future_shortages", [&](std::ostream& stream) {
            stream << '['; bool first = true;
            for (const auto& [id, planet] : scenario.galaxy.getPlanets()) {
                for (const auto& resource : scenario.resources) {
                    const auto forecast = ResourcePredictor::predict(planet, resource.name, 10);
                    if (!forecast.needsDelivery) continue;
                    if (!first) stream << ','; first = false;
                    JsonObject object(stream); object.number("planet_id", id); object.text("resource", resource.name);
                    object.number("required_delivery", forecast.requiredDelivery); object.number("horizon", 10);
                    object.raw("days_until_empty", [&](std::ostream& value) {
                        if (forecast.daysUntilEmpty) value << *forecast.daysUntilEmpty; else value << "null";
                    });
                }
            }
            stream << ']';
        });
        root.raw("dynamic_replanning_decisions", [&](std::ostream& stream) {
            auto report = dynamic.repairHistory().begin();
            jsonArray(stream, dynamic.history(), [&](std::ostream& item, const DynamicEventRecord& event) {
                JsonObject object(item); object.number("event_id", event.id); object.number("time", event.time);
                object.text("label", event.label);
                object.number("severity", event.severity); object.boolean("applied", event.applied);
                object.text("effect", event.effects.kind); object.text("error", event.error);
                const auto& repair = *report++;
                object.boolean("repair_completed", repair.completed);
                object.number("candidate_missions", repair.candidates);
                object.raw("mission_decisions", [&](std::ostream& decisions) {
                    jsonArray(decisions, repair.decisions, [](std::ostream& entry, const MissionRepairDecision& decision) {
                        JsonObject action(entry);
                        action.number("mission_id", decision.missionId);
                        action.text("action", decision.action);
                        if (!decision.error.empty()) action.text("error", decision.error);
                    });
                });
            });
        });
        root.raw("execution_history", [&](std::ostream& stream) {
            jsonArray(stream, flights.history(), [](std::ostream& item, const FlightRecord& record) {
                JsonObject object(item); object.number("time", record.time); object.text("kind", record.kind);
                object.number("mission_id", record.missionId); object.number("spacecraft_id", record.spacecraftId);
                object.number("location", record.location); object.number("amount", record.amount); object.text("detail", record.detail);
            });
        });
    }
    root.raw("performance_statistics", [&](std::ostream& stream) {
        JsonObject object(stream);
        object.number("total_civilization_score", score.total);
        object.number("population_survival_rate", score.populationSurvivalRate);
        object.number("population_lost_to_shortages", resources.populationLost);
        object.number("resources_successfully_delivered", measured.delivered);
        object.number("resource_shortages", resources.shortage);
        object.number("resource_waste", resources.waste + stats.cargoWaste);
        object.number("completed_missions", stats.completedMissions); object.number("failed_missions", stats.failedMissions);
        object.number("total_distance_traveled", stats.totalDistance); object.number("total_fuel_consumed", stats.fuelConsumed);
        object.number("total_transportation_cost", stats.operatingCost); object.number("total_risk", stats.totalRisk);
        object.number("total_energy_consumed", measured.energyConsumed);
        object.number("graph_nodes_explored", budget.nodesExplored);
        object.number("candidate_solutions_evaluated", budget.candidatesEvaluated);
        object.number("states_explored", measured.statesExplored); object.number("labels_created", budget.labelsCreated);
        object.number("candidates_pruned", budget.candidatesPruned);
        object.number("search_space_reduction_percentage", 100 * boundedRatio(budget.candidatesPruned,
            static_cast<long double>(budget.candidatesPruned) + budget.labelsCreated));
        object.number("scheduling_candidates_pruned", budget.schedulingCandidatesPruned);
        object.number("dynamic_events_handled", dynamic.statistics().applied);
        object.number("dynamic_events_failed", dynamic.statistics().failed);
        object.number("average_replanning_time_ms", stats.replanningCalls
            ? stats.replanningMilliseconds / stats.replanningCalls : 0);
        object.number("replanning_calls", stats.replanningCalls);
        object.number("total_replanning_time_ms", stats.replanningMilliseconds);
        object.number("total_execution_time_ms", std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - metadata.started).count());
        object.number("peak_memory_consumption_bytes", peakMemoryBytes());
        object.number("random_route_failures", stats.randomRouteFailures);
        object.number("random_spacecraft_failures", stats.randomSpacecraftFailures);
        object.number("infrastructure_candidates_evaluated", infrastructure.candidatesEvaluated);
        object.number("dispatch_cycles", civilization.dispatchHistory().size());
        std::size_t hybridPasses = 0;
        object.raw("scheduling_decision_counts", [&](std::ostream& counts) {
            std::map<std::string, std::size_t> methods;
            for (const auto& report : civilization.dispatchHistory()) {
                if (!report.pendingBefore || !report.freeShipsBefore) continue;
                ++methods[report.plan.schedulingAlgorithm];
                hybridPasses += report.plan.hybridPasses;
            }
            JsonObject distribution(counts);
            for (const auto& entry : methods) distribution.number(entry.first, entry.second);
        });
        object.number("hybrid_passes_evaluated", hybridPasses);
    });
}
}
