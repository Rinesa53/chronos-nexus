#include "Galaxy.h"
#include "UncertaintyModel.h"

#include <cassert>
#include <cmath>
#include <iostream>
#include <limits>

using namespace chronos;

Route uncertainRoute() {
    Route route{
        1, 2, 1, 10, 1, 0.12, 100, 0.96
    };

    route.minimumTravelTime = 8;
    route.maximumTravelTime = 15;

    return route;
}

void testFixedTimeCompatibility() {
    Route route{
        1, 2, 1, 10, 1, 0, 100, 1
    };

    UncertaintyModel model(42);

    for (int i = 0; i < 20; ++i) {
        auto sample = model.sampleRoute(route, 2);

        assert(sample.duration == 5);
        assert(!sample.routeFailed);
    }

    std::cout
        << "[PASS] Fixed travel time compatibility\n";
}

void testSeedReproducibilityAndBounds() {
    auto route = uncertainRoute();

    UncertaintyModel first(42);
    UncertaintyModel second(42);

    for (int i = 0; i < 200; ++i) {
        auto a = first.sampleRoute(route);
        auto b = second.sampleRoute(route);

        assert(a.duration == b.duration);
        assert(a.routeFailed == b.routeFailed);
        assert(a.duration >= 8);
        assert(a.duration <= 15);
    }

    first.reset(42);

    UncertaintyModel original(42);

    assert(
        first.sampleRoute(route).duration
        == original.sampleRoute(route).duration
    );

    std::cout
        << "[PASS] Seed reproducibility and bounds\n";
}

void testExpectedTimeIsPreserved() {
    auto route = uncertainRoute();

    UncertaintyModel model(123);

    double total = 0;

    for (int i = 0; i < 50000; ++i) {
        total += model.sampleRoute(route).duration;
    }

    assert(
        std::abs(total / 50000 - 10) < 0.1
    );

    std::cout
        << "[PASS] Expected time preserved instead of midpoint\n";
}

void testProbabilityEndpoints() {
    auto route = uncertainRoute();

    UncertaintyModel model(7);

    route.reliability = 0;

    assert(model.sampleRoute(route).routeFailed);

    route.reliability = 1;

    assert(!model.sampleRoute(route).routeFailed);

    assert(!model.spacecraftSurvives(0));
    assert(model.spacecraftSurvives(1));

    std::cout << "[PASS] Probability endpoints\n";
}

void testInvalidBoundsPreserveGraph() {
    Galaxy galaxy;

    galaxy.addPlanet({1, "Earth"});
    galaxy.addPlanet({2, "Mars"});

    auto route = uncertainRoute();

    galaxy.addRoute(route);

    route.minimumTravelTime = 12;

    bool rejected = false;

    try {
        galaxy.replaceRoute(route);
    } catch (const std::invalid_argument&) {
        rejected = true;
    }

    assert(rejected);
    assert(galaxy.getRouteCount() == 1);

    assert(
        galaxy.getNeighbors(1).at(0)
            .minimumTravelTime == 8
    );

    route = uncertainRoute();

    route.maximumTravelTime =
        std::numeric_limits<double>::infinity();

    rejected = false;

    try {
        UncertaintyModel::validateRoute(route);
    } catch (const std::invalid_argument&) {
        rejected = true;
    }

    assert(rejected);

    std::cout
        << "[PASS] Invalid bounds preserve graph\n";
}

void testInvalidSpeedRejected() {
    auto route = uncertainRoute();

    UncertaintyModel model;

    bool rejected = false;

    try {
        model.sampleRoute(route, 0);
    } catch (const std::invalid_argument&) {
        rejected = true;
    }

    assert(rejected);

    std::cout << "[PASS] Invalid speed rejected\n";
}

int main() {
    testFixedTimeCompatibility();
    testSeedReproducibilityAndBounds();
    testExpectedTimeIsPreserved();
    testProbabilityEndpoints();
    testInvalidBoundsPreserveGraph();
    testInvalidSpeedRejected();

    std::cout << "All uncertainty model tests passed!\n";

    return 0;
}