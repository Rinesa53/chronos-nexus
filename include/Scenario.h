#pragma once
#include "CivilizationSimulator.h"
#include "CivilizationScore.h"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <iomanip>
#include <istream>
#include <new>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>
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
    if (!in.eof()) {
        in >> std::ws;
        if (!in.eof()) {
            std::string tag;
            MissionRoutingPolicy policy;
            in >> tag >> policy.distance >> policy.fuel >> policy.time
               >> policy.risk >> policy.minimumReliability;
            if (!in || tag != "ROUTING") throw std::invalid_argument("Invalid mission routing policy");
            policy.validate();
            mission.routingPolicy = policy;
        }
    }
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

namespace scenario_detail {
class Fields {
    std::string_view rest;

    static bool isWhitespace(char c) {
        return c == ' ' || (c >= '\t' && c <= '\r');
    }

    void skipWhitespace() {
        while (!rest.empty() && isWhitespace(rest.front())) rest.remove_prefix(1);
    }

public:
    explicit Fields(std::string_view line) : rest(line) {}
    std::string_view remaining() const { return rest; }
    bool empty() const { return std::ranges::all_of(rest, isWhitespace); }

    std::string_view token() {
        skipWhitespace();
        const auto end = std::ranges::find_if(rest, isWhitespace);
        const auto word = rest.substr(0, static_cast<std::size_t>(end - rest.begin()));
        rest.remove_prefix(word.size());
        return word;
    }

    template<class Number>
    bool number(Number& value) {
        skipWhitespace();
        if (rest.empty()) return false;
        const char* begin = rest.data();
        const char* end = begin + rest.size();
        const auto result = std::from_chars(begin, end, value);
        if (result.ec != std::errc{} || (result.ptr != end && !isWhitespace(*result.ptr))) return false;
        rest.remove_prefix(static_cast<std::size_t>(result.ptr - begin));
        if constexpr (std::is_floating_point_v<Number>) return std::isfinite(value);
        return true;
    }

    bool text(std::string& value) {
        skipWhitespace();
        if (rest.empty()) return false;
        if (rest.front() != '"') {
            value.assign(token());
            return true;
        }

        // Quoted strings with escapes are decoded by the stream parser.
        const auto end = rest.find_first_of("\"\\", 1);
        if (end == std::string_view::npos || rest[end] != '"') return false;
        value.assign(rest.substr(1, end - 1));
        rest.remove_prefix(end + 1);
        return rest.empty() || isWhitespace(rest.front());
    }
};

struct StockRecord {
    int planetId = 0;
    std::string resource;
    double stock = 0, production = 0, consumption = 0, capacity = 0;
};

inline bool readCommonRoute(Fields& row, Route& route) {
    int available, wormhole;
    if (!(row.number(route.from) && row.number(route.to) && row.number(route.distance)
        && row.number(route.travelTime) && row.number(route.fuelCost) && row.number(route.risk)
        && row.number(route.capacity) && row.number(route.reliability) && row.number(available)
        && row.number(wormhole) && row.number(route.minimumTravelTime)
        && row.number(route.maximumTravelTime) && row.empty())) return false;
    if ((available != 0 && available != 1) || (wormhole != 0 && wormhole != 1)) return false;
    route.available = available != 0;
    route.wormhole = wormhole != 0;
    return true;
}

inline bool readCommonPlanet(Fields& row, Planet& planet) {
    int kind;
    if (!(row.number(planet.id) && row.text(planet.name) && row.number(kind) && kind >= 0 && kind <= 2
        && row.number(planet.x) && row.number(planet.y) && row.number(planet.population)
        && row.number(planet.technologyLevel) && row.number(planet.defenseLevel)
        && row.number(planet.strategicImportance) && row.empty())) return false;
    planet.kind = static_cast<LocationKind>(kind);
    return true;
}

inline bool readCommonStock(Fields& row, StockRecord& stock) {
    return row.number(stock.planetId) && row.text(stock.resource) && row.number(stock.stock)
        && row.number(stock.production) && row.number(stock.consumption)
        && row.number(stock.capacity) && row.empty();
}

inline bool readCommonCapabilities(Fields& row, std::vector<std::string>& capabilities) {
    int count;
    if (!row.number(count) || count < 0 || count > 64) return false;
    capabilities.clear();
    for (int i = 0; i < count; ++i) {
        std::string capability;
        if (!row.text(capability)) return false;
        capabilities.push_back(std::move(capability));
    }
    return true;
}

inline bool readCommonShip(Fields& row, Spacecraft& ship) {
    return row.number(ship.id) && row.text(ship.name) && row.number(ship.currentLocation)
        && row.number(ship.cargoCapacity) && row.number(ship.fuelCapacity) && row.number(ship.currentFuel)
        && row.number(ship.speed) && row.number(ship.reliability) && row.number(ship.availabilityTime)
        && row.number(ship.operatingCost) && readCommonCapabilities(row, ship.capabilities) && row.empty();
}

inline bool readCommonMission(Fields& row, Mission& mission) {
    return row.number(mission.id) && row.number(mission.origin) && row.number(mission.destination)
        && row.text(mission.cargoType) && row.number(mission.cargoAmount) && row.number(mission.deadline)
        && row.number(mission.priority) && row.number(mission.importance)
        && readCommonCapabilities(row, mission.requiredCapabilities) && row.empty();
}
} // namespace scenario_detail

