#pragma once

#include "FlightSimulator.h"
#include "MissionCoordinatorTypes.h"

namespace chronos {

class MissionCoordinator {
private:
    FlightSimulator& flights;
    SchedulerConfig config;

public:
    explicit MissionCoordinator(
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

    MissionDispatchReport dispatchPending() {
        MissionDispatchReport report;
        report.time = flights.currentTime();

        auto missions = flights.pendingMissions();
        auto ships = flights.freeShips();

        report.pendingBefore = missions.size();
        report.freeShipsBefore = ships.size();

        if (missions.empty() || ships.empty()) {
            for (const auto& mission : missions) {
                report.plan.unassigned.push_back({
                    mission.id,
                    "No free operational spacecraft"
                });
            }

            report.pendingAfter = missions.size();

            return report;
        }

        SchedulerConfig liveConfig = config;

        liveConfig.routing.reservedCargo =
            &flights.routeReservations();

        liveConfig.reservedStock =
            &flights.stockReservations();

        report.plan = MissionScheduler::plan(
            flights.getGalaxy(),
            ships,
            missions,
            report.time,
            liveConfig
        );

        if (!report.plan.assignments.empty()) {
            flights.acceptPlan(
                report.plan,
                config.minimumReliability
            );
        }

        report.assigned =
            report.plan.assignments.size();

        report.pendingAfter =
            flights.pendingMissions().size();

        return report;
    }
};

}