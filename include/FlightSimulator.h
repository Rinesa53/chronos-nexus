#pragma once

#include "FlightPlanValidator.h"
#include "ResourceSimulator.h"
#include "PlanDependencyIndex.h"
#include "FlightExecutionOptions.h"
#include "UncertaintyModel.h"

#include "ConstrainedRouter.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <queue>
#include <set>
#include <stdexcept>
#include <tuple>
#include <utility>
#include <vector>
#include <optional>

namespace chronos {

class FlightSimulator {
    struct ActiveFlight {
        ValidatedFlight plan;
        std::size_t token = 0;
        std::size_t nextEdge = 0;
        bool loaded = false;
        bool edgeFailurePending = false;
        bool repairRequested = false;
        double traversedLoss = 0;
        SchedulerConfig repairConfig;
    };

    struct Event {
        double time;
        int phase;
        std::size_t sequence;
        int shipId;
        std::size_t token;

        bool operator>(const Event& other) const {
            return std::tie(time, phase, sequence) >
                   std::tie(
                       other.time,
                       other.phase,
                       other.sequence
                   );
        }
    };

    Galaxy& galaxy;
    ResourceSimulator clock;
     FlightExecutionOptions execution;
    UncertaintyModel uncertainty;

    std::map<int, Spacecraft> ships;
    std::map<int, Mission> missions;
    std::map<int, ActiveFlight> flights;
    std::set<int> brokenShips;
    std::set<int> destroyedShips;

    PlanDependencyIndex dependencies;
    RouteReservations heldRoutes;
    StockReservations heldStock;

    std::priority_queue<
        Event,
        std::vector<Event>,
        std::greater<Event>
    > events;

    FlightStatistics stats;
    std::vector<FlightRecord> records;

    std::size_t nextToken = 0;
    std::size_t nextSequence = 0;

    template <typename Map, typename Key>
    static void release(
        Map& reservations,
        const Key& key,
        double amount
    ) {
        auto entry = reservations.find(key);

        if (entry == reservations.end()) {
            return;
        }

        double left = std::max(
            0.0,
            entry->second - amount
        );

        if (left == 0.0) {
            reservations.erase(entry);
        } else {
            entry->second = left;
        }
    }

    void record(
        const ActiveFlight& flight,
        const std::string& kind,
        double amount,
        const std::string& detail = ""
    ) {
        records.push_back({
            currentTime(),
            kind,
            flight.plan.missionId,
            flight.plan.spacecraftId,
            ships.at(
                flight.plan.spacecraftId
            ).currentLocation,
            amount,
            detail
        });
    }

    void enqueue(
        double time,
        int phase,
        const ActiveFlight& flight
    ) {
        events.push({
            time,
            phase,
            nextSequence++,
            flight.plan.spacecraftId,
            flight.token
        });
    }

    double deposit(
        int planetId,
        const std::string& resource,
        double amount
    ) {
        const auto& planet = galaxy.getPlanet(planetId);
        auto resources = planet.resources;

        auto capacityEntry =
            planet.storageCapacity.find(resource);

        double capacity =
            capacityEntry == planet.storageCapacity.end()
                ? 0.0
                : capacityEntry->second;

        double stored = std::min(
            amount,
            std::max(
                0.0,
                capacity - resources[resource]
            )
        );

        resources[resource] += stored;

        galaxy.replacePlanetResources(
            planetId,
            std::move(resources)
        );

        return stored;
    }

    void releaseRemaining(const ActiveFlight& flight) {
        double amount =
            missions.at(flight.plan.missionId).cargoAmount;

        const auto& path = flight.plan.path;

        for (std::size_t i = flight.nextEdge;
             i + 1 < path.size();
             ++i) {
            release(
                heldRoutes,
                std::make_pair(path[i], path[i + 1]),
                amount
            );
        }
    }

