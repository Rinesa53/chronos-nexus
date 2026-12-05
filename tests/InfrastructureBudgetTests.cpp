#include "InfrastructureOptimizer.h"
#include <cassert>
#include <iostream>
using namespace chronos;
int main() {
    Galaxy galaxy; galaxy.addPlanet({1,"Earth"});
    Facility a; a.id = 1; a.planetId = 1; a.name = "A"; a.constructionCost = 2; a.strategicValue = 3;
    Facility b = a; b.id = 2; b.name = "B"; b.constructionCost = 3; b.strategicValue = 4;
    auto now = ExecutionBudget::Clock::time_point{};
    ExecutionBudget budget({100,0,4}, [&]{return now;}, []{return 0;});
    auto partial = InfrastructureOptimizer::select(galaxy,{a,b},3,100,&budget);
    assert(partial.budgetExhausted && !partial.exact && partial.totalCost <= 3);
    assert(partial.facilityIds.size() == 1 && partial.facilityIds.at(0) == 1);
    assert(partial.totalValue == 3);
    std::cout << "All infrastructure budget tests passed!\n";
}
