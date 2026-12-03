#pragma once
#include "CivilizationSimulator.h"
#include "CivilizationScore.h"
#include <iomanip>
#include <istream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace chronos {
struct Fleet { int id = 0; std::string name; std::vector<int> spacecraftIds; };
struct SupplyPolicyInput { int id = 0; SupplyRequest request; };
struct Scenario {
    Galaxy galaxy;
    std::vector<ResourceDefinition> resources;
    std::vector<Spacecraft> ships;
    std::vector<Mission> missions;
    std::vector<Facility> facilities;
    std::vector<DynamicEvent> events;
    std::vector<Fleet> fleets;
    std::vector<SupplyPolicyInput> policies;
    double horizon = 20, decisionInterval = 1;
    int constructionBudget = 0;
};
inline bool readBool(std::istream& in) {
    int value = -1; in >> value;
    if (!in || (value != 0 && value != 1)) throw std::invalid_argument("Boolean must be 0 or 1");
    return value != 0;
}
inline std::size_t readCount(std::istream& in, std::size_t maximum = 1000000) {
    long long value = -1; in >> value;
    if (!in || value < 0 || static_cast<unsigned long long>(value) > maximum)
        throw std::invalid_argument("Invalid collection count");
    return static_cast<std::size_t>(value);
}
inline Route readRoute(std::istream& in) {
    Route route{};
    in >> route.from >> route.to >> route.distance >> route.travelTime >> route.fuelCost
       >> route.risk >> route.capacity >> route.reliability;
    route.available = readBool(in); route.wormhole = readBool(in);
    in >> route.minimumTravelTime >> route.maximumTravelTime;
    if (!in) throw std::invalid_argument("Invalid route fields");
    return route;
}
inline Planet readPlanet(std::istream& in, bool withResources = false) {
    Planet planet{};
    int kind = -1;
    in >> planet.id >> std::quoted(planet.name) >> kind >> planet.x >> planet.y >> planet.population
       >> planet.technologyLevel >> planet.defenseLevel >> planet.strategicImportance;
    if (!in || kind < 0 || kind > 2) throw std::invalid_argument("Invalid location fields or kind");
    planet.kind = static_cast<LocationKind>(kind);
    if (withResources) {
        auto count = readCount(in, 1000);
        for (std::size_t i = 0; i < count; ++i) {
            std::string name; double stock = 0, production = 0, consumption = 0, capacity = 0;
            in >> std::quoted(name) >> stock >> production >> consumption >> capacity;
            if (!planet.resources.emplace(name, stock).second) throw std::invalid_argument("Duplicate planet resource");
            planet.production[name] = production; planet.consumption[name] = consumption; planet.storageCapacity[name] = capacity;
        }
    }
    Galaxy::validatePlanetState(planet);
    return planet;
}
inline std::vector<std::string> readCapabilities(std::istream& in) {
    const auto count = readCount(in, 64);
    std::vector<std::string> result;
    for (std::size_t i = 0; i < count; ++i) {
        std::string capability; in >> std::quoted(capability);
        result.push_back(capability);
    }
    return result;
}
inline Mission readMission(std::istream& in) {
    Mission mission;
    in >> mission.id >> mission.origin >> mission.destination >> std::quoted(mission.cargoType)
       >> mission.cargoAmount >> mission.deadline >> mission.priority >> mission.importance;
    mission.requiredCapabilities = readCapabilities(in);
    if (!in) throw std::invalid_argument("Invalid mission fields");
    return mission;
}
inline Spacecraft readShip(std::istream& in) {
    Spacecraft ship;
    in >> ship.id >> std::quoted(ship.name) >> ship.currentLocation >> ship.cargoCapacity
       >> ship.fuelCapacity >> ship.currentFuel >> ship.speed >> ship.reliability
       >> ship.availabilityTime >> ship.operatingCost;
    ship.capabilities = readCapabilities(in);
    if (!in) throw std::invalid_argument("Invalid spacecraft fields");
    return ship;
}
inline DynamicEvent readEvent(std::istream& in) {
    DynamicEvent event;
    std::string type;
    in >> event.id >> event.time >> std::quoted(event.label) >> event.severity >> type;
    if (type == "ROUTE_AVAILABILITY") {
        RouteAvailabilityEvent e; in >> e.from >> e.to; e.available = readBool(in); event.payload = e;
    } else if (type == "WORMHOLE_COLLAPSE") {
        WormholeCollapseEvent e; in >> e.from >> e.to; event.payload = e;
    } else if (type == "ROUTE_UPDATE") event.payload = RouteUpdateEvent{readRoute(in)};
    else if (type == "NEW_ROUTE") event.payload = NewRouteEvent{readRoute(in)};
    else if (type == "STOCK_CHANGE") {
        ResourceStockChangeEvent e; in >> e.planetId >> std::quoted(e.resource) >> e.amountChange; event.payload = e;
    } else if (type == "RATE_CHANGE") {
        ResourceRateChangeEvent e;
        in >> e.planetId >> std::quoted(e.resource) >> e.productionPerDay >> e.consumptionPerDay; event.payload = e;
    } else if (type == "PLANET_UPDATE") event.payload = PlanetUpdateEvent{readPlanet(in, true)};
    else if (type == "NEW_PLANET") event.payload = NewPlanetEvent{readPlanet(in, true)};
    else if (type == "NEW_MISSION") event.payload = NewMissionEvent{readMission(in)};
    else if (type == "SHIP_BREAKDOWN") { ShipBreakdownEvent e; in >> e.spacecraftId; event.payload = e; }
    else if (type == "SHIP_DESTROYED") { ShipDestroyedEvent e; in >> e.spacecraftId; event.payload = e; }
    else if (type == "SHIP_REPAIRED") { ShipRepairedEvent e; in >> e.spacecraftId; event.payload = e; }
    else throw std::invalid_argument("Unknown dynamic event type");
    if (!in || !std::isfinite(event.severity) || event.severity < 0 || event.id < 0 || !std::isfinite(event.time) || event.time < 0)
        throw std::invalid_argument("Invalid dynamic event fields");
    return event;
}
inline Scenario readScenario(std::istream& input, ExecutionBudget* budget = nullptr) {
    Scenario scenario;
    std::string line;
    std::size_t lineNumber = 0;
    bool header = false, simulation = false, ended = false;
    std::set<int> shipIds, missionIds, eventIds, facilityIds, fleetIds, policyIds;
    std::set<std::string> resourceIds;
    std::set<std::pair<int, std::string>> inventoryKeys, policyKeys;
    while (std::getline(input, line)) {
        ++lineNumber;
        budgetCheckpoint(budget);
        if (line.size() > 4 * 1024 * 1024) throw std::invalid_argument("Input line too large");
        std::istringstream row(line);
        std::string tag; row >> tag;
        if (tag.empty() || tag.front() == '#') continue;
        try {
            if (ended) throw std::invalid_argument("Data after END");
            if (!header) {
                int version = 0; row >> version;
                if (tag != "CHRONOS_NEXUS" || version != 1) throw std::invalid_argument("Expected CHRONOS_NEXUS 1");
                header = true;
            } else if (tag == "SIMULATION") {
                if (simulation) throw std::invalid_argument("Duplicate simulation configuration");
                row >> scenario.horizon >> scenario.decisionInterval >> scenario.constructionBudget;
                if (!std::isfinite(scenario.horizon) || scenario.horizon < 0 || !std::isfinite(scenario.decisionInterval)
                    || scenario.decisionInterval <= 0 || scenario.constructionBudget < 0)
                    throw std::invalid_argument("Invalid simulation configuration");
                simulation = true;
            } else if (tag == "RESOURCE") {
                ResourceDefinition resource;
                row >> std::quoted(resource.name) >> resource.importance;
                resource.essential = readBool(row);
                if (resource.name.empty() || !std::isfinite(resource.importance) || resource.importance <= 0
                    || !resourceIds.insert(resource.name).second) throw std::invalid_argument("Invalid or duplicate resource");
                scenario.resources.push_back(resource);
            } else if (tag == "PLANET") scenario.galaxy.addPlanet(readPlanet(row));
            else if (tag == "STOCK") {
                int id = 0; std::string resource; double stock = 0, production = 0, consumption = 0, capacity = 0;
                row >> id >> std::quoted(resource) >> stock >> production >> consumption >> capacity;
                if (!resourceIds.contains(resource) || !inventoryKeys.insert({id, resource}).second)
                    throw std::invalid_argument("Unknown or duplicate stock resource");
                Planet planet = scenario.galaxy.getPlanet(id);
                planet.resources[resource] = stock; planet.production[resource] = production;
                planet.consumption[resource] = consumption; planet.storageCapacity[resource] = capacity;
                scenario.galaxy.replacePlanetState(std::move(planet));
            } else if (tag == "ROUTE") scenario.galaxy.addRoute(readRoute(row));
            else if (tag == "SHIP") {
                auto ship = readShip(row); ship.validate(scenario.galaxy);
                if (!shipIds.insert(ship.id).second) throw std::invalid_argument("Duplicate spacecraft ID");
                scenario.ships.push_back(std::move(ship));
            } else if (tag == "MISSION") {
                auto mission = readMission(row); mission.validate(scenario.galaxy);
                if (!resourceIds.contains(mission.cargoType) || !missionIds.insert(mission.id).second)
                    throw std::invalid_argument("Unknown mission resource or duplicate mission ID");
                scenario.missions.push_back(std::move(mission));
            } else if (tag == "FACILITY") {
                Facility facility; int type = -1;
                row >> facility.id >> facility.planetId >> std::quoted(facility.name) >> type
                    >> facility.constructionCost >> facility.constructionTime >> facility.strategicValue
                    >> facility.populationImpact >> facility.energyImpact >> facility.technologyImpact >> facility.defenseImpact;
                if (type < 0 || type > 7) throw std::invalid_argument("Invalid facility type");
                facility.type = static_cast<FacilityType>(type);
                auto count = readCount(row, 1000);
                for (std::size_t i = 0; i < count; ++i) {
                    std::string resource; double impact = 0;
                    row >> std::quoted(resource) >> impact;
                    if (!resourceIds.contains(resource) || !facility.productionImpact.emplace(resource, impact).second)
                        throw std::invalid_argument("Invalid facility resource");
                }
                facility.validate(scenario.galaxy);
                if (!facilityIds.insert(facility.id).second) throw std::invalid_argument("Duplicate facility ID");
                scenario.facilities.push_back(std::move(facility));
            } else if (tag == "FLEET") {
                Fleet fleet; row >> fleet.id >> std::quoted(fleet.name);
                auto count = readCount(row);
                for (std::size_t i = 0; i < count; ++i) { int id = 0; row >> id; fleet.spacecraftIds.push_back(id); }
                if (fleet.id < 0 || fleet.name.empty() || !fleetIds.insert(fleet.id).second)
                    throw std::invalid_argument("Invalid fleet identity");
                scenario.fleets.push_back(std::move(fleet));
            } else if (tag == "SUPPLY") {
                SupplyPolicyInput policy;
                row >> policy.id >> policy.request.destination >> std::quoted(policy.request.resource)
                    >> policy.request.horizonDays >> policy.request.safetyStock >> policy.request.minimumReliability
                    >> policy.request.weights.distance >> policy.request.weights.fuel
                    >> policy.request.weights.time >> policy.request.weights.risk;
                bool robust = readBool(row);
                policy.request.weights.timePolicy = robust ? TravelTimePolicy::UpperBound : TravelTimePolicy::Expected;
                if (!resourceIds.contains(policy.request.resource) || !policyIds.insert(policy.id).second
                    || !policyKeys.insert({policy.request.destination, policy.request.resource}).second)
                    throw std::invalid_argument("Duplicate supply policy or unknown resource");
                scenario.policies.push_back(std::move(policy));
            } else if (tag == "EVENT") {
                auto event = readEvent(row);
                if (!eventIds.insert(event.id).second) throw std::invalid_argument("Duplicate event ID");
                scenario.events.push_back(std::move(event));
            } else if (tag == "END") ended = true;
            else throw std::invalid_argument("Unknown input record: " + tag);
            if (!row) throw std::invalid_argument("Missing or invalid fields");
            std::string extra;
            if (row >> extra) throw std::invalid_argument("Unexpected trailing fields");
        } catch (const BudgetStopped&) { throw; }
        catch (const std::exception& error) {
            throw std::invalid_argument("Input line " + std::to_string(lineNumber) + ": " + error.what());
        }
    }
    if (!input.eof()) throw std::runtime_error("Input stream read failure");
    if (!header || !simulation || !ended || scenario.galaxy.getPlanetCount() == 0 || scenario.resources.empty())
        throw std::invalid_argument("Incomplete scenario");
    std::set<int> fleetMembers;
    for (const auto& fleet : scenario.fleets)
        for (int ship : fleet.spacecraftIds)
            if (!shipIds.contains(ship) || !fleetMembers.insert(ship).second)
                throw std::invalid_argument("Unknown spacecraft or duplicate fleet membership");
    return scenario;
}
}
