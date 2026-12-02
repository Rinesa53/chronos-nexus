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
    std::size_t deferred = 0;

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
        config.routing.reservedCargo = nullptr;
        config.reservedStock = nullptr;
        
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

        const auto affected =
            flights.planDependencies().affected(event);

        report.candidates = affected.size();

        for (int missionId : affected) {
            try {
                if (!flights.hasWaitingPlan(missionId)) {
                    if (
                        flights.requestInTransitRepair(
                            missionId,
                            config
                        )
                    ) {
                        ++report.deferred;
                    }

                    ++report.skipped;
                    continue;
                }

                ++report.attempted;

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