
#include "Galaxy.h"
#include "UncertaintyModel.h"

#include <cmath>
#include <algorithm>
#include <stdexcept>
#include <utility>

namespace chronos {

namespace {
void validateStock(const Planet& planet, const std::string& resource, double amount) {
    const auto entry = planet.storageCapacity.find(resource);
    const double capacity = entry == planet.storageCapacity.end() ? 0.0 : entry->second;
    if (resource.empty() || !std::isfinite(amount) || amount < 0.0 ||
        !std::isfinite(capacity) || capacity < 0.0 || amount > capacity)
        throw std::invalid_argument("Invalid replacement resource inventory");
}
}

void Galaxy::addPlanet(const Planet& planet) {
    if (planets.contains(planet.id)) {
        throw std::invalid_argument("Planet ID already exists");
    }

    planets.emplace(planet.id, planet);
    adjacency.emplace(planet.id, std::vector<Route>{});
}

void Galaxy::addRoute(const Route& route) {
    if (!hasPlanet(route.from) || !hasPlanet(route.to)) {
        throw std::invalid_argument("Unknown planet");
    }

    if (route.from == route.to) {
        throw std::invalid_argument("Self routes not supported");
    }

    if (!std::isfinite(route.distance) || route.distance < 0 ||
        !std::isfinite(route.travelTime) || route.travelTime < 0 ||
        !std::isfinite(route.fuelCost) || route.fuelCost < 0 ||
        !std::isfinite(route.capacity) || route.capacity < 0 ||
        !std::isfinite(route.risk) || route.risk < 0 || route.risk > 1 ||
        !std::isfinite(route.reliability) ||
        route.reliability < 0 || route.reliability > 1) {
        throw std::invalid_argument("Invalid route");
    }

    UncertaintyModel::validateRoute(route);

    auto& routes = adjacency.at(route.from);

    for (const auto& existing : routes) {
        if (existing.to == route.to) {
            throw std::invalid_argument("Duplicate route");
        }
    }

    auto& origins = incoming[route.to];
    origins.push_back(route.from);
    try {
        routes.push_back(route);
    } catch (...) {
        origins.pop_back();
        throw;
    }
    ++routeCount;
    travelTimeLowerBound = std::min(travelTimeLowerBound, route.travelTime);
}

bool Galaxy::hasPlanet(int id) const {
    return planets.contains(id);
}

const Planet& Galaxy::getPlanet(int id) const {
    return planets.at(id);
}

const std::unordered_map<int, Planet>& Galaxy::getPlanets() const {
    return planets;
}

void Galaxy::replacePlanetResources(
    int id,
    std::unordered_map<std::string, double> resources
) {
    auto& planet = planets.at(id);
    for (const auto& [resource, amount] : resources)
        validateStock(planet, resource, amount);
    planet.resources.swap(resources);
}


void Galaxy::replacePlanetResourcesAndPopulation(int id,
    std::unordered_map<std::string, double> resources, long long population) {
    if (population < 0) throw std::invalid_argument("Negative population");
    replacePlanetResources(id, std::move(resources));
    planets.at(id).population = population;
}

void Galaxy::replaceExistingPlanetStock(int id, const std::string& resource, double amount,
    std::optional<long long> population) {
    if (population && *population < 0) throw std::invalid_argument("Negative population");
    auto& planet = planets.at(id);
    validateStock(planet, resource, amount);
    planet.resources.at(resource) = amount;
    if (population) planet.population = *population;
}

void Galaxy::validatePlanetState(const Planet& planet) {
    if (planet.name.empty() || planet.population < 0 ||
        planet.technologyLevel < 0 || planet.defenseLevel < 0 ||
        planet.strategicImportance < 0 || !std::isfinite(planet.x) ||
        !std::isfinite(planet.y)) {
        throw std::invalid_argument("Invalid planet state");
    }
    auto check = [](const auto& values) {
        for (const auto& [resource, value] : values) {
            if (resource.empty() || !std::isfinite(value) || value < 0)
                throw std::invalid_argument("Invalid planet resource state");
        }
    };
    check(planet.resources);
    check(planet.production);
    check(planet.consumption);
    check(planet.storageCapacity);
    for (const auto& [resource, stock] : planet.resources) {
        auto entry = planet.storageCapacity.find(resource);
        double capacity = entry == planet.storageCapacity.end() ? 0.0 : entry->second;
        if (stock > capacity)
            throw std::invalid_argument("Planet stock exceeds storage capacity");
    }
}

void Galaxy::replacePlanetState(Planet planet) {
    auto& current = planets.at(planet.id);
    validatePlanetState(planet);
    current = std::move(planet);
}

const std::vector<Route>& Galaxy::getNeighbors(int id) const {
    return adjacency.at(id);
}

const std::vector<int>& Galaxy::getIncomingOrigins(int id) const {
    static const std::vector<int> empty;
    auto origins = incoming.find(id);
    return origins == incoming.end() ? empty : origins->second;
}

void Galaxy::setRouteAvailability(
    int from, int to, bool available
) {
    auto& routes = adjacency.at(from);

    for (auto& route : routes) {
        if (route.to == to) {
            route.available = available;
            return;
        }
    }

    throw std::out_of_range("Route not found");
}

void Galaxy::replaceRoute(const Route& route) {
    if (!hasPlanet(route.from) || !hasPlanet(route.to))
        throw std::invalid_argument("Unknown replacement route endpoint");
    auto& neighbors = adjacency.at(route.from);
    auto found = std::find_if(neighbors.begin(), neighbors.end(),
        [&](const Route& existing) { return existing.to == route.to; });
    if (found == neighbors.end())
        throw std::out_of_range("Replacement route does not exist");

    // Reuse addRoute validation without copying the complete galaxy.
    Galaxy probe;
    probe.addPlanet({route.from, "From"});
    probe.addPlanet({route.to, "To"});
    probe.addRoute(route);
    *found = route;
    // Keep a conservative lower bound even if the old shortest edge became slower.
    travelTimeLowerBound = std::min(travelTimeLowerBound, route.travelTime);
}

std::size_t Galaxy::getPlanetCount() const {
    return planets.size();
}

std::size_t Galaxy::getRouteCount() const {
    return routeCount;
}

}

