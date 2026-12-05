#pragma once
#include "FlightSimulator.h"
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace chronos {
struct MissionRepairDecision {
    int missionId;
    std::string action;
    std::string error;
};

struct WaitingRepairReport {
    double time = 0;
    std::size_t candidates = 0;
    std::size_t attempted = 0;
    std::size_t reassigned = 0;
    std::size_t pending = 0;
    std::size_t skipped = 0;
    std::size_t deferred = 0;
    std::vector<MissionRepairDecision> decisions;
    bool completed = false;
};
class WaitingPlanRepairer {
    FlightSimulator& flights;
    SchedulerConfig config;
public:
    explicit WaitingPlanRepairer(
        FlightSimulator& simulator,
        const SchedulerConfig& configuration = SchedulerConfig{}
    ) : flights(simulator), config(configuration) {
        // Reservations are always obtained from the live simulator.
        config.routing.reservedCargo = nullptr;
        config.reservedStock = nullptr;
        (void)MissionScheduler::plan(
            flights.getGalaxy(), {}, {}, flights.currentTime(), config
        );
    }
    void repair(const DynamicEventRecord& event, WaitingRepairReport& report) {
        report.time = event.time;
        if (!event.applied) {
            report.completed = true;
            return;
        }
        auto effects = event.effects;
        if (!config.incrementalReplanning) effects.graphStructureChanged = true;
        const auto affected = flights.planDependencies().affected(effects);
        report.candidates = affected.size();
        for (int missionId : affected) {
            budgetCheckpoint(flights.executionBudget());
            try {
                if (!flights.hasWaitingPlan(missionId)) {
                    const bool deferred = flights.requestInTransitRepair(missionId, config);
                    if (deferred) ++report.deferred;
                    ++report.skipped;
                    report.decisions.push_back({missionId, deferred ? "deferred_in_transit" : "skipped", {}});
                    continue;
                }
                ++report.attempted;
                const bool reassigned = flights.repairWaitingPlan(missionId, config);
                if (reassigned) ++report.reassigned;
                else ++report.pending;
                report.decisions.push_back({missionId, reassigned ? "reassigned" : "pending", {}});
            } catch (const std::invalid_argument& error) {
                report.decisions.push_back({missionId, "error", error.what()});
            } catch (const std::out_of_range& error) {
                report.decisions.push_back({missionId, "error", error.what()});
            } catch (const std::overflow_error& error) {
                report.decisions.push_back({missionId, "error", error.what()});
            }
        }
        report.completed = true;
    }
};
}
