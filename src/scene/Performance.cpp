// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/Performance.hpp>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <numeric>
#include <stdexcept>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>
#endif
namespace mrr {
ProcessMemoryStatistics processMemoryStatistics() {
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS_EX p{};p.cb=sizeof(p);
    if(GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&p),sizeof(p)))return {p.WorkingSetSize,p.PrivateUsage,p.PeakWorkingSetSize,true};
#endif
    return {};
}
SampleStatistics sampleStatistics(std::vector<double> v,double budget) {
    std::erase_if(v,[](double x){return !std::isfinite(x)||x<0;});
    SampleStatistics s;s.count=v.size();if(v.empty())return s;
    s.mean=std::accumulate(v.begin(),v.end(),0.)/v.size();
    for(auto x:v){s.variance+=(x-s.mean)*(x-s.mean);s.longFrames+=x>budget;}
    s.variance/=v.size();std::sort(v.begin(),v.end());
    const auto percentile=[&](double p){return v[std::min(v.size()-1,std::size_t(std::ceil(p*v.size())-1))];};
    s.median=percentile(.5);s.p95=percentile(.95);s.p99=percentile(.99);s.maximum=v.back();return s;
}
void PerformanceHistory::add(std::string_view name,double value) {
    if(!std::isfinite(value)||value<0)return;
    if(name.empty()||name.size()>80||(!stages_.contains(name)&&stages_.size()>=stageLimit))throw std::invalid_argument("Performance stage budget");
    auto &s=stages_[std::string(name)];s.values[s.next]=value;s.next=(s.next+1)%capacity;s.count=std::min(capacity,s.count+1);
}
SampleStatistics PerformanceHistory::statistics(std::string_view name) const {
    auto i=stages_.find(name);if(i==stages_.end())return {};return sampleStatistics({i->second.values.begin(),i->second.values.begin()+i->second.count});
}
std::vector<std::string> PerformanceHistory::names()const{std::vector<std::string> out;for(auto &[n,s]:stages_){(void)s;out.push_back(n);}return out;}
void PerformanceHistory::exportJson(const std::filesystem::path &path,std::string_view device)const {
    nlohmann::json j={{"format","mrr-performance-window"},{"version",1},{"device",device},{"capacity",capacity},{"unit","milliseconds"},{"stages",nlohmann::json::object()}};
    for(auto &[n,v]:stages_){(void)v;const auto s=statistics(n);j["stages"][n]={{"count",s.count},{"mean",s.mean},{"median",s.median},{"p95",s.p95},{"p99",s.p99},{"maximum",s.maximum},{"variance",s.variance},{"over16_667ms",s.longFrames}};}
    std::ofstream f(path);if(!f||!(f<<j.dump(2)<<'\n'))throw std::runtime_error("Performance export failed");
}
}