    void fail(
        int shipId,
        const std::string& reason
    ) {
        auto& flight = flights.at(shipId);
        auto& ship = ships.at(shipId);

        auto& mission =
            missions.at(flight.plan.missionId);

        releaseRemaining(flight);

        if (flight.loaded) {
            double returned = deposit(
                ship.currentLocation,
                mission.cargoType,
                mission.cargoAmount
            );

            stats.resourcesReturned += returned;

            stats.cargoWaste +=
                mission.cargoAmount - returned;
        } else {
            release(
                heldStock,
                std::make_pair(
                    mission.origin,
                    mission.cargoType
                ),
                mission.cargoAmount
            );
        }

        mission.status = MissionStatus::Failed;
        ship.availabilityTime = currentTime();

        ++stats.failedMissions;

        record(
            flight,
            "failed",
            mission.cargoAmount,
            reason
        );
 dependencies.erase(flight.plan.missionId);
        flights.erase(shipId);
    }

    void deliver(int shipId) {
        auto& flight = flights.at(shipId);
        auto& ship = ships.at(shipId);

        auto& mission =
            missions.at(flight.plan.missionId);

        double delivered = deposit(
            mission.destination,
            mission.cargoType,
            mission.cargoAmount
        );

        stats.resourcesDelivered += delivered;

        stats.cargoWaste +=
            mission.cargoAmount - delivered;

        bool success =
            delivered >= mission.cargoAmount &&
            currentTime() <= mission.deadline + 1e-9;

        mission.status = success
            ? MissionStatus::Completed
            : MissionStatus::Failed;

        if (success) {
            ++stats.completedMissions;
        } else {
            ++stats.failedMissions;
        }

        ship.availabilityTime = currentTime();

        record(
            flight,
            success ? "delivered" : "delivery_failed",
            delivered,
            success
                ? ""
                : "Late arrival or insufficient destination storage"
        );
        dependencies.erase(flight.plan.missionId);
        flights.erase(shipId);
    }

