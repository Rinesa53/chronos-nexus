#include "Scenario.h"
#include <cassert>
#include <iostream>
using namespace chronos;
std::string validScenario() {
    return "CHRONOS_NEXUS 1\nSIMULATION 10 1 0\nRESOURCE \"food\" 1.5 1\n"
        "PLANET 1 \"Earth\" 0 0 0 100 1 1 1\nSTOCK 1 \"food\" 100 1 1 200\n"
        "PLANET 2 \"Station\" 2 1 1 0 1 1 1\nSTOCK 2 \"food\" 0 0 0 100\n"
        "ROUTE 1 2 1 1 1 0 100 1 1 0 0.8 1.5\n"
        "SHIP 1 \"Explorer\" 1 20 20 20 1 1 0 1 1 \"cargo\"\n"
        "MISSION 1 1 2 \"food\" 10 5 1 2.5 1 \"cargo\"\n"
        "FLEET 1 \"Fleet\" 1 1\nSUPPLY 1 2 \"food\" 10 0 0 1 0 0 0 1\n"
        "EVENT 1 2 \"Blocked\" 0.8 ROUTE_AVAILABILITY 1 2 0\n";
}
int main() {
    std::istringstream input(validScenario()+"END\n"); auto scenario = readScenario(input);
    assert(scenario.galaxy.getPlanetCount() == 2 && scenario.galaxy.getRouteCount() == 1);
    assert(scenario.galaxy.getPlanet(2).kind == LocationKind::Station);
    assert(scenario.resources.at(0).importance == 1.5 && scenario.resources.at(0).essential);
    assert(scenario.missions.at(0).importance == 2.5);
    assert(scenario.events.at(0).severity == 0.8);
    assert(scenario.fleets.at(0).spacecraftIds.at(0) == 1);
    for (const std::string& bad : {
        "STOCK 1 \"food\" 1 1 1 100\n", "ROUTE 2 1 1 1 1 0 100 2 1 0 0 0\n",
        "EVENT 2 1 \"x\" 1 UNKNOWN\n", "PLANET 3 \"bad\" 9 0 0 1 1 1 1\n",
        "FLEET 2 \"duplicate member\" 1 1\n", "RESOURCE \"food\" 1 1\n"}) {
        std::istringstream broken(validScenario()+bad+"END\n"); bool rejected = false;
        try { readScenario(broken); } catch (const std::invalid_argument&) { rejected = true; }
        assert(rejected);
    }
    std::istringstream missing(validScenario()); bool rejected = false;
    try { readScenario(missing); } catch (const std::invalid_argument&) { rejected = true; }
    assert(rejected);
    std::cout << "All scenario parser tests passed!\n";
}
