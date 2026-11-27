// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/ProfileBootstrap.hpp>
#include <ModernRetro3dRenderer/Reconstruction.hpp>

namespace mrr::authoring {
struct AnalysisBudget {
    unsigned frames=32,memoryBytes=512,candidates=32,graphics=128,objects=64;
    std::size_t bytes=16*1024*1024;
};
struct ProfileAnalysis {
    DraftProfile draft;
    std::string reportJson;
    unsigned analyzedFrames{},suggestions{};
};
// Reads immutable, already captured observations only. No emulator APIs.
ProfileAnalysis analyzeRecording(ProfileManager&,const analysis::Recording&,std::string id,std::string title,
    std::string_view mode,const AnalysisBudget& = {},const reconstruction::AssetLibrary* = nullptr,
    const std::function<bool()>& cancelled={},const std::function<void(unsigned,unsigned)>& progress={});
} // namespace mrr::authoring