        bool rerouteLoadedFlight(int shipId) {
        auto& flight = flights.at(shipId);
        auto& ship = ships.at(shipId);

        const auto& mission = missions.at(
            flight.plan.missionId
        );

        flight.repairRequested = false;

        const auto& config = flight.repairConfig;

        const double minimum = std::max(
            flight.plan.minimumReliability,
            config.minimumReliability
        );

        double remainingMinimum = 0;

        if (minimum > 0) {
            const double requiredLog =
                std::log(minimum) + flight.traversedLoss;

            if (
                ship.reliability <= 0
                || requiredLog > std::log(ship.reliability)
            ) {
                ++stats.reroutesFailed;

                fail(
                    shipId,
                    "Remaining reliability cannot meet mission threshold"
                );

                return false;
            }

            remainingMinimum = std::exp(requiredLog);
        }

        if (currentTime() > mission.deadline) {
            ++stats.reroutesFailed;

            fail(
                shipId,
                "Deadline passed before in-transit repair"
            );

            return false;
        }

        // Exclude this flight's remaining old reservations.
        auto routeCopy = heldRoutes;

        for (
            std::size_t i = flight.nextEdge;
            i + 1 < flight.plan.path.size();
            ++i
        ) {
            release(
                routeCopy,
                std::make_pair(
                    flight.plan.path[i],
                    flight.plan.path[i + 1]
                ),
                mission.cargoAmount
            );
        }

        ConstrainedRouteRequest request;
        request.origin = ship.currentLocation;
        request.destination = mission.destination;
        request.cargoAmount = mission.cargoAmount;
        request.timeLimit = mission.deadline - currentTime();
        request.minimumReliability = remainingMinimum;
        request.weights = config.weights;
        request.reservedCargo = &routeCopy;

        request.maxStates = config.routing.maxStates;

        request.maxLabelsPerNode =
            config.routing.maxLabelsPerNode;

        request.maxLabelsCreated =
            config.routing.maxLabelsCreated;

        auto result = ConstrainedRouter::find(
            galaxy,
            ship,
            request
        );

        if (result.budgetExhausted) {
            ++stats.rerouteBudgetExhaustions;
        }

        if (!result.path.found) {
            ++stats.reroutesFailed;

            fail(
                shipId,
                (result.budgetExhausted || result.labelsPruned)
                    ? "No feasible reroute found within search limits"
                    : "No feasible remaining route"
            );

            return false;
        }

        const double arrival =
            currentTime() + result.path.totalTime;

        if (!std::isfinite(arrival)) {
            ++stats.reroutesFailed;

            fail(
                shipId,
                "In-transit repair arrival overflow"
            );

            return false;
        }

        for (
            std::size_t i = 1;
            i < result.path.path.size();
            ++i
        ) {
            routeCopy[{
                result.path.path[i - 1],
                result.path.path[i]
            }] += mission.cargoAmount;
        }

        auto dependencyCopy = dependencies;

        dependencyCopy.track(
            mission.id,
            shipId,
            result.path.path
        );

        heldRoutes.swap(routeCopy);
        dependencies = std::move(dependencyCopy);

        flight.plan.path = std::move(result.path.path);
        flight.nextEdge = 0;
        flight.plan.arrivalTime = arrival;
        flight.plan.minimumReliability = minimum;

         flight.plan.timePolicy =
            request.weights.timePolicy;
            
        ship.availabilityTime = arrival;

        ++stats.reroutesSucceeded;

        record(
            flight,
            "rerouted",
            mission.cargoAmount,
            "Remaining route replaced without loading cargo again"
        );

        return true;
    }
       void startEdge(int shipId) {
        auto& flight = flights.at(shipId);
        auto& ship = ships.at(shipId);

        auto& mission = missions.at(
            flight.plan.missionId
        );

        if (
            flight.nextEdge + 1
            >= flight.plan.path.size()
        ) {
            deliver(shipId);
            return;
        }

        int from = flight.plan.path[flight.nextEdge];
        int to = flight.plan.path[flight.nextEdge + 1];

        const Route& route = FlightPlanValidator::edge(
            galaxy,
            from,
            to
        );

        auto reserved = heldRoutes.find({from, to});

        double used =
            reserved == heldRoutes.end()
                ? 0
                : reserved->second;

        if (
            ship.currentLocation != from
            || !route.available
            || route.reliability == 0
            || used > route.capacity
            || mission.cargoAmount > route.capacity
            || ship.currentFuel < route.fuelCost
        ) {
            fail(
                shipId,
                "Next edge is no longer feasible"
            );

            return;
        }

        double duration = route.travelTime / ship.speed;
        bool routeFailed = false;

        if (execution.stochastic) {
            try {
                auto sample = uncertainty.sampleRoute(
                    route,
                    ship.speed
                );

                duration = sample.duration;
                routeFailed = sample.routeFailed;
            } catch (const std::overflow_error&) {
                fail(
                    shipId,
                    "Sampled travel duration overflow"
                );

                return;
            }
        }

        double arrival = currentTime() + duration;

        if (
            !std::isfinite(duration)
            || !std::isfinite(arrival)
        ) {
            fail(shipId, "Travel arrival overflow");
            return;
        }

        flight.edgeFailurePending = routeFailed;

        ship.currentFuel = std::max(
            0.0,
            ship.currentFuel - route.fuelCost
        );

        flight.traversedLoss -=
            std::log(route.reliability);

        ++stats.edgesEntered;

        stats.fuelConsumed += route.fuelCost;
        stats.totalDistance += route.distance;

        stats.operatingCost +=
            duration * ship.operatingCost;

        stats.totalRisk += route.risk;

        record(
            flight,
            "edge_entered",
            mission.cargoAmount,
            std::to_string(from)
                + " -> "
                + std::to_string(to)
                + "; duration="
                + std::to_string(duration)
        );

        enqueue(arrival, 0, flight);
    }

    void depart(int shipId) {
                if (!ships.at(shipId).operational) {
            fail(
                shipId,
                "Spacecraft unavailable before departure"
            );
            return;
        }
        auto& flight = flights.at(shipId);

        auto& mission =
            missions.at(flight.plan.missionId);

        auto resources =
            galaxy.getPlanet(mission.origin).resources;

        if (resources[mission.cargoType] <
            mission.cargoAmount) {
            fail(
                shipId,
                "Source stock became insufficient before departure"
            );

            return;
        }

        resources[mission.cargoType] -=
            mission.cargoAmount;

        galaxy.replacePlanetResources(
            mission.origin,
            std::move(resources)
        );

        release(
            heldStock,
            std::make_pair(
                mission.origin,
                mission.cargoType
            ),
            mission.cargoAmount
        );

        flight.loaded = true;
        mission.status = MissionStatus::InTransit;

        stats.resourcesLoaded += mission.cargoAmount;

               record(
            flight,
            "departed",
            mission.cargoAmount
        );

        if (
            execution.stochastic
            && execution.sampleSpacecraftFailure
            && !uncertainty.spacecraftSurvives(
                ships.at(shipId).reliability
            )
        ) {
            ++stats.randomSpacecraftFailures;

            record(
                flight,
                "random_spacecraft_failure",
                mission.cargoAmount,
                "Launch failure after loading cargo"
            );

            disableShip(shipId, true);
            return;
        }

        startEdge(shipId);
    }

