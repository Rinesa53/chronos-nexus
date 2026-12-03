#pragma once
#include "FlightSimulator.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace chronos {
struct ResourceDefinition {
    std::string name;
    double importance = 1;
    bool essential = false;
};
struct CivilizationBaseline {
    long double population = 0;
    long double production = 0;
    long double technology = 0;
    std::size_t colonies = 0;
    static CivilizationBaseline capture(const Galaxy& world, const std::vector<ResourceDefinition>& definitions) {
        CivilizationBaseline result;
        for (const auto& [id, planet] : world.getPlanets()) {
            result.population += planet.population;
            result.technology += planet.technologyLevel;
            if (planet.kind == LocationKind::Colony) ++result.colonies;
            for (const auto& resource : definitions) {
                auto rate = planet.production.find(resource.name);
                if (rate != planet.production.end()) result.production += resource.importance * rate->second;
            }
        }
        return result;
    }
};
struct ScoreConfig {
    double survival = 35, security = 25, growth = 10, science = 10, expansion = 5, missionSuccess = 15;
    double shortage = 30, waste = 10, transport = 5, fuel = 3, risk = 5, energy = 2, failures = 20, computational = 5;
    double unfinishedHorizon = 20;
    double securityHorizon = 10, transportScale = 1000, fuelScale = 1000, riskScale = 100, energyScale = 1000;
};
struct ScoreBreakdown {
    double populationSurvivalRate = 1;
    double resourceSecurity = 1;
    double economicGrowth = 0, scientificProgress = 0, territorialExpansion = 0, missionSuccess = 0;
    double shortagePenalty = 0, wastePenalty = 0, transportPenalty = 0, fuelPenalty = 0;
    double riskPenalty = 0, energyPenalty = 0, failurePenalty = 0, computationalPenalty = 0;
    double horizonCoverage = 1;
    double benefits = 0, penalties = 0, total = 0;
};
inline double boundedRatio(long double numerator, long double denominator) {
    if (!std::isfinite(numerator) || !std::isfinite(denominator))
        throw std::overflow_error("Scoring aggregate overflow");
    return denominator > 0 ? static_cast<double>(std::clamp(numerator / denominator, 0.0L, 1.0L)) : 0;
}
inline ScoreBreakdown scoreCivilization(
    const FlightSimulator& flights, const CivilizationBaseline& baseline,
    const std::vector<ResourceDefinition>& resources, const ScoreConfig& config = ScoreConfig{},
    double runtimeMs = 0, double timeBudgetMs = 1, std::uint64_t peakBytes = 0, std::uint64_t memoryBudgetBytes = 0, double evaluationHorizon = 0
) {
    for (double weight : {config.survival, config.security, config.growth, config.science, config.expansion,
        config.missionSuccess, config.shortage, config.waste, config.transport, config.fuel, config.risk,
        config.energy, config.failures, config.computational, config.unfinishedHorizon})
        if (!std::isfinite(weight) || weight < 0) throw std::invalid_argument("Invalid score weight");
    for (double scale : {config.securityHorizon, config.transportScale, config.fuelScale,
        config.riskScale, config.energyScale})
        if (!std::isfinite(scale) || scale <= 0) throw std::invalid_argument("Invalid score scale");
    if (!std::isfinite(runtimeMs) || runtimeMs < 0 || !std::isfinite(timeBudgetMs) || timeBudgetMs <= 0)
        throw std::invalid_argument("Invalid computational score input");
    ScoreBreakdown score;
    long double alive = 0, production = 0, technology = 0, secured = 0, required = 0;
    std::size_t colonies = 0;
    for (const auto& [id, planet] : flights.getGalaxy().getPlanets()) {
        alive += planet.population;
        technology += planet.technologyLevel;
        if (planet.kind == LocationKind::Colony) ++colonies;
        for (const auto& resource : resources) {
            if (resource.name.empty() || !std::isfinite(resource.importance) || resource.importance <= 0)
                throw std::invalid_argument("Invalid resource definition");
            auto read = [&](const auto& map) {
                auto found = map.find(resource.name);
                return found == map.end() ? 0.0 : found->second;
            };
            const double rate = read(planet.production);
            production += resource.importance * rate;
            const double consumption = read(planet.consumption);
            if (resource.essential && consumption > 0) {
                const long double weight = static_cast<long double>(std::max(1LL, planet.population)) * resource.importance;
                const double net = std::max(0.0, consumption - rate);
                const double coverage = net > 0 ? boundedRatio(read(planet.resources), net * config.securityHorizon) : 1;
                secured += weight * coverage;
                required += weight;
            }
        }
    }
    const auto& stock = flights.resourceStatistics();
    score.populationSurvivalRate = alive + stock.populationLost > 0
        ? boundedRatio(alive, alive + stock.populationLost) : 1;
    score.resourceSecurity = required > 0 ? boundedRatio(secured, required) : 1;
    auto growth = [](long double current, long double previous) {
        const long double increase = std::max(0.0L, current - previous);
        return boundedRatio(increase, previous + increase + 1);
    };
    score.economicGrowth = growth(production, baseline.production);
    score.scientificProgress = growth(technology, baseline.technology);
    score.territorialExpansion = growth(colonies, baseline.colonies);
    long double totalMissionValue = 0, successful = 0, failed = 0;
    for (const auto& entry : flights.missionStates()) {
        const auto& mission = entry.second;
        const long double value = static_cast<long double>(std::max(1.0, mission.importance)) * (1.0L + std::max(0, mission.priority));
        totalMissionValue += value;
        if (mission.status == MissionStatus::Completed) successful += value;
        if (mission.status == MissionStatus::Failed) failed += value;
    }
    score.missionSuccess = boundedRatio(successful, totalMissionValue);
    score.failurePenalty = boundedRatio(failed, totalMissionValue);
    long double weightedShortage = 0, demand = 0, waste = 0, produced = 0;
    for (const auto& resource : resources) {
        auto found = flights.resourceStatisticsByType().find(resource.name);
        if (found == flights.resourceStatisticsByType().end()) continue;
        weightedShortage += resource.importance * found->second.shortage;
        demand += resource.importance * found->second.requestedConsumption;
        waste += resource.importance * found->second.waste;
        produced += resource.importance * found->second.produced;
    }
    const auto& stats = flights.statistics();
    score.shortagePenalty = boundedRatio(weightedShortage, demand + 1);
    score.wastePenalty = boundedRatio(waste + stats.cargoWaste, produced + stats.resourcesLoaded + waste + 1);
    score.transportPenalty = boundedRatio(stats.operatingCost, config.transportScale);
    score.fuelPenalty = boundedRatio(stats.fuelConsumed, config.fuelScale);
    score.riskPenalty = boundedRatio(stats.totalRisk, config.riskScale);
    auto energy = flights.resourceStatisticsByType().find("energy");
    if (energy != flights.resourceStatisticsByType().end())
        score.energyPenalty = boundedRatio(energy->second.consumed, config.energyScale);
    const double timeShare = boundedRatio(runtimeMs, timeBudgetMs);
    const double memoryShare = memoryBudgetBytes ? boundedRatio(peakBytes, memoryBudgetBytes) : 0;
    score.computationalPenalty = memoryBudgetBytes ? (timeShare + memoryShare) / 2 : timeShare;
    score.benefits = config.survival * score.populationSurvivalRate + config.security * score.resourceSecurity
        + config.growth * score.economicGrowth + config.science * score.scientificProgress
        + config.expansion * score.territorialExpansion + config.missionSuccess * score.missionSuccess;
    score.penalties = config.shortage * score.shortagePenalty + config.waste * score.wastePenalty
        + config.transport * score.transportPenalty + config.fuel * score.fuelPenalty
        + config.risk * score.riskPenalty + config.energy * score.energyPenalty
        + config.failures * score.failurePenalty + config.computational * score.computationalPenalty;
    score.horizonCoverage = evaluationHorizon > 0 ? boundedRatio(flights.currentTime(), evaluationHorizon) : 1;
    score.total = score.benefits * score.horizonCoverage - score.penalties
        - config.unfinishedHorizon * (1 - score.horizonCoverage);
    return score;
}
}
