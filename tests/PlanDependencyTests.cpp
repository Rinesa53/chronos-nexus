#include "PlanDependencyIndex.h"

#include <cassert>
#include <iostream>

using namespace chronos;

void testDirectedRoutes() {
    PlanDependencyIndex index;

    index.track(10, 1, {1, 2, 3});
    index.track(20, 2, {3, 2, 1});

    EventEffects effects;
    effects.kind = "route_blocked";
    effects.routes.push_back({1, 2});

    assert(
        index.affected(effects) == std::set<int>{10}
    );

    std::cout << "[PASS] Directed route dependencies\n";
}

void testPlanetShipAndMissionDependencies() {
    PlanDependencyIndex index;

    index.track(10, 1, {1, 2, 3});
    index.track(20, 2, {4, 5});

    EventEffects effects;
    effects.planetIds.push_back(2);

    assert(
        index.affected(effects) == std::set<int>{10}
    );

    effects.spacecraftIds.push_back(2);
    effects.missionIds.push_back(30);

    const std::set<int> expected{10, 20, 30};

    assert(index.affected(effects) == expected);

    std::cout
        << "[PASS] Planet, ship and mission dependencies\n";
}

void testReplacementAndRemoval() {
    PlanDependencyIndex index;

    index.track(10, 1, {1, 2});

    // Replace the same mission's plan.
    index.track(10, 2, {3, 4});

    EventEffects oldDependencies;
    oldDependencies.routes.push_back({1, 2});
    oldDependencies.spacecraftIds.push_back(1);
    oldDependencies.planetIds.push_back(1);

    assert(index.affected(oldDependencies).empty());

    EventEffects currentDependencies;
    currentDependencies.routes.push_back({3, 4});

    assert(
        index.affected(currentDependencies)
        == std::set<int>{10}
    );

    index.erase(10);
    index.erase(10);

    assert(index.affected(currentDependencies).empty());
    assert(index.size() == 0);

    std::cout
        << "[PASS] Replacement removes stale dependencies\n";
}

void testBroadChangesAndFailedEvents() {
    PlanDependencyIndex index;

    index.track(10, 1, {1, 2});
    index.track(20, 2, {3, 4});

    const std::set<int> expected{10, 20};

    DynamicEventRecord record;
    record.effects.graphStructureChanged = true;

    // A failed event must not invalidate any plan.
    assert(index.affected(record).empty());

    record.applied = true;

    assert(index.affected(record) == expected);

    record.effects.graphStructureChanged = false;
    record.effects.kind = "route_opened";
    record.effects.mayImproveAlternatives = true;
    assert(index.affected(record) == expected);

    record.effects.kind = "route_updated";
    record.effects.routes.push_back({1, 2});
    assert(index.affected(record) == expected);

    record.effects.mayImproveAlternatives = false;
    assert(index.affected(record) == std::set<int>{10});

    std::cout
        << "[PASS] Broad changes and failed events\n";
}

void testInvalidReplacementPreservesIndex() {
    PlanDependencyIndex index;

    index.track(10, 1, {1, 2});

    bool rejected = false;

    try {
        index.track(10, 2, {});
    } catch (const std::invalid_argument&) {
        rejected = true;
    }

    assert(rejected);

    EventEffects effects;
    effects.spacecraftIds.push_back(1);

    assert(
        index.affected(effects) == std::set<int>{10}
    );

    assert(index.size() == 1);

    std::cout
        << "[PASS] Invalid replacement preserves index\n";
}

int main() {
    testDirectedRoutes();
    testPlanetShipAndMissionDependencies();
    testReplacementAndRemoval();
    testBroadChangesAndFailedEvents();
    testInvalidReplacementPreservesIndex();

    std::cout << "All plan dependency tests passed!\n";

    return 0;
}