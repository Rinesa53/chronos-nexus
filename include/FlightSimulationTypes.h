#pragma once
#include "StockReservations.h"
#include "PlanningTime.h"
#include <cstddef>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace chronos {



struct ValidatedFlight {
    int missionId = 0;
    int spacecraftId = 0;
    std::vector<int> path;
    double departureTime = 0;
    double arrivalTime = 0;
    double minimumReliability = 0;
    TravelTimePolicy timePolicy = TravelTimePolicy::Expected;
};

struct PlanRecord {
    double time = 0;
    int missionId = 0, spacecraftId = 0;
    std::vector<int> path;
    double departureTime = 0, arrivalTime = 0;
    bool reroute = false;
    TravelTimePolicy timePolicy = TravelTimePolicy::Expected;
};

struct FlightStatistics {
    std::size_t scheduledMissions = 0;
    std::size_t completedMissions = 0;
    std::size_t failedMissions = 0;
    std::size_t edgesEntered = 0;
    std::size_t randomRouteFailures = 0;
    std::size_t randomSpacecraftFailures = 0;
    std::size_t rerouteRequests = 0;
    std::size_t reroutesSucceeded = 0;
    std::size_t reroutesFailed = 0;
    std::size_t rerouteBudgetExhaustions = 0;
    double resourcesLoaded = 0;
    double resourcesDelivered = 0;
    double resourcesReturned = 0;
    double cargoWaste = 0;
    double fuelConsumed = 0;
    double totalDistance = 0;
    double operatingCost = 0;
    double totalRisk = 0;
    std::size_t replanningCalls = 0;
    double replanningMilliseconds = 0;
};

struct FlightRecord {
    double time = 0;
    std::string kind;
    int missionId = 0;
    int spacecraftId = 0;
    int location = 0;
    double amount = 0;
    std::string detail;
};

}
