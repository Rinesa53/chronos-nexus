#pragma once

#include "ConstructionSimulator.h"
#include "EventApplier.h"
#include "WaitingPlanRepairer.h"

#include <cmath>
#include <cstddef>
#include <queue>
#include <set>
#include <stdexcept>
#include <tuple>
#include <utility>
#include <vector>
#include <optional>

namespace chronos {

class DynamicEventSimulator {
private:
    struct QueuedEvent {
        DynamicEvent event;
        std::size_t sequence = 0;
    };

    struct LaterEvent {
        bool operator()(
            const QueuedEvent& left,
            const QueuedEvent& right
        ) const {
            return std::tie(left.event.time, left.sequence)
                > std::tie(right.event.time, right.sequence);
        }
    };

    ConstructionSimulator& construction;
    EventApplier applier;
    WaitingPlanRepairer repairer;
    std::vector<WaitingRepairReport> repairRecords;

    std::priority_queue<
        QueuedEvent,
        std::vector<QueuedEvent>,
        LaterEvent
    > events;

    std::set<int> usedIds;
    std::size_t nextSequence = 0;

    DynamicEventStatistics stats;
    std::vector<DynamicEventRecord> records;

    void ensureClockOrder() const {
        if (
            !events.empty()
            && events.top().event.time < currentTime()
        ) {
            throw std::logic_error(
                "A pending event was skipped. Advance time "
                "through DynamicEventSimulator."
            );
        }
    }

public:
       explicit DynamicEventSimulator(
        ConstructionSimulator& simulation,
        const SchedulerConfig& config = SchedulerConfig{}
    )
        : construction(simulation),
          applier(simulation.getFlights()),
          repairer(simulation.getFlights(), config) {
    }

    DynamicEventSimulator(
        const DynamicEventSimulator&
    ) = delete;

    DynamicEventSimulator& operator=(
        const DynamicEventSimulator&
    ) = delete;

    double currentTime() const {
        return construction.currentTime();
    }

    const DynamicEventStatistics& statistics() const {
        return stats;
    }

    const std::vector<DynamicEventRecord>& history() const {
        return records;
    }
    const std::vector<WaitingRepairReport>& repairHistory() const {
        return repairRecords;
    }
        ConstructionSimulator& getConstruction() {
        return construction;
    }

    const ConstructionSimulator& getConstruction() const {
        return construction;
    }

    std::optional<double> nextDynamicEventTime() const {
        ensureClockOrder();

        if (events.empty()) {
            return std::nullopt;
        }

        return events.top().event.time;
    }
    void schedule(DynamicEvent event) {
        ensureClockOrder();

        if (event.id < 0) {
            throw std::invalid_argument(
                "Event ID must be nonnegative"
            );
        }

        if (
            !std::isfinite(event.time)
            || event.time < currentTime()
        ) {
            throw std::invalid_argument(
                "Event time must be finite and not in the past"
            );
        }

        if (usedIds.contains(event.id)) {
            throw std::invalid_argument(
                "Event ID has already been used"
            );
        }

        const int eventId = event.id;
        events.push({
            std::move(event),
            nextSequence
        });

        usedIds.insert(event.id);

        ++nextSequence;
        ++stats.scheduled;
    }

    void advanceTo(double targetTime) {
        if (
            !std::isfinite(targetTime)
            || targetTime < currentTime()
        ) {
            throw std::invalid_argument(
                "Target time must be finite and not in the past"
            );
        }

        ensureClockOrder();

        while (
            !events.empty()
            && events.top().event.time <= targetTime
        ) {
            QueuedEvent queued = events.top();

            // Finish internal simulation events first.
            construction.advanceTo(queued.event.time);

            events.pop();

            DynamicEventRecord record;
            record.id = queued.event.id;
            record.time = queued.event.time;
            record.label = queued.event.label;

            try {
                record.effects = applier.apply(
                    queued.event.payload
                );

                record.applied = true;
            } catch (const std::invalid_argument& error) {
                record.error = error.what();
            } catch (const std::out_of_range& error) {
                record.error = error.what();
            } catch (const std::overflow_error& error) {
                record.error = error.what();
            }

            if (record.applied) {
                ++stats.applied;
            } else {
                ++stats.failed;
            }

            records.push_back(std::move(record));
                        repairRecords.push_back(
                repairer.repair(records.back())
            );
        }

        construction.advanceTo(targetTime);
    }
};

}