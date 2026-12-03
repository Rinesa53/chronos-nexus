#include "CivilizationScore.h"
#include <cassert>
#include <iostream>
using namespace chronos;
int main() {
    auto simulate = [](bool split) {
        Galaxy galaxy; Planet p{1, "Colony"}; p.population = 1000;
        p.resources["food"] = 0; p.storageCapacity["food"] = 100; p.consumption["food"] = 10;
        galaxy.addPlanet(p);
        FlightExecutionOptions options; options.resources.mortalityPerShortageDay = 0.1;
        FlightSimulator flights(galaxy, {}, {}, 0, options);
        std::vector<ResourceDefinition> definitions{{"food", 1, true}};
        auto baseline = CivilizationBaseline::capture(galaxy, definitions);
        if (split) flights.advanceTo(0.5);
        flights.advanceTo(1);
        assert(galaxy.getPlanet(1).population == 904);
        assert(flights.resourceStatistics().populationLost == 96);
        auto score = scoreCivilization(flights, baseline, definitions, {}, 10, 100, 100, 1000, 1);
        assert(score.populationSurvivalRate == 0.904);
        assert(score.resourceSecurity == 0);
        assert(std::isfinite(score.total));
        return score.total;
    };
    assert(simulate(false) == simulate(true));
    Galaxy galaxy; Planet p{1, "Earth"}; p.population = 1000; galaxy.addPlanet(p);
    FlightSimulator flights(galaxy, {}, {});
    auto baseline = CivilizationBaseline::capture(galaxy, {});
    auto partial = scoreCivilization(flights, baseline, {}, {}, 0, 100, 0, 0, 10);
    assert(partial.horizonCoverage == 0 && partial.total <= 0);
    std::cout << "All civilization score tests passed!\n";
}
