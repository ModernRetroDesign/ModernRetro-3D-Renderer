#include "ProfileGpuTest.hpp"
#include "SpriteAssets.hpp"
#include "Mock3D.hpp"

#include <ModernRetro3dRenderer/ProfileRuntime.hpp>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace mrr {
namespace {
void expect(bool condition, std::string message) {
    if (!condition) { throw std::runtime_error("Profile GPU test: " + message); }
}

RgbaImage capture(IRenderer& renderer, const RenderScene& scene) {
    RgbaImage image;
    for (unsigned attempt = 0; attempt < 5; ++attempt) {
        if (renderer.render(scene, {}, &image)) { return image; }
    }
    throw std::runtime_error("Profile GPU test could not present a frame");
}

unsigned changedPixels(const RgbaImage& a, const RgbaImage& b) {
    expect(a.width == b.width && a.height == b.height && a.rgba.size() == b.rgba.size(), "capture dimensions differ");
    unsigned different{};
    for (std::size_t i = 0; i < a.rgba.size(); i += 4) {
        if (std::abs(a.rgba[i] - b.rgba[i]) + std::abs(a.rgba[i + 1] - b.rgba[i + 1]) +
            std::abs(a.rgba[i + 2] - b.rgba[i + 2]) > 18) {
            ++different;
        }
    }
    return different;
}
}

void testProfileGpu(IRenderer& renderer, const std::filesystem::path& root) {
    testCharacterGpu(renderer,root);
    const auto atlas = loadSpriteAtlas(demoAtlasPath());
    const auto texture = renderer.uploadSpriteTexture(loadAtlasImage(atlas));
    ProfileRuntime runtime(root, renderer, &atlas, texture);
    Mock3D arena;
    expect(arena.initialize() == EmulatorResult<>{} && arena.loadGame(mock3DGame) == EmulatorResult<>{}, "starting arena");
    for (unsigned i = 0; i < 46; ++i) {
        expect(arena.setInput({.moveZ = -1, .run = true, .attackPressed = i == 25}) == EmulatorResult<>{}, "steering");
        expect(arena.stepFrame() == EmulatorResult<>{}, "stepping");
    }
    const auto frame = arena.decode().value();
    const auto pilot = frame.player->object;
    ArenaPresentation base(&atlas, texture);
    ArenaCamera follow;
    CameraRig rig;
    RenderScene scene;
    const auto renderTheme = [&](const char* id) {
        if (!runtime.activate(id, "mock-arena", mock3DGame)) { expect(false, runtime.message()); }
        auto* visual = runtime.active();
        const auto& profile = visual->profile();
        follow.clear();
        follow.advance(frame, profile.arenaCamera, 0);
        const auto camera = follow.resolve(rig, profile.camera, profile.arenaCamera, frame, frame, 1);
        base.advance(frame, camera, visual);
        visual->advance(frame, camera);
        scene = base.compose(frame, frame, 1, camera, profile.presentation, profile.arena, visual);
        const auto after = arena.decode().value();
        expect(after.number == frame.number && after.player->collectibles == frame.player->collectibles &&
            after.objects.front().transform.position == frame.objects.front().transform.position,
            "theme changed running game state");
        return capture(renderer, scene);
    };
    const auto original = renderTheme("arena-original");
    expect(std::ranges::find(scene.meshes, pilot, &MeshInstance::source) != scene.meshes.end(), "original pilot mesh missing");
    const auto retro = renderTheme("arena-retro");
    const auto directional = std::ranges::find(scene.sprites, pilot, &SpriteInstance::source);
    expect(directional != scene.sprites.end() && directional->texture == texture && directional->directionCount > 1 &&
           scene.pixels.lowResolution, "profile did not select a directional sprite and retro resolution");
    const auto hybrid = renderTheme("arena-hybrid");
    expect(changedPixels(original, retro) > 5000 && changedPixels(original, hybrid) > 5000,
           "themes did not produce distinct framebuffer colors");
    const auto replacement = std::ranges::find_if(scene.meshes, [](const MeshInstance& item) {
        return item.mesh && item.material.texture;
    });
    expect(replacement != scene.meshes.end(), "hybrid did not bind an external mesh and material texture");
    const auto handles = runtime.active()->handles();
    expect(runtime.reload("mock-arena", mock3DGame), "unchanged profile did not reload");
    expect(runtime.active()->handles().at("armor").mesh == handles.at("armor").mesh &&
           runtime.active()->handles().at("panels").texture == handles.at("panels").texture, "GPU resources were replaced on an unchanged reload");
    expect(!runtime.activate("missing-profile", "mock-arena", mock3DGame) &&
           runtime.active()->profile().id == "arena-hybrid", "failed activation discarded the theme");

    // Isolate the authored geometry and sampled albedo so changes in camera or background cannot satisfy these checks.
    RenderScene isolated;
    isolated.camera = {{2, 2.8F, 5}, {}, Projection::orthographic, .72F, 3};
    isolated.meshes.push_back(*replacement);
    isolated.meshes.front().transform = {{}, {0, .34F, 0}, {1.5F, 1.15F, 1.3F}};
    const auto custom = capture(renderer, isolated);
    isolated.meshes.front().material.texture = 0;
    const auto untextured = capture(renderer, isolated);
    expect(changedPixels(custom, untextured) > 800, "authored albedo did not change rendered pixels");
    isolated.meshes.front().mesh = 0;
    isolated.meshes.front().primitive = Primitive::box;
    const auto box = capture(renderer, isolated);
    expect(changedPixels(untextured, box) > 800, "authored geometry did not change the rendered mesh");
    SpriteInstance background;
    background.texture = handles.at("panels").texture;
    background.space = SpriteSpace::screen;
    background.pivot = {};
    background.size = {320, 200};
    background.style = {SpriteFilter::nearest, SpriteBlend::alpha, false, 0, false};
    isolated.backgrounds.push_back(background);
    const auto backdrop = capture(renderer, isolated);
    expect(changedPixels(box, backdrop) > 800, "profile background layer did not draw behind the mesh");
    const auto modern = renderTheme("arena-modern-hybrid");
    expect(scene.graphics.enabled && !scene.lights.empty() && changedPixels(hybrid,modern)>1000,
        "advanced hybrid theme failed to render");
    expect(std::ranges::any_of(scene.meshes,[](const auto& mesh){return mesh.material.normalTexture && mesh.material.ormTexture;}),
        "PBR linear material maps were not uploaded");
    static_cast<void>(renderTheme("arena-modern-mesh"));
    runtime.deactivate();
    renderer.releaseSpriteTexture(texture);
    std::cout << "Profile GPU test passed: three themes, directional sprites, external geometry and sampled material, reuse and rollback.\n";
}
} // namespace mrr