       void arrive(int shipId) {
        auto& flight = flights.at(shipId);
                if (flight.edgeFailurePending) {
            ++stats.randomRouteFailures;

            record(
                flight,
                "random_route_failure",
                missions.at(
                    flight.plan.missionId
                ).cargoAmount,
                "Catastrophic route failure detected at end of traversal"
            );

            disableShip(shipId, true);
            return;
        }
        auto& ship = ships.at(shipId);

        auto& mission = missions.at(
            flight.plan.missionId
        );

        int from = flight.plan.path[flight.nextEdge];
        int to = flight.plan.path[flight.nextEdge + 1];

        release(
            heldRoutes,
            std::make_pair(from, to),
            mission.cargoAmount
        );

        ship.currentLocation = to;
        ++flight.nextEdge;

        record(
            flight,
            "arrived_node",
            mission.cargoAmount
        );

        if (brokenShips.contains(shipId)) {
            fail(
                shipId,
                "Spacecraft breakdown: stopped at reached planet"
            );

            return;
        }

        if (
            flight.nextEdge + 1
            >= flight.plan.path.size()
        ) {
            deliver(shipId);
        } else if (
            currentTime() > mission.deadline + 1e-9
        ) {
            fail(shipId, "Mission deadline passed");
        } else if (flight.repairRequested) {
            if (rerouteLoadedFlight(shipId)) {
                startEdge(shipId);
            }
        } else {
            startEdge(shipId);
        }
    }

public:
       FlightSimulator(
        Galaxy& world,
        const std::vector<Spacecraft>& initialShips,
        const std::vector<Mission>& initialMissions,
        double initialTime = 0,
        const FlightExecutionOptions& options =
            FlightExecutionOptions{}
    )
        : galaxy(world),
          clock(world, initialTime),
          execution(options),
          uncertainty(options.seed) {
        for (const auto& ship : initialShips) {
            ship.validate(world);

            if (!ships.emplace(ship.id, ship).second) {
                throw std::invalid_argument(
                    "Duplicate simulation spacecraft ID"
                );
            }
        }

        for (const auto& mission : initialMissions) {
            addMission(mission);
        }

        clock.advanceTo(initialTime);
    }

    FlightSimulator(const FlightSimulator&) = delete;

    FlightSimulator& operator=(
        const FlightSimulator&
    ) = delete;

    Galaxy& getGalaxy() {
    return galaxy;
}

const Galaxy& getGalaxy() const {
    return galaxy;
}
    double currentTime() const {
        return clock.currentTime();
    }

    const Spacecraft& getShip(int id) const {
        return ships.at(id);
    }

    const Mission& getMission(int id) const {
        return missions.at(id);
    }

    bool isBusy(int id) const {
        return flights.contains(id);
    }

    const FlightStatistics& statistics() const {
        return stats;
    }

    const ResourceTotals& resourceStatistics() const {
        return clock.totals();
    }

    const std::vector<FlightRecord>& history() const {
        return records;
    }

    const RouteReservations& routeReservations() const {
        return heldRoutes;
    }

    const StockReservations& stockReservations() const {
        return heldStock;
    }
        bool isDestroyed(int id) const {
        ships.at(id);
        return destroyedShips.contains(id);
    }

    bool isBroken(int id) const {
        ships.at(id);
        return brokenShips.contains(id);
    }

