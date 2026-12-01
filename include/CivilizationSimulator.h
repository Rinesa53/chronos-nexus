#pragma once

#include "DynamicEventSimulator.h"
#include "MissionCoordinator.h"
#include "PreventiveSupplyCoordinator.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <vector>

namespace chronos {

class CivilizationSimulator {
private:
    DynamicEventSimulator& dynamic;
    ConstructionSimulator& construction;
    FlightSimulator& flights;

    MissionCoordinator coordinator;
    PreventiveSupplyCoordinator* supply = nullptr;
    std::vector<SupplyCycleReport> supplyRecords;

    double interval;
    double nextDecision;
    double expectedTime;

    std::vector<MissionDispatchReport> dispatchRecords;

    double nextActionTime() {
        double next = nextDecision;

        if (auto time = flights.nextFlightEventTime()) {
            next = std::min(next, *time);
        }

        if (
            auto time =
                construction.nextConstructionEventTime()
        ) {
            next = std::min(next, *time);
        }

        if (auto time = dynamic.nextDynamicEventTime()) {
            next = std::min(next, *time);
        }

        if (next < currentTime()) {
            throw std::logic_error(
                "A simulation action was skipped"
            );
        }

        return next;
    }

public:
    explicit CivilizationSimulator(
        DynamicEventSimulator& events,
        double decisionInterval = 1.0,
        const SchedulerConfig& config = SchedulerConfig{}
    )
        : dynamic(events),
          construction(events.getConstruction()),
          flights(construction.getFlights()),
          coordinator(flights, config),
          interval(decisionInterval),
          nextDecision(events.currentTime()),
          expectedTime(events.currentTime()) {
        if (
            !std::isfinite(interval)
            || interval <= 0
            || !std::isfinite(expectedTime + interval)
            || expectedTime + interval <= expectedTime
        ) {
            throw std::invalid_argument(
                "Invalid civilization decision interval"
            );
        }
    }

    CivilizationSimulator(
        const CivilizationSimulator&
    ) = delete;

    CivilizationSimulator& operator=(
        const CivilizationSimulator&
    ) = delete;

    double currentTime() const {
        return dynamic.currentTime();
    }

    const std::vector<MissionDispatchReport>&
    dispatchHistory() const {
        return dispatchRecords;
    }

        void setSupplyCoordinator(
        PreventiveSupplyCoordinator& controller
    ) {
        if (&controller.getFlights() != &flights) {
            throw std::invalid_argument(
                "Supply coordinator belongs to another simulation"
            );
        }

        supply = &controller;
    }

    const std::vector<SupplyCycleReport>&
    supplyHistory() const {
        return supplyRecords;
    }

    void advanceTo(double targetTime) {
        if (
            !std::isfinite(targetTime)
            || targetTime < currentTime()
        ) {
            throw std::invalid_argument(
                "Civilization time cannot go backwards"
            );
        }

        if (currentTime() != expectedTime) {
            throw std::logic_error(
                "Advance time through CivilizationSimulator"
            );
        }

        while (true) {
            const double next = nextActionTime();

            if (next > targetTime) {
                dynamic.advanceTo(targetTime);
                expectedTime = currentTime();
                return;
            }

            dynamic.advanceTo(next);
            expectedTime = currentTime();

            dispatchRecords.push_back(
                coordinator.dispatchPending()
            );

                        if (supply) {
                supplyRecords.push_back(
                    supply->runCycle()
                );
            }
            if (nextDecision <= currentTime()) {
                const double following =
                    nextDecision + interval;

                nextDecision =
                    std::isfinite(following)
                    && following > nextDecision
                        ? following
                        : std::numeric_limits<double>::infinity();
            }
        }
    }
};

}