inline Scenario readScenario(std::istream& input, ExecutionBudget* budget = nullptr) {
    Scenario scenario;
    std::string line;
    std::size_t lineNumber = 0;
    bool header = false, simulation = false, ended = false;
    std::set<int> shipIds, missionIds, eventIds, facilityIds, fleetIds, policyIds;
    std::set<std::string> resourceIds;
    std::set<std::pair<int, std::string>> inventoryKeys, policyKeys;
    auto addStock = [&](const scenario_detail::StockRecord& stock) {
        if (!resourceIds.contains(stock.resource) || !inventoryKeys.insert({stock.planetId, stock.resource}).second)
            throw std::invalid_argument("Unknown or duplicate stock resource");
        Planet planet = scenario.galaxy.getPlanet(stock.planetId);
        planet.resources[stock.resource] = stock.stock;
        planet.production[stock.resource] = stock.production;
        planet.consumption[stock.resource] = stock.consumption;
        planet.storageCapacity[stock.resource] = stock.capacity;
        scenario.galaxy.replacePlanetState(std::move(planet));
    };
    auto addShip = [&](Spacecraft ship) {
        ship.validate(scenario.galaxy);
        if (!shipIds.insert(ship.id).second) throw std::invalid_argument("Duplicate spacecraft ID");
        scenario.ships.push_back(std::move(ship));
    };
    auto addMission = [&](Mission mission) {
        mission.validate(scenario.galaxy);
        if (!resourceIds.contains(mission.cargoType) || !missionIds.insert(mission.id).second)
            throw std::invalid_argument("Unknown mission resource or duplicate mission ID");
        scenario.missions.push_back(std::move(mission));
    };
    while (std::getline(input, line)) {
        ++lineNumber;
        budgetCheckpoint(budget);
        if (line.size() > 4 * 1024 * 1024) throw std::invalid_argument("Input line too large");
        scenario_detail::Fields fields(line);
        const auto tag = fields.token();
        if (tag.empty() || tag.front() == '#') continue;
        const auto arguments = fields.remaining();
        try {
            if (ended) throw std::invalid_argument("Data after END");
            // Use the same model validation after either decoder. Retain the
            // stream decoder for optional clauses and less common input forms.
            if (header && tag == "ROUTE") {
                Route route{};
                if (scenario_detail::readCommonRoute(fields, route)) {
                    scenario.galaxy.addRoute(route);
                    continue;
                }
            } else if (header && tag == "PLANET") {
                Planet planet{};
                if (scenario_detail::readCommonPlanet(fields, planet)) {
                    Galaxy::validatePlanetState(planet);
                    scenario.galaxy.addPlanet(planet);
                    continue;
                }
            } else if (header && tag == "STOCK") {
                scenario_detail::StockRecord stock;
                if (scenario_detail::readCommonStock(fields, stock)) {
                    addStock(stock);
                    continue;
                }
            } else if (header && tag == "SHIP") {
                Spacecraft ship;
                if (scenario_detail::readCommonShip(fields, ship)) {
                    addShip(std::move(ship));
                    continue;
                }
            } else if (header && tag == "MISSION") {
                Mission mission;
                if (scenario_detail::readCommonMission(fields, mission)) {
                    addMission(std::move(mission));
                    continue;
                }
            }

            std::istringstream row{std::string(arguments)};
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
                scenario_detail::StockRecord stock;
                row >> stock.planetId >> std::quoted(stock.resource) >> stock.stock
                    >> stock.production >> stock.consumption >> stock.capacity;
                addStock(stock);
            } else if (tag == "ROUTE") scenario.galaxy.addRoute(readRoute(row));
            else if (tag == "SHIP") addShip(readShip(row));
            else if (tag == "MISSION") addMission(readMission(row));
            else if (tag == "FACILITY") {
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
            else throw std::invalid_argument("Unknown input record: " + std::string(tag));
            if (!row) throw std::invalid_argument("Missing or invalid fields");
            std::string extra;
            if (row >> extra) throw std::invalid_argument("Unexpected trailing fields");
        } catch (const BudgetStopped&) { throw; }
        catch (const std::bad_alloc&) { throw; }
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
