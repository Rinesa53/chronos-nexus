#pragma once
#include <string>
#include <vector>
namespace chronos {
struct ResourceSimulationOptions {
    double mortalityPerShortageDay = 0;
    std::vector<std::string> essentialResources{"food", "water"};
};
}