    std::vector<int> disableShip(int id, bool destroy) {
        auto& ship = ships.at(id);

        if (destroyedShips.contains(id)) {
            throw std::invalid_argument(
                "Spacecraft is already destroyed"
            );
        }

        if (!destroy && brokenShips.contains(id)) {
            throw std::invalid_argument(
                "Spacecraft is already broken"
            );
        }

        auto active = flights.find(id);

        std::vector<int> affected;

        if (active != flights.end()) {
            affected.push_back(
                active->second.plan.missionId
            );
        }

        if (destroy) {
            destroyedShips.insert(id);
            brokenShips.erase(id);
        } else {
            brokenShips.insert(id);
        }

        ship.operational = false;

        if (active == flights.end()) {
            return affected;
        }

        if (!destroy) {
            if (!active->second.loaded) {
                fail(
                    id,
                    "Spacecraft breakdown before departure"
                );
            }

            return affected;
        }

        auto& flight = active->second;
        auto& mission = missions.at(
            flight.plan.missionId
        );

        releaseRemaining(flight);

        if (flight.loaded) {
            stats.cargoWaste += mission.cargoAmount;
        } else {
            release(
                heldStock,
                std::make_pair(
                    mission.origin,
                    mission.cargoType
                ),
                mission.cargoAmount
            );
        }

        mission.status = MissionStatus::Failed;
        ship.availabilityTime = currentTime();

        ++stats.failedMissions;

        record(
            flight,
            "ship_destroyed",
            mission.cargoAmount,
            "Spacecraft destroyed; onboard cargo lost"
        );

                dependencies.erase(flight.plan.missionId);
        flights.erase(active);

        return affected;
    }

    void repairShip(int id) {
        auto& ship = ships.at(id);

        if (destroyedShips.contains(id)) {
            throw std::invalid_argument(
                "Destroyed spacecraft cannot be repaired"
            );
        }

        if (!brokenShips.contains(id)) {
            throw std::invalid_argument(
                "Spacecraft is not broken"
            );
        }

        if (flights.contains(id)) {
            throw std::invalid_argument(
                "Spacecraft must reach a planet before repair"
            );
        }

        brokenShips.erase(id);

        ship.operational = true;
        ship.availabilityTime = currentTime();
    }

