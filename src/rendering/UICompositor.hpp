// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/Renderer.hpp>
#include <imgui.h>

namespace mrr {
// Separate draw data keeps product UI in scene-only captures without debug windows.
class UICompositor {
public:
    void prepare(const std::shared_ptr<const UIPresentation>&,const UIContext&);
    void build(const IRenderer&);
    bool fallback()const noexcept{return batch_.fullFrameFallback;}
    ImDrawData* data()noexcept{return &data_;}
    void timings(RenderTimings&,double preparation)const;
    const UIBatch& batch()const noexcept{return batch_;}
private:
    TextLayoutCache text_;
    UIBatch batch_;
    std::unique_ptr<ImDrawList> list_;
    ImDrawData data_;
    UIContext context_;
    std::optional<std::uint64_t> frame_;
    std::string scene_;
};
} // namespace mrr
