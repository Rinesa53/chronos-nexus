#pragma once
#include <chrono>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <functional>
#include <limits>
#include <stdexcept>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>
#else
#include <sys/resource.h>
#include <unistd.h>
#endif

namespace chronos {
inline std::uint64_t currentMemoryBytes() {
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS_EX info{};
    if (GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&info), sizeof(info)))
        return static_cast<std::uint64_t>(info.PrivateUsage);
    return 0;
#else
    long pages = 0, resident = 0;
    FILE* file = std::fopen("/proc/self/statm", "r");
    if (!file) return 0;
    const int read = std::fscanf(file, "%ld %ld", &pages, &resident);
    std::fclose(file);
    return read == 2 ? static_cast<std::uint64_t>(resident) * static_cast<std::uint64_t>(sysconf(_SC_PAGESIZE)) : 0;
#endif
}
inline std::uint64_t peakMemoryBytes() {
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS info{};
    if (GetProcessMemoryInfo(GetCurrentProcess(), &info, sizeof(info))) return info.PeakWorkingSetSize;
    return 0;
#else
    struct rusage usage{};
    if (getrusage(RUSAGE_SELF, &usage) != 0) return 0;
#ifdef __APPLE__
    return usage.ru_maxrss;
#else
    return static_cast<std::uint64_t>(usage.ru_maxrss) * 1024;
#endif
#endif
}
struct BudgetLimits {
    double milliseconds = 1000;
    std::uint64_t memoryBytes = 0;
    std::uint64_t workChecks = 0;
};
enum class BudgetStopReason { None, Time, Memory, Work };
class BudgetStopped : public std::exception {
public:
    const char* what() const noexcept override { return "Computational budget exhausted"; }
};
class ExecutionBudget {
public:
    using Clock = std::chrono::steady_clock;
    using TimeSource = std::function<Clock::time_point()>;
    using MemorySource = std::function<std::uint64_t()>;
    std::uint64_t nodesExplored = 0, candidatesEvaluated = 0, labelsCreated = 0, candidatesPruned = 0;
    std::uint64_t schedulingCandidatesPruned = 0, statesExplored = 0;
private:
    BudgetLimits limits;
    TimeSource now;
    MemorySource memory;
    Clock::time_point started;
    BudgetStopReason stopped = BudgetStopReason::None;
    std::uint64_t checks = 0;
public:
    explicit ExecutionBudget(BudgetLimits bounds,
        TimeSource time = [] { return Clock::now(); },
        MemorySource mem = [] { return currentMemoryBytes(); })
        : limits(bounds), now(std::move(time)), memory(std::move(mem)), started(now()) {
        if (!std::isfinite(limits.milliseconds) || limits.milliseconds < 0 || limits.milliseconds > 1e12)
            throw std::invalid_argument("Invalid execution budget");
    }
    double elapsedMilliseconds() const {
        return std::chrono::duration<double, std::milli>(now() - started).count();
    }
    double remainingMilliseconds() const { return std::max(0.0, limits.milliseconds - elapsedMilliseconds()); }
    bool stopRequested() {
        if (stopped != BudgetStopReason::None) return true;
        ++checks;
        if (elapsedMilliseconds() >= limits.milliseconds) stopped = BudgetStopReason::Time;
        else if (limits.workChecks && checks > limits.workChecks) stopped = BudgetStopReason::Work;
        else if (limits.memoryBytes && (checks == 1 || checks % 64 == 0)
            && memory() >= limits.memoryBytes) stopped = BudgetStopReason::Memory;
        return stopped != BudgetStopReason::None;
    }
    void checkpoint() { if (stopRequested()) throw BudgetStopped{}; }
    BudgetStopReason reason() const { return stopped; }
    const char* reasonName() const {
        switch (stopped) {
            case BudgetStopReason::Time: return "time";
            case BudgetStopReason::Memory: return "memory";
            case BudgetStopReason::Work: return "work";
            default: return "none";
        }
    }
};
inline void budgetCheckpoint(ExecutionBudget* budget) { if (budget) budget->checkpoint(); }
struct ElapsedAccumulator {
    double& milliseconds;
    std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
    ~ElapsedAccumulator() {
        milliseconds += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    }
};
}
