// SPDX-License-Identifier: MIT
#pragma once
#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>
namespace mrr {
struct SampleStatistics {
    std::size_t count{}, longFrames{};
    double mean{}, median{}, p95{}, p99{}, maximum{}, variance{};
};
SampleStatistics sampleStatistics(std::vector<double>, double budget = 16.667);
// Fixed storage per stage, bounded stage names. Export is explicit and local.
class PerformanceHistory {
public:
    static constexpr std::size_t capacity=512, stageLimit=32;
    void add(std::string_view, double);
    SampleStatistics statistics(std::string_view) const;
    void clear() { stages_.clear(); }
    void exportJson(const std::filesystem::path &, std::string_view device) const;
    std::vector<std::string> names() const;
private:
    struct Samples { std::array<double,capacity> values{};std::size_t next{},count{}; };
    std::map<std::string,Samples,std::less<>> stages_;
};
struct PerformanceFrame {
    std::uint64_t sourceFrame{}, steps{};
    double input{}, emulation{}, snapshot{}, extraction{}, decoding{}, scene{}, animation{}, snapshotAge{};
    double backlogFrames{}, discardedWallMilliseconds{};
};
struct ResourceStatistics {
    std::uint64_t meshBytes{},textureBytes{},meshUploads{},textureUploads{},textureUpdates{},releasedMeshes{},releasedTextures{};
    unsigned meshes{},textures{};
};
struct PipelineCacheStatistics {
    std::string status="uninitialized", reason, shaderDigest, key;
    std::uint64_t candidateBytes{}, acceptedBytes{}, storedBytes{}, writtenBytes{}, shaderBytes{};
    unsigned pipelines{};
    double loadMilliseconds{}, saveMilliseconds{}, serializationMilliseconds{},
        pipelineMilliseconds{}, shaderMilliseconds{};
    bool persistent{}, accepted{}, previous{}, saved{};
};
struct ProcessMemoryStatistics { std::uint64_t workingSet{},privateCommit{},peakWorkingSet{};bool available{}; };
ProcessMemoryStatistics processMemoryStatistics();
} // namespace mrr
