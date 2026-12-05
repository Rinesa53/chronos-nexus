#include "ResultWriter.h"
#include "ProcessMemoryLimit.h"
#include <fstream>
#include <iostream>
#include <memory>
#include <string>

using namespace chronos;
struct CliOptions {
    std::string input, output = "-", route = "adaptive", strategy = "adaptive";
    double milliseconds = 5000, horizon = -1, tick = -1, mortality = 0.01;
    std::uint64_t memoryMB = 512, seed = 42;
    std::size_t maxStates = 10000, maxLabels = 100000, maxPerNode = 16, maxCandidates = 100000, maxDpCells = 2000000;
    std::size_t hybridPasses = 3;
    bool summary = false, stochastic = false, robust = false, pruning = true, autoSupply = true, incremental = true;
};
std::uint64_t unsignedValue(const std::string& text) {
    if (text.empty() || text.front() == '-') throw std::invalid_argument("Expected nonnegative integer");
    std::size_t used = 0; auto value = std::stoull(text, &used);
    if (used != text.size()) throw std::invalid_argument("Invalid integer argument");
    return value;
}
double realValue(const std::string& text) {
    std::size_t used = 0; auto value = std::stod(text, &used);
    if (used != text.size() || !std::isfinite(value)) throw std::invalid_argument("Invalid numeric argument");
    return value;
}
void usage() {
    std::cout << "Chronos Nexus C++20\n"
        "chronos_nexus --input scenario.cnx --output result.json [options]\n"
        "  --route dijkstra|constrained|adaptive  --strategy greedy|hybrid|adaptive\n"
        "  --time-ms 5000 --memory-mb 512 --seed 42 --stochastic --robust\n"
        "  --max-states 10000 --max-labels 100000 --max-per-node 16\n"
        "  --max-candidates 100000 --max-dp-cells 2000000 --hybrid-passes 1|2|3\n"
        "  --horizon DAYS --tick DAYS --mortality 0.01\n"
        "  --summary --no-pruning --no-auto-supply --full-replan\n";
}
void parseOptions(int argc, char** argv, CliOptions& options) {
    for (int i = 1; i < argc; ++i) {
        std::string flag = argv[i];
        auto value = [&]() { if (++i >= argc) throw std::invalid_argument("Missing value for " + flag); return std::string(argv[i]); };
        if (flag == "--input") options.input = value();
        else if (flag == "--output") options.output = value();
        else if (flag == "--route") options.route = value();
        else if (flag == "--strategy") options.strategy = value();
        else if (flag == "--time-ms") options.milliseconds = realValue(value());
        else if (flag == "--memory-mb") options.memoryMB = unsignedValue(value());
        else if (flag == "--seed") options.seed = unsignedValue(value());
        else if (flag == "--max-states") options.maxStates = unsignedValue(value());
        else if (flag == "--max-labels") options.maxLabels = unsignedValue(value());
        else if (flag == "--max-per-node") options.maxPerNode = unsignedValue(value());
        else if (flag == "--max-candidates") options.maxCandidates = unsignedValue(value());
        else if (flag == "--max-dp-cells") options.maxDpCells = unsignedValue(value());
        else if (flag == "--hybrid-passes") {
            const auto count = unsignedValue(value());
            if (count < 1 || count > 3) throw std::invalid_argument("Hybrid passes must be between 1 and 3");
            options.hybridPasses = static_cast<std::size_t>(count);
        }
        else if (flag == "--horizon") { options.horizon = realValue(value()); if (options.horizon < 0) throw std::invalid_argument("Negative horizon"); }
        else if (flag == "--tick") { options.tick = realValue(value()); if (options.tick <= 0) throw std::invalid_argument("Invalid tick"); }
        else if (flag == "--mortality") options.mortality = realValue(value());
        else if (flag == "--summary") options.summary = true;
        else if (flag == "--stochastic") options.stochastic = true;
        else if (flag == "--robust") options.robust = true;
        else if (flag == "--full-replan") options.incremental = false;
        else if (flag == "--no-pruning") options.pruning = false;
        else if (flag == "--no-auto-supply") options.autoSupply = false;
        else if (flag == "--help" || flag == "-h") { usage(); std::exit(0); }
        else throw std::invalid_argument("Unknown option: " + flag);
    }
    if (options.input.empty()) throw std::invalid_argument("--input is required");
    if (options.milliseconds < 0 || options.milliseconds > 1e12 || options.mortality < 0
        || options.memoryMB > (std::numeric_limits<std::uint64_t>::max() / (1024 * 1024))
        || options.maxStates == 0 || options.maxLabels == 0 || options.maxPerNode == 0
        || options.maxCandidates == 0 || options.maxDpCells == 0)
        throw std::invalid_argument("Invalid execution limits");
    if (options.route != "dijkstra" && options.route != "constrained" && options.route != "adaptive")
        throw std::invalid_argument("Invalid routing algorithm");
    if (options.strategy != "greedy" && options.strategy != "hybrid" && options.strategy != "adaptive")
        throw std::invalid_argument("Invalid scheduling strategy");
}
void writeMinimal(const CliOptions& options, const char* status, const char* error, bool inputComplete,
    std::chrono::steady_clock::time_point started) {
    if (options.output == "-") std::cout.flush();
    FILE* file = options.output == "-" ? stdout : std::fopen(options.output.c_str(), "w");
    if (!file) return;
    std::fprintf(file, "{\"schema\":\"chronos-nexus-result-v1\",\"status\":\"%s\",\"input_complete\":%s,"
        "\"message\":\"%s\",\"performance_statistics\":{\"total_execution_time_ms\":%.6f,\"peak_memory_consumption_bytes\":%llu}}\n",
        status, inputComplete ? "true" : "false", error,
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count(),
        static_cast<unsigned long long>(peakMemoryBytes()));
    if (file != stdout) std::fclose(file);
}
int main(int argc, char** argv) {
    const auto started = std::chrono::steady_clock::now();
    std::ios::sync_with_stdio(false);
    CliOptions options;
    bool inputComplete = false;
    try {
        parseOptions(argc, argv, options);
        const auto memoryBytes = options.memoryMB * 1024 * 1024;
        ProcessMemoryLimit memoryLimit(memoryBytes);
        const double setupTime = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - started).count();
        ExecutionBudget budget({std::max(0.0, options.milliseconds - setupTime) * 0.9,
            static_cast<std::uint64_t>(memoryBytes * 0.85L), 0});
        std::ifstream file;
        std::istream* input = &std::cin;
        if (options.input != "-") {
            file.open(options.input);
            if (!file) throw std::runtime_error("Cannot open input file");
            input = &file;
        }
        Scenario scenario = readScenario(*input, &budget);
        inputComplete = true;
        if (options.horizon >= 0) scenario.horizon = options.horizon;
        if (options.tick > 0) scenario.decisionInterval = options.tick;
        RunMetadata metadata;
        metadata.started = started; metadata.inputFile = options.input;
        metadata.routing = options.route; metadata.strategy = options.strategy; metadata.seed = options.seed;
        metadata.stochastic = options.stochastic; metadata.robust = options.robust; metadata.pruning = options.pruning;
        metadata.timeBudgetMs = options.milliseconds; metadata.memoryBudgetBytes = memoryBytes;
        metadata.hardMemoryLimit = memoryBytes != 0;
        metadata.hybridPasses = options.hybridPasses;
        metadata.initialPlanets = scenario.galaxy.getPlanetCount(); metadata.initialRoutes = scenario.galaxy.getRouteCount();
        auto baseline = CivilizationBaseline::capture(scenario.galaxy, scenario.resources);
        SchedulerConfig config;
        config.weights.budget = &budget;
        config.weights.timePolicy = options.robust ? TravelTimePolicy::UpperBound : TravelTimePolicy::Expected;
        config.routing.mode = options.route == "dijkstra" ? RoutingMode::WeightedDijkstra
            : (options.route == "constrained" ? RoutingMode::Constrained : RoutingMode::Adaptive);
        config.routing.maxStates = options.maxStates; config.routing.maxLabelsCreated = options.maxLabels;
        config.routing.maxLabelsPerNode = options.maxPerNode; config.routing.dominancePruning = options.pruning;
        config.incrementalReplanning = options.incremental;
        config.maxCandidateChecks = options.maxCandidates; config.groupByOrigin = options.pruning;
        config.hybridPasses = options.hybridPasses;
        config.strategy = options.strategy == "hybrid" ? SchedulingStrategy::Hybrid
            : (options.strategy == "adaptive" ? SchedulingStrategy::Adaptive : SchedulingStrategy::Greedy);
        FlightExecutionOptions execution;
        execution.budget = &budget; execution.stochastic = options.stochastic; execution.seed = options.seed;
        execution.resources.mortalityPerShortageDay = options.mortality;
        execution.resources.essentialResources.clear();
        for (const auto& resource : scenario.resources)
            if (resource.essential) execution.resources.essentialResources.push_back(resource.name);
        FlightSimulator flights(scenario.galaxy, scenario.ships, scenario.missions, 0, execution);
        ConstructionSimulator construction(flights, scenario.constructionBudget);
        DynamicEventSimulator dynamic(construction, config);
        CivilizationSimulator civilization(dynamic, scenario.decisionInterval, config);
        PreventiveSupplyCoordinator supplies(flights);
        InfrastructurePlan infrastructure;
        try {
            infrastructure = InfrastructureOptimizer::select(scenario.galaxy, scenario.facilities,
                scenario.constructionBudget, options.maxDpCells, &budget);
            try { construction.startPlan(scenario.facilities, infrastructure); }
            catch (const std::invalid_argument&) {
                InfrastructurePlan repaired;
                repaired.exact = false; repaired.method = "constraint-repaired-greedy";
                std::vector<Facility> ordered = scenario.facilities;
                std::sort(ordered.begin(), ordered.end(), [](const Facility& a, const Facility& b) {
                    return a.strategicValue / a.constructionCost > b.strategicValue / b.constructionCost;
                });
                for (const auto& facility : ordered) {
                    budget.checkpoint();
                    InfrastructurePlan one; one.facilityIds = {facility.id};
                    try {
                        construction.startPlan({facility}, one);
                        repaired.facilityIds.push_back(facility.id);
                        repaired.totalCost += facility.constructionCost;
                        repaired.totalValue += facility.strategicValue;
                    } catch (const std::invalid_argument&) { }
                }
                infrastructure = std::move(repaired);
            }
            for (const auto& event : scenario.events) { budget.checkpoint(); dynamic.schedule(event); }
            for (auto policy : scenario.policies) {
                budget.checkpoint(); policy.request.weights.budget = &budget;
                policy.request.routing = config.routing;
                if (options.robust) policy.request.weights.timePolicy = TravelTimePolicy::UpperBound;
                supplies.addPolicy(policy.id, policy.request);
            }
            if (options.autoSupply) {
                SupplyRequest discovery;
                discovery.weights = config.weights; discovery.routing = config.routing;
                discovery.horizonDays = std::max(1.0, std::min(10.0, scenario.horizon));
                std::vector<std::string> names;
                for (const auto& resource : scenario.resources) if (resource.essential) names.push_back(resource.name);
                supplies.enableDiscovery(std::move(names), discovery);
            }
            civilization.setSupplyCoordinator(supplies);
            civilization.advanceTo(scenario.horizon);
        } catch (const BudgetStopped&) { }
        std::ofstream output;
        std::ostream* result = &std::cout;
        if (options.output != "-") {
            output.open(options.output);
            if (!output) throw std::runtime_error("Cannot open output file");
            result = &output;
        }
        writeResult(*result, scenario, flights, construction, dynamic, civilization,
            infrastructure, baseline, budget, metadata, options.summary);
        *result << '\n';
        result->flush();
        if (!*result) throw std::runtime_error("Output write failed");
        return 0;
    } catch (const BudgetStopped&) {
        writeMinimal(options, "budget_exhausted", "Budget stopped input or initial validation", inputComplete, started);
        return 0;
    } catch (const std::bad_alloc&) {
        writeMinimal(options, "memory_exhausted", "Process memory limit reached", inputComplete, started);
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        try {
            std::ofstream file;
            std::ostream* out = &std::cout;
            if (options.output != "-") { file.open(options.output); out = &file; }
            JsonObject result(*out); result.text("status", "error"); result.text("message", error.what());
        } catch (...) { }
        return 2;
    }
}
