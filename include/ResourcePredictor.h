#pragma once

#include "Planet.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <stdexcept>
#include <string>
#include <unordered_map>

namespace chronos {

struct ResourceForecast {
    int planetId = 0;
    std::string resource;
    double currentStock = 0.0;
    double netChangePerDay = 0.0;
    double stockAtHorizon = 0.0;
    double unmetDemand = 0.0;
    double overflowWaste = 0.0;
    double requiredDelivery = 0.0;
    std::optional<double> daysUntilEmpty;
    std::optional<double> daysUntilSafetyStock;
    bool shortageExpected = false;
    bool needsDelivery = false;
};

struct ResourceProjection {
    double currentStock;
    double productionPerDay;
    double consumptionPerDay;
    double netChangePerDay;
    double stockAtHorizon;
    double unmetDemand;
    double overflowWaste;
    double requiredDelivery;
};

class ResourcePredictor {
    static double readValue(
        const std::unordered_map<std::string, double>& values,
        const std::string& resource
    ) {
        auto it = values.find(resource);
        double value = it == values.end() ? 0.0 : it->second;
        if (!std::isfinite(value) || value < 0.0) {
            throw std::invalid_argument("Resource values must be finite and non-negative");
        }
        return value;
    }

public:
    static ResourceProjection project(
        const Planet& planet,
        const std::string& resource,
        double horizonDays,
        double safetyStock = 0.0
    ) {
        if (resource.empty() || !std::isfinite(horizonDays) ||
            horizonDays < 0.0 || !std::isfinite(safetyStock) ||
            safetyStock < 0.0) {
            throw std::invalid_argument("Invalid prediction parameters");
        }
        double stock = readValue(planet.resources, resource);
        double production = readValue(planet.production, resource);
        double consumption = readValue(planet.consumption, resource);
        double capacity = readValue(planet.storageCapacity, resource);
        if (stock > capacity || safetyStock > capacity) {
            throw std::invalid_argument("Stock or safety stock exceeds storage capacity");
        }

        const double net = production - consumption;
        const double raw = stock + net * horizonDays;
        if (!std::isfinite(raw))
            throw std::overflow_error("Resource forecast is too large");
        const double delivery = std::max(0.0, safetyStock - raw);
        if (!std::isfinite(delivery))
            throw std::overflow_error("Required delivery is too large");
        return {stock, production, consumption, net, std::clamp(raw, 0.0, capacity),
                std::max(0.0, -raw), std::max(0.0, raw - capacity), delivery};
    }

    static ResourceForecast predict(const Planet& planet, const std::string& resource,
        double horizonDays, double safetyStock = 0.0) {
        const auto projection = project(planet, resource, horizonDays, safetyStock);
        ResourceForecast result;
        result.planetId = planet.id;
        result.resource = resource;
        result.currentStock = projection.currentStock;
        result.netChangePerDay = projection.netChangePerDay;
        result.stockAtHorizon = projection.stockAtHorizon;
        result.unmetDemand = projection.unmetDemand;
        result.overflowWaste = projection.overflowWaste;
        result.requiredDelivery = projection.requiredDelivery;
        result.shortageExpected = result.unmetDemand > 0.0;
        result.needsDelivery = result.requiredDelivery > 0.0;

        if (result.netChangePerDay < 0.0) {
            double deficit = -result.netChangePerDay;
            double emptyTime = result.currentStock / deficit;
            double safetyTime = std::max(0.0, result.currentStock - safetyStock) / deficit;
            if (std::isfinite(emptyTime)) {
                result.daysUntilEmpty = emptyTime;
            }
            if (std::isfinite(safetyTime)) {
                result.daysUntilSafetyStock = safetyTime;
            }
        }
        return result;
    }
};

}
