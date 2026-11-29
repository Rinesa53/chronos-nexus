#pragma once

#include "FlightSimulator.h"

#include <cstddef>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace chronos {

struct WaitingRepairReport {
    double time = 0;

    std::size_t candidates = 0;
    std::size_t attempted = 0;
    std::size_t reassigned = 0;
    std::size_t pending = 0;
    std::size_t skipped = 0;

    std::vector<std::pair<int, std::string>> errors;
};

class WaitingPlanRepairer {
private:
    FlightSimulator& flights;
    SchedulerConfig config;

public:
    explicit WaitingPlanRepairer(
        FlightSimulator& simulator,
        const SchedulerConfig& configuration = SchedulerConfig{}
    )
        : flights(simulator),
          config(configuration) {
        // Use reservations from the live simulator during repair.
        config.routing.reservedCargo = nullptr;

        // Validate the configuration before processing any event.
        (void)MissionScheduler::plan(
            flights.getGalaxy(),
            {},
            {},
            flights.currentTime(),
            config
        );
    }

    WaitingRepairReport repair(
        const DynamicEventRecord& event
    ) {
        WaitingRepairReport report;
        report.time = event.time;

        if (!event.applied) {
            return report;
        }

        // Copy IDs because repairs modify the dependency index.
        const auto affected =
            flights.planDependencies().affected(event);

        report.candidates = affected.size();

        for (int missionId : affected) {
            if (!flights.hasWaitingPlan(missionId)) {
                ++report.skipped;
                continue;
            }

            ++report.attempted;

            try {
                if (
                    flights.repairWaitingPlan(
                        missionId,
                        config
                    )
                ) {
                    ++report.reassigned;
                } else {
                    ++report.pending;
                }
            } catch (const std::invalid_argument& error) {
                report.errors.emplace_back(
                    missionId,
                    error.what()
                );
            } catch (const std::out_of_range& error) {
                report.errors.emplace_back(
                    missionId,
                    error.what()
                );
            } catch (const std::overflow_error& error) {
                report.errors.emplace_back(
                    missionId,
                    error.what()
                );
            }
        }

        return report;
    }
};

}