        const PlanDependencyIndex& planDependencies() const {
        return dependencies;
    }
        std::optional<double> nextFlightEventTime() {
        while (!events.empty()) {
            const auto& event = events.top();

            auto active = flights.find(event.shipId);

            if (
                active == flights.end()
                || active->second.token != event.token
            ) {
                events.pop();
                continue;
            }

            return event.time;
        }

        return std::nullopt;
    }
        bool requestInTransitRepair(
        int missionId,
        const SchedulerConfig& config = SchedulerConfig{}
    ) {
        auto active = std::find_if(
            flights.begin(),
            flights.end(),
            [missionId](const auto& entry) {
                return entry.second.plan.missionId == missionId;
            }
        );

        if (
            active == flights.end()
            || !active->second.loaded
        ) {
            return false;
        }

        (void)MissionScheduler::plan(
            galaxy,
            {},
            {},
            currentTime(),
            config
        );

        if (
            config.routing.maxStates == 0
            || config.routing.maxLabelsPerNode == 0
            || config.routing.maxLabelsCreated == 0
        ) {
            throw std::invalid_argument(
                "Invalid in-transit repair search limits"
            );
        }

        auto& flight = active->second;

        if (!flight.repairRequested) {
            ++stats.rerouteRequests;
        }

              flight.repairConfig = config;

        if (
            flight.plan.timePolicy
            == TravelTimePolicy::UpperBound
        ) {
            flight.repairConfig.weights.timePolicy =
                TravelTimePolicy::UpperBound;
        }

        flight.repairConfig.routing.reservedCargo =
            nullptr;
                    flight.repairConfig.reservedStock = nullptr;

        flight.repairRequested = true;

        return true;
    }
        bool hasWaitingPlan(int missionId) const {
        auto active = std::find_if(
            flights.begin(),
            flights.end(),
            [missionId](const auto& entry) {
                return entry.second.plan.missionId == missionId;
            }
        );

        return active != flights.end()
            && !active->second.loaded;
    }
        bool repairWaitingPlan(
        int missionId,
        const SchedulerConfig& config = SchedulerConfig{}
    ) {
        missions.at(missionId);
                validateTravelTimePolicy(
            config.weights.timePolicy
        );

        auto active = std::find_if(
            flights.begin(),
            flights.end(),
            [missionId](const auto& entry) {
                return entry.second.plan.missionId == missionId;
            }
        );

        if (
            active == flights.end()
            || active->second.loaded
        ) {
            return false;
        }

        auto& oldFlight = active->second;
        const int shipId = oldFlight.plan.spacecraftId;

        Spacecraft candidateShip = ships.at(shipId);

        candidateShip.availabilityTime = std::max(
            currentTime(),
            oldFlight.plan.departureTime
        );

        Mission candidateMission = missions.at(missionId);
        candidateMission.status = MissionStatus::Pending;

        // Exclude this plan's old route reservations.
        auto routeCopy = heldRoutes;

        for (
            std::size_t i = oldFlight.nextEdge;
            i + 1 < oldFlight.plan.path.size();
            ++i
        ) {
            release(
                routeCopy,
                std::make_pair(
                    oldFlight.plan.path[i],
                    oldFlight.plan.path[i + 1]
                ),
                candidateMission.cargoAmount
            );
        }

        if (
            !std::isfinite(config.minimumReliability)
            || config.minimumReliability < 0.0
            || config.minimumReliability > 1.0
        ) {
            throw std::invalid_argument(
                "Invalid repair reliability threshold"
            );
        }

        SchedulerConfig repairConfig = config;

        // Preserve the old plan's minimum reliability.
        repairConfig.minimumReliability = std::max(
            config.minimumReliability,
            oldFlight.plan.minimumReliability
        );
                if (
            oldFlight.plan.timePolicy
            == TravelTimePolicy::UpperBound
        ) {
            repairConfig.weights.timePolicy =
                TravelTimePolicy::UpperBound;
        }

        repairConfig.routing.reservedCargo = &routeCopy;
        repairConfig.reservedStock = nullptr;
        
        // Plan before modifying the existing assignment.
        auto replacement = MissionScheduler::plan(
            galaxy,
            {candidateShip},
            {candidateMission},
            currentTime(),
            repairConfig
        );

        const auto key = std::make_pair(
            candidateMission.origin,
            candidateMission.cargoType
        );

        auto reservation = heldStock.find(key);

        const double held =
            reservation == heldStock.end()
                ? 0.0
                : reservation->second;

        const double otherHeld = std::max(
            0.0,
            held - candidateMission.cargoAmount
        );

        const auto& resources = galaxy.getPlanet(
            candidateMission.origin
        ).resources;

        auto stock = resources.find(
            candidateMission.cargoType
        );

        const double available =
            stock == resources.end()
                ? 0.0
                : stock->second;

        if (
            available
            < otherHeld + candidateMission.cargoAmount
        ) {
            replacement.assignments.clear();
        }

        record(
            oldFlight,
            "waiting_plan_cancelled",
            0,
            "Reconsidered before loading cargo"
        );

        releaseRemaining(oldFlight);

        release(
            heldStock,
            key,
            candidateMission.cargoAmount
        );

        dependencies.erase(missionId);

        missions.at(missionId).status =
            MissionStatus::Pending;

        ships.at(shipId).availabilityTime =
            candidateShip.availabilityTime;

        flights.erase(active);

        if (replacement.assignments.empty()) {
            return false;
        }

        acceptPlan(
            replacement,
            repairConfig.minimumReliability
        );

        return true;
    }
        bool hasMission(int id) const {
        return missions.contains(id);
    }

    void addAndAcceptMission(
        const Mission& mission,
        const MissionAssignment& assignment,
        double minimumReliability = 0
    ) {
        if (missions.contains(mission.id)) {
            throw std::invalid_argument(
                "Mission ID already exists"
            );
        }

        const auto& ship = ships.at(
            assignment.spacecraftId
        );

        if (flights.contains(ship.id)) {
            throw std::invalid_argument(
                "Spacecraft is already busy"
            );
        }

        // Validate before registering the mission.
        (void)FlightPlanValidator::validate(
            galaxy,
            ship,
            mission,
            assignment,
            currentTime(),
            heldRoutes,
            heldStock,
            minimumReliability
        );

        ScheduleResult batch;
        batch.assignments.push_back(assignment);

        addMission(mission);

        try {
            acceptPlan(batch, minimumReliability);
        } catch (const std::invalid_argument&) {
            missions.erase(mission.id);
            throw;
        } catch (const std::out_of_range&) {
            missions.erase(mission.id);
            throw;
        }
    }
    void addMission(const Mission& mission) {
        mission.validate(galaxy);

        if (mission.status != MissionStatus::Pending ||
            !missions.emplace(
                mission.id,
                mission
            ).second) {
            throw std::invalid_argument(
                "Simulation requires a new pending mission"
            );
        }
    }

