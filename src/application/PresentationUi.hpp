#pragma once

#include <ModernRetro3dRenderer/ArenaPresentation.hpp>
#include <ModernRetro3dRenderer/Renderer.hpp>

namespace mrr {

class ArenaInput;

struct PresentationUi {
    PresentationSettings scene;
    CameraSettings camera;
    ArenaVisualSettings arena;
    ArenaCameraSettings arenaCamera;
    bool interpolate = true;
    bool guides = false;
    bool showAtlas = false;
    unsigned inspectedActor{};
};

void presentationPanel(PresentationUi& settings, const RenderScene& scene, const IRenderer& renderer,
                       const SpriteAtlas* atlas, double spriteMilliseconds);
void presentationGuides(const PresentationUi& settings, const RenderScene& scene, const IRenderer& renderer,
                        const SpriteAtlas* atlas, TextureId texture, const FrameState* arena = nullptr);
void arenaPanel(PresentationUi& settings, const FrameState& frame, const ArenaPresentation& arena, ArenaInput& input);

}  // namespace mrr
