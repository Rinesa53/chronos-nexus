#pragma once

#include "FlightSimulator.h"
#include "MissionCoordinatorTypes.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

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

        // Planning copy: exclude stock reserved by existing plans.
        Galaxy view = flights.getGalaxy();

        for (
            const auto& [key, held]
            : flights.stockReservations()
        ) {
            if (!std::isfinite(held) || held < 0) {
                throw std::logic_error(
                    "Invalid live stock reservation"
                );
            }

            auto resources =
                view.getPlanet(key.first).resources;

            auto entry = resources.find(key.second);

            const double stock =
                entry == resources.end()
                    ? 0.0
                    : entry->second;

            resources[key.second] = std::max(
                0.0,
                stock - held
            );

            view.replacePlanetResources(
                key.first,
                std::move(resources)
            );
        }

        SchedulerConfig liveConfig = config;

        liveConfig.routing.reservedCargo =
            &flights.routeReservations();

        report.plan = MissionScheduler::plan(
            view,
            ships,
            missions,
            report.time,
            liveConfig
        );

        if (!report.plan.assignments.empty()) {
            // Recheck against the actual simulation state.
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