#pragma once

#include "Galaxy.h"
#include "ExecutionBudget.h"
#include "ResourceSimulationOptions.h"
#include <limits>
#include "ResourcePredictor.h"
#include "ResourceSimulationTypes.h"
#include <algorithm>
#include <cmath>
#include <set>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace chronos {

class ResourceSimulator {
    struct PlanetUpdate {
        int id;
        std::unordered_map<std::string, double> resources;
        long long population = 0;
    };

    Galaxy& galaxy;
    double time;
    ExecutionBudget* budget;
    ResourceSimulationOptions options;
    std::unordered_map<int, long double> fractionalPopulation;
    ResourceTotals cumulative;
    std::unordered_map<std::string, ResourceTotals> cumulativeByResource;

    static double valueOrZero(
        const std::unordered_map<std::string, double>& values,
        const std::string& resource
    ) {
        auto entry = values.find(resource);
        return entry == values.end() ? 0.0 : entry->second;
    }

    static void addTo(ResourceTotals& target, const ResourceTotals& amount) {
        ResourceTotals next;
        if (amount.populationLost > std::numeric_limits<std::uint64_t>::max() - target.populationLost)
            throw std::overflow_error("Population loss statistics overflow");
        next.populationLost = target.populationLost + amount.populationLost;
        next.produced = target.produced + amount.produced;
        next.requestedConsumption = target.requestedConsumption + amount.requestedConsumption;
        next.consumed = target.consumed + amount.consumed;
        next.shortage = target.shortage + amount.shortage;
        next.waste = target.waste + amount.waste;
        for (double value : {next.produced, next.requestedConsumption,
                             next.consumed, next.shortage, next.waste}) {
            if (!std::isfinite(value))
                throw std::overflow_error("Resource statistics overflow");
        }
        target = next;
    }

public:
    explicit ResourceSimulator(Galaxy& world, double initialTime = 0.0, ExecutionBudget* limit = nullptr,
        const ResourceSimulationOptions& configuration = ResourceSimulationOptions{})
        : galaxy(world), time(initialTime), budget(limit), options(configuration) {
        if (!std::isfinite(initialTime) || initialTime < 0.0)
            throw std::invalid_argument("Invalid initial simulation time");
        if (!std::isfinite(options.mortalityPerShortageDay) || options.mortalityPerShortageDay < 0)
            throw std::invalid_argument("Invalid shortage mortality rate");
        std::set<std::string> unique;
        for (const auto& name : options.essentialResources)
            if (name.empty() || !unique.insert(name).second)
                throw std::invalid_argument("Invalid essential resource configuration");
    }

    ResourceSimulator(const ResourceSimulator&) = delete;
    ResourceSimulator& operator=(const ResourceSimulator&) = delete;

    double currentTime() const { return time; }
    const ResourceTotals& totals() const { return cumulative; }
    const std::unordered_map<std::string, ResourceTotals>& totalsByResource() const {
        return cumulativeByResource;
    }

    ResourceStepResult advanceTo(double targetTime) {
        if (!std::isfinite(targetTime) || targetTime < time)
            throw std::invalid_argument("Simulation time must be finite and cannot go backwards");
        double dt = targetTime - time;
        ResourceStepResult report;
        report.fromTime = time;
        report.toTime = targetTime;
        std::vector<PlanetUpdate> updates;
        auto nextPopulation = fractionalPopulation;

        // First calculate every update. Do not change the world yet.
        for (const auto& [id, planet] : galaxy.getPlanets()) {
            budgetCheckpoint(budget);
            std::set<std::string> names;
            auto collect = [&](const auto& values) {
                for (const auto& entry : values) names.insert(entry.first);
            };
            collect(planet.resources);
            collect(planet.production);
            collect(planet.consumption);
            collect(planet.storageCapacity);
            PlanetUpdate update{id, planet.resources, planet.population};
            double shortageDays = 0;
            for (const auto& resource : names) {
                auto forecast = ResourcePredictor::predict(planet, resource, dt);
                ResourceTotals amount;
                amount.produced = valueOrZero(planet.production, resource) * dt;
                amount.requestedConsumption = valueOrZero(planet.consumption, resource) * dt;
                amount.shortage = forecast.unmetDemand;
                if (std::find(options.essentialResources.begin(), options.essentialResources.end(), resource)
                    != options.essentialResources.end()) {
                    const double rate = valueOrZero(planet.consumption, resource);
                    if (rate > 0) shortageDays = std::max(shortageDays, amount.shortage / rate);
                }
                amount.waste = forecast.overflowWaste;
                amount.consumed = std::max(0.0, amount.requestedConsumption - amount.shortage);
                if (!std::isfinite(amount.produced) || !std::isfinite(amount.requestedConsumption))
                    throw std::overflow_error("Resource production or consumption overflow");
                update.resources[resource] = forecast.stockAtHorizon;
                addTo(report.totals, amount);
                addTo(report.byResource[resource], amount);
                ++report.resourceEntries;
            }
            if (options.mortalityPerShortageDay > 0) {
                if (planet.population < 0) throw std::invalid_argument("Negative population");
                auto old = nextPopulation.find(id);
                long double population = static_cast<long double>(planet.population);
                if (old != nextPopulation.end() && std::floor(old->second) == population)
                    population = old->second;
                const long double remaining = population * std::exp(
                    -static_cast<long double>(options.mortalityPerShortageDay) * shortageDays);
                update.population = remaining >= static_cast<long double>(planet.population)
                    ? planet.population : static_cast<long long>(std::max(0.0L, std::floor(remaining)));
                nextPopulation[id] = remaining;
                ResourceTotals loss;
                loss.populationLost = static_cast<std::uint64_t>(planet.population - update.population);
                addTo(report.totals, loss);
            }
            updates.push_back(std::move(update));
        }
        report.planetsUpdated = updates.size();
        ResourceTotals nextCumulative = cumulative;
        addTo(nextCumulative, report.totals);
        auto nextByResource = cumulativeByResource;
        for (const auto& [resource, amount] : report.byResource)
            addTo(nextByResource[resource], amount);

        budgetCheckpoint(budget);
        // All resource data and arithmetic have passed validation.
        for (auto& update : updates) {
            if (options.mortalityPerShortageDay > 0)
                galaxy.replacePlanetResourcesAndPopulation(update.id, std::move(update.resources), update.population);
            else
                galaxy.replacePlanetResources(update.id, std::move(update.resources));
        }
        fractionalPopulation.swap(nextPopulation);
        cumulative = nextCumulative;
        cumulativeByResource.swap(nextByResource);
        time = targetTime;
        return report;
    }
};

}
