#pragma once
#include "ExecutionBudget.h"
#include <cstdint>
#include <stdexcept>
#ifndef _WIN32
#include <sys/resource.h>
#endif
namespace chronos {
class ProcessMemoryLimit {
#ifdef _WIN32
    HANDLE job = nullptr;
#endif
public:
    explicit ProcessMemoryLimit(std::uint64_t bytes) {
        if (!bytes) return;
#ifdef _WIN32
        job = CreateJobObjectW(nullptr, nullptr);
        if (!job) throw std::runtime_error("Cannot create memory limit job");
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION info{};
        info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_PROCESS_MEMORY;
        info.ProcessMemoryLimit = static_cast<SIZE_T>(bytes);
        if (!SetInformationJobObject(job, JobObjectExtendedLimitInformation, &info, sizeof(info))
            || !AssignProcessToJobObject(job, GetCurrentProcess())) {
            CloseHandle(job); job = nullptr;
            throw std::runtime_error("Cannot enforce Windows process memory limit");
        }
#else
        struct rlimit limit{};
        if (getrlimit(RLIMIT_AS, &limit) != 0) throw std::runtime_error("Cannot inspect address-space limit");
        const rlim_t requested = static_cast<rlim_t>(bytes);
        if (limit.rlim_max == RLIM_INFINITY || requested < limit.rlim_max) limit.rlim_cur = requested;
        else limit.rlim_cur = limit.rlim_max;
        if (setrlimit(RLIMIT_AS, &limit) != 0) throw std::runtime_error("Cannot enforce address-space limit");
#endif
    }
    ProcessMemoryLimit(const ProcessMemoryLimit&) = delete;
    ProcessMemoryLimit& operator=(const ProcessMemoryLimit&) = delete;
    ~ProcessMemoryLimit() {
#ifdef _WIN32
        if (job) CloseHandle(job);
#endif
    }
};
}
