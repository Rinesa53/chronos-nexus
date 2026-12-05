#pragma once

#include "ConstructionSimulator.h"
#include "EventApplier.h"
#include "WaitingPlanRepairer.h"
#include <cmath>
#include <functional>
#include <optional>
#include <queue>
#include <set>
#include <stdexcept>
#include <tuple>
#include <utility>
#include <vector>

namespace chronos {

class DynamicEventSimulator {
    struct QueuedEvent {
        DynamicEvent event;
        std::size_t sequence;
        bool operator>(const QueuedEvent& other) const {
            return std::tie(event.time, sequence) >
                   std::tie(other.event.time, other.sequence);
        }
    };
    ConstructionSimulator& construction;
    EventApplier applier;
    WaitingPlanRepairer repairer;
    std::vector<WaitingRepairReport> repairRecords;
    std::priority_queue<QueuedEvent, std::vector<QueuedEvent>, std::greater<QueuedEvent>> events;
    std::set<int> usedIds;
    std::size_t nextSequence = 0;
    DynamicEventStatistics stats;
    std::vector<DynamicEventRecord> records;

    void ensureClockOrder() const {
        if (!events.empty() && events.top().event.time < currentTime())
            throw std::logic_error("A dynamic event was skipped; advance through DynamicEventSimulator");
    }

public:
    explicit DynamicEventSimulator(
        ConstructionSimulator& simulation,
        const SchedulerConfig& config = SchedulerConfig{}
    ) : construction(simulation),
        applier(simulation.getFlights()),
        repairer(simulation.getFlights(), config) {}
    DynamicEventSimulator(const DynamicEventSimulator&) = delete;
    DynamicEventSimulator& operator=(const DynamicEventSimulator&) = delete;

    double currentTime() const { return construction.currentTime(); }
    const DynamicEventStatistics& statistics() const { return stats; }
    const std::vector<DynamicEventRecord>& history() const { return records; }

    const std::vector<WaitingRepairReport>& repairHistory() const {
        return repairRecords;
    }

    ConstructionSimulator& getConstruction() { return construction; }
    const ConstructionSimulator& getConstruction() const { return construction; }

    std::optional<double> nextDynamicEventTime() const {
        ensureClockOrder();
        if (events.empty()) return std::nullopt;
        return events.top().event.time;
    }

    void schedule(DynamicEvent event) {
        ensureClockOrder();
        if (!std::isfinite(event.severity) || event.severity < 0 || event.id < 0 || !std::isfinite(event.time) || event.time < currentTime())
            throw std::invalid_argument("Invalid dynamic event ID or time");
        if (usedIds.contains(event.id))
            throw std::invalid_argument("Duplicate dynamic event ID");
        usedIds.insert(event.id);
        events.push({std::move(event), nextSequence++});
        ++stats.scheduled;
    }

    void advanceTo(double targetTime) {
        if (!std::isfinite(targetTime) || targetTime < currentTime())
            throw std::invalid_argument("Dynamic event time cannot go backwards");
        ensureClockOrder();
        while (!events.empty() && events.top().event.time <= targetTime) {
            budgetCheckpoint(construction.getFlights().executionBudget());
            auto next = events.top();
            // Internal flight/construction events at this time run first.
            construction.advanceTo(next.event.time);
            events.pop();
            DynamicEventRecord record;
            record.id = next.event.id;
            record.time = next.event.time;
            record.label = next.event.label;
            record.severity = next.event.severity;
            try {
                record.effects = applier.apply(next.event.payload);
                record.applied = true;
                ++stats.applied;
            } catch (const std::invalid_argument& error) {
                record.error = error.what();
            } catch (const std::out_of_range& error) {
                record.error = error.what();
            } catch (const std::overflow_error& error) {
                record.error = error.what();
            }
            if (!record.applied) ++stats.failed;
            records.push_back(std::move(record));
            repairer.repair(records.back(), repairRecords.emplace_back());
        }
        construction.advanceTo(targetTime);
    }
};

}
