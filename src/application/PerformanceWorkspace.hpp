// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/Renderer.hpp>
namespace mrr {
class PerformanceWorkspace {
public:
    bool visible{}, recording{};
    PerformanceFrame frame;
    PerformanceHistory history;
    void draw(IRenderer &);
    void rendered(const RenderTimings &,double total);
private:
    std::vector<std::filesystem::path> reports_;
    int selectedReport_{};
    std::string benchmarkSummary_,benchmarkMessage_;
};
int runPerformanceBenchmark(IRenderer &,const std::filesystem::path &profiles,const std::filesystem::path &output,unsigned frames,unsigned objects,unsigned seconds);
}
