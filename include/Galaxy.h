
#pragma once

#include "Planet.h"
#include "Route.h"

#include <cstddef>
#include <limits>
#include <optional>
#include <unordered_map>
#include <vector>

namespace chronos {

class Galaxy {
private:
    std::unordered_map<int, Planet> planets;
    std::unordered_map<int, std::vector<Route>> adjacency;
    std::unordered_map<int, std::vector<int>> incoming;

    std::size_t routeCount = 0;
    double travelTimeLowerBound = std::numeric_limits<double>::infinity();

public:
    void addPlanet(const Planet& planet);
    void addRoute(const Route& route);

    bool hasPlanet(int id) const;

    const Planet& getPlanet(int id) const;

    const std::unordered_map<int, Planet>& getPlanets() const;

    void replacePlanetResources(
        int id,
        std::unordered_map<std::string, double> resources
    );

    void replacePlanetResourcesAndPopulation(int id,
        std::unordered_map<std::string, double> resources, long long population);

    void replaceExistingPlanetStock(int id, const std::string& resource, double amount,
        std::optional<long long> population);

    static void validatePlanetState(const Planet& planet);
    void replacePlanetState(Planet planet);

    const std::vector<Route>& getNeighbors(int id) const;
    const std::vector<int>& getIncomingOrigins(int id) const;
    double getTravelTimeLowerBound() const { return travelTimeLowerBound; }

    void setRouteAvailability(int from, int to, bool available);
    void replaceRoute(const Route& route);

    std::size_t getPlanetCount() const;
    std::size_t getRouteCount() const;
};

}