    std::vector<Spacecraft> freeShips() const {
        std::vector<Spacecraft> result;

        for (const auto& [id, ship] : ships) {
            if (ship.operational &&
                !flights.contains(id)) {
                result.push_back(ship);
            }
        }

        return result;
    }

        std::vector<Mission> missionSnapshot() const {
        std::vector<Mission> result;

        for (const auto& entry : missions) {
            result.push_back(entry.second);
        }

        return result;
    }
    std::vector<Mission> pendingMissions() const {
        std::vector<Mission> result;

        for (const auto& [id, mission] : missions) {
            if (mission.status == MissionStatus::Pending) {
                result.push_back(mission);
            }
        }

        return result;
    }

    double cargoOnboard() const {
        double result = 0.0;

        for (const auto& [id, flight] : flights) {
            if (flight.loaded) {
                result += missions.at(
                    flight.plan.missionId
                ).cargoAmount;
            }
        }

        return result;
    }

    void acceptPlan(
        const ScheduleResult& plan,
        double minimumReliability = 0.0
    ) {
        if (!std::isfinite(minimumReliability) ||
            minimumReliability < 0.0 ||
            minimumReliability > 1.0) {
            throw std::invalid_argument(
                "Invalid simulation reliability threshold"
            );
        }

        auto routeCopy = heldRoutes;
        auto stockCopy = heldStock;
        auto dependencyCopy = dependencies;

        std::set<int> shipIds;
        std::set<int> missionIds;

        std::vector<ValidatedFlight> checked;

        for (const auto& assignment : plan.assignments) {
            const auto& ship =
                ships.at(assignment.spacecraftId);

            const auto& mission =
                missions.at(assignment.missionId);

            if (flights.contains(ship.id) ||
                !shipIds.insert(ship.id).second ||
                !missionIds.insert(mission.id).second) {
                throw std::invalid_argument(
                    "Spacecraft or mission assigned more than once"
                );
            }

            auto flight = FlightPlanValidator::validate(
                galaxy,
                ship,
                mission,
                assignment,
                currentTime(),
                routeCopy,
                stockCopy,
                minimumReliability
            );

            stockCopy[{
                mission.origin,
                mission.cargoType
            }] += mission.cargoAmount;

            for (std::size_t i = 1;
                 i < flight.path.size();
                 ++i) {
                routeCopy[{
                    flight.path[i - 1],
                    flight.path[i]
                }] += mission.cargoAmount;
            }

                        dependencyCopy.track(
                mission.id,
                ship.id,
                flight.path
            );
            checked.push_back(std::move(flight));
        }

        heldRoutes.swap(routeCopy);
        heldStock.swap(stockCopy);
                dependencies = std::move(dependencyCopy);

        for (auto& planEntry : checked) {
            int shipId = planEntry.spacecraftId;
            int missionId = planEntry.missionId;

            ships.at(shipId).availabilityTime =
                planEntry.arrivalTime;

            missions.at(missionId).status =
                MissionStatus::Assigned;

            ActiveFlight flight{
                std::move(planEntry),
                ++nextToken,
                0,
                false
            };

            auto& saved = flights.emplace(
                shipId,
                std::move(flight)
            ).first->second;

            ++stats.scheduledMissions;

            record(
                saved,
                "assigned",
                missions.at(missionId).cargoAmount
            );

            enqueue(
                saved.plan.departureTime,
                1,
                saved
            );
        }
    }

    void advanceTo(double targetTime) {
        if (!std::isfinite(targetTime) ||
            targetTime < currentTime()) {
            throw std::invalid_argument(
                "Flight simulation time cannot go backwards"
            );
        }

        while (!events.empty() &&
               events.top().time <= targetTime) {
            Event event = events.top();

            auto flight = flights.find(event.shipId);

            if (flight == flights.end() ||
                flight->second.token != event.token) {
                events.pop();
                continue;
            }

            if (event.time > currentTime()) {
                clock.advanceTo(event.time);
            }

            events.pop();

            if (event.phase == 1) {
                depart(event.shipId);
            } else {
                arrive(event.shipId);
            }
        }

        if (targetTime > currentTime()) {
            clock.advanceTo(targetTime);
        }
    }
};

}