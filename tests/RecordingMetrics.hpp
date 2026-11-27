// SPDX-License-Identifier: MIT
#pragma once
#include <nlohmann/json.hpp>
#include <chrono>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <psapi.h>
#else
#include <sys/resource.h>
#endif

namespace mrr::recording_tests {
inline nlohmann::json processMetrics() {
    nlohmann::json result={{"scope","This owned test process, including producer and recorder worker; not whole application or system utilization"}};
#ifdef _WIN32
    FILETIME created{},exited{},kernel{},user{};
    const auto seconds=[](FILETIME value) {
        ULARGE_INTEGER ticks{};ticks.LowPart=value.dwLowDateTime;ticks.HighPart=value.dwHighDateTime;
        return double(ticks.QuadPart)/10000000;
    };
    if(GetProcessTimes(GetCurrentProcess(),&created,&exited,&kernel,&user))
        result["cpuSeconds"]=seconds(kernel)+seconds(user);
    else result["cpuUnavailableError"]=GetLastError();
    PROCESS_MEMORY_COUNTERS memory{};memory.cb=sizeof(memory);
    if(K32GetProcessMemoryInfo(GetCurrentProcess(),&memory,sizeof(memory))) {
        result["peakWorkingSetBytes"]=std::uint64_t(memory.PeakWorkingSetSize);
        result["peakCommitBytes"]=std::uint64_t(memory.PeakPagefileUsage);
    } else result["memoryUnavailableError"]=GetLastError();
#else
    rusage usage{};
    if(getrusage(RUSAGE_SELF,&usage)==0) {
        result["cpuSeconds"]=double(usage.ru_utime.tv_sec+usage.ru_stime.tv_sec)+
            double(usage.ru_utime.tv_usec+usage.ru_stime.tv_usec)/1000000;
#ifdef __APPLE__
        result["peakWorkingSetBytes"]=std::uint64_t(usage.ru_maxrss);
#else
        result["peakWorkingSetBytes"]=std::uint64_t(usage.ru_maxrss)*1024;
#endif
    }
#endif
    return result;
}
}
