#pragma once

#include "DynamicEvent.h"
#include "MissionScheduler.h"

#include <map>
#include <set>
#include <stdexcept>
#include <utility>
#include <vector>

namespace chronos {

class PlanDependencyIndex {
private:
    using Ids = std::set<int>;
    using Edge = std::pair<int, int>;

    struct Dependencies {
        int shipId;
        Ids planets;
        std::set<Edge> routes;
    };

    std::map<int, Dependencies> plans;

    std::map<int, Ids> byPlanet;
    std::map<int, Ids> byShip;
    std::map<Edge, Ids> byRoute;

    template <typename Key>
    static void detach(
        std::map<Key, Ids>& index,
        const Key& key,
        int missionId
    ) {
        auto found = index.find(key);

        if (found == index.end()) {
            return;
        }

        found->second.erase(missionId);

        if (found->second.empty()) {
            index.erase(found);
        }
    }

    template <typename Key>
    static void collect(
        const std::map<Key, Ids>& index,
        const Key& key,
        Ids& result
    ) {
        auto found = index.find(key);

        if (found != index.end()) {
            result.insert(
                found->second.begin(),
                found->second.end()
            );
        }
    }

public:
    std::size_t size() const {
        return plans.size();
    }

    bool contains(int missionId) const {
        return plans.contains(missionId);
    }

    void erase(int missionId) {
        auto found = plans.find(missionId);

        if (found == plans.end()) {
            return;
        }

        const auto& dependencies = found->second;

        detach(
            byShip,
            dependencies.shipId,
            missionId
        );

        for (int planet : dependencies.planets) {
            detach(byPlanet, planet, missionId);
        }

        for (const auto& route : dependencies.routes) {
            detach(byRoute, route, missionId);
        }

        plans.erase(found);
    }

    void track(
        int missionId,
        int shipId,
        const std::vector<int>& path
    ) {
        if (path.empty()) {
            throw std::invalid_argument(
                "Cannot index an empty plan path"
            );
        }

        Dependencies dependencies{shipId, {}, {}};

        dependencies.planets.insert(
            path.begin(),
            path.end()
        );

        for (std::size_t i = 1; i < path.size(); ++i) {
            dependencies.routes.emplace(
                path[i - 1],
                path[i]
            );
        }

        // Remove the previous version of this mission's plan.
        erase(missionId);

        plans.emplace(missionId, dependencies);

        byShip[shipId].insert(missionId);

        for (int planet : dependencies.planets) {
            byPlanet[planet].insert(missionId);
        }

        for (const auto& route : dependencies.routes) {
            byRoute[route].insert(missionId);
        }
    }

    void track(const MissionAssignment& assignment) {
        if (
            !assignment.evaluation.feasible
            || !assignment.evaluation.route.found
        ) {
            throw std::invalid_argument(
                "Cannot index an infeasible assignment"
            );
        }

        track(
            assignment.missionId,
            assignment.spacecraftId,
            assignment.evaluation.route.path
        );
    }

    std::set<int> affected(const EventEffects& effects) const {
        Ids result(
            effects.missionIds.begin(),
            effects.missionIds.end()
        );

        // A new or improved connection may help any tracked plan.
        const bool broadChange =
            effects.graphStructureChanged
            || effects.kind == "route_opened"
            || effects.kind == "route_updated";

        if (broadChange) {
            for (const auto& entry : plans) {
                result.insert(entry.first);
            }

            return result;
        }

        for (int planet : effects.planetIds) {
            collect(byPlanet, planet, result);
        }

        for (int ship : effects.spacecraftIds) {
            collect(byShip, ship, result);
        }

        for (const auto& route : effects.routes) {
            collect(byRoute, route, result);
        }

        return result;
    }

    std::set<int> affected(
        const DynamicEventRecord& record
    ) const {
        if (!record.applied) {
            return {};
        }

        return affected(record.effects);
    }
};

}