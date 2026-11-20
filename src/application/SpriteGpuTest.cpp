#include "SpriteGpuTest.hpp"
#include "SpriteAssets.hpp"

#include <ModernRetro3dRenderer/ArenaPresentation.hpp>
#include <ModernRetro3dRenderer/Renderer.hpp>
#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace mrr {
namespace {
using Color = std::array<int, 3>;

void expect(bool condition, const char* description) {
    if (!condition) { throw std::runtime_error(std::string("Sprite GPU test: ") + description); }
}

RgbaImage capture(IRenderer& renderer, const RenderScene& scene) {
    RgbaImage image;
    for (unsigned i = 0; i < 5; ++i) {
        if (renderer.render(scene, {}, &image)) { return image; }
    }
    throw std::runtime_error("Sprite GPU test could not present a frame");
}

Color sample(const RgbaImage& image, float x, float y) {
    const auto ix = static_cast<unsigned>(x), iy = static_cast<unsigned>(y);
    expect(ix < image.width && iy < image.height, "sample is outside the framebuffer");
    const auto base = (static_cast<std::size_t>(iy) * image.width + ix) * 4;
    return {image.rgba[base], image.rgba[base + 1], image.rgba[base + 2]};
}

Color atWorld(const RgbaImage& image, const CameraState& camera, Vec3 p) {
    const auto w = static_cast<float>(image.width), h = static_cast<float>(image.height);
    const auto point = projectToNdc(clipFromWorld(camera, w / h), p).value();
    return sample(image, (point.x + 1) * w / 2, (point.y + 1) * h / 2);
}

Color atScreen(const RgbaImage& image, const PixelSettings& pixels, Vec2 p) {
    const auto viewport = pixelViewport(pixels, image.width, image.height);
    return sample(image, viewport.x + p.x * viewport.width / static_cast<float>(pixels.width),
                         viewport.y + p.y * viewport.height / static_cast<float>(pixels.height));
}

bool channel(Color value, unsigned dominant) {
    return value[dominant] > 220 && value[(dominant + 1) % 3] < 20 && value[(dominant + 2) % 3] < 20;
}

SpriteInstance sprite(TextureId texture, SpriteUV coordinates, Vec3 position, std::array<float, 4> tint) {
    SpriteInstance result;
    result.texture = texture;
    result.uv = coordinates;
    result.position = position;
    result.size = {2, 2};
    result.pivot = {0.5F, 0.5F};
    result.billboard = Billboard::fixed;
    result.tint = tint;
    return result;
}

void contactShadow(IRenderer& renderer, const SpriteAtlas& atlas, TextureId texture) {
    ArenaPresentation arena(&atlas, texture);
    const CameraState camera{{3.8F, 4.6F, 6.2F}, {0.5F, 0.4F, 0.6F}, Projection::orthographic};
    FrameState frame;
    const std::vector<TerrainSolid> ground{{{{-5, -0.75F, -5}, {5, 0, 5}}, TerrainKind::floor}};
    frame.world = WorldState{std::make_shared<const std::vector<TerrainSolid>>(ground)};
    frame.objects.push_back({1, ObjectType::player, {{0.55F, 1.20F, 0.62F}}, {}, AnimationState{"jump", 0}, true, {}, {}});
    frame.objects.front().actor = ActorState{ActorKind::player, ActorAction::jump, {}, 6, 6, false, 0.0F,
        {{0.27F, 1.20F, 0.34F}, {0.83F, 2.40F, 0.90F}}, {}};
    arena.advance(frame, camera);
    ArenaVisualSettings visuals;
    visuals.shadowOpacity = 0.78F;
    const auto testSurface = [&](float height) {
        const Vec3 samplePoint{0.55F, height + 0.024F, 0.62F};
        visuals.shadows = false;
        const auto baseline = atWorld(capture(renderer, arena.compose(frame, frame, 1, camera, {}, visuals)), camera, samplePoint);
        visuals.shadows = true;
        const auto shadow = atWorld(capture(renderer, arena.compose(frame, frame, 1, camera, {}, visuals)), camera, samplePoint);
        expect(baseline[0] + baseline[1] + baseline[2] > shadow[0] + shadow[1] + shadow[2] + 20,
               "contact shadow did not darken the simulator's surface underneath an airborne actor");
    };
    testSurface(0);
    auto platform = ground;
    platform.push_back({{{-0.6F, 0, -0.3F}, {1.6F, 0.75F, 1.95F}}, TerrainKind::platform});
    frame.world->terrain = std::make_shared<const std::vector<TerrainSolid>>(std::move(platform));
    frame.objects.front().transform.position.y = 1.75F;
    frame.objects.front().actor->surfaceBelow = 0.75F;
    testSurface(0.75F);
}
}  // namespace

void testSpriteGpu(IRenderer& renderer) {
    const auto id = renderer.uploadSpriteTexture({4, 1, {255, 255, 255, 255, 255, 255, 255, 0,
                                                         255, 255, 255, 128, 0, 0, 0, 255}});
    expect(renderer.atlasPreview(id) != 0, "atlas preview registration failed");
    constexpr std::array<float, 4> red{1, 0, 0, 1}, blue{0, 0, 1, 1};
    constexpr SpriteUV solid{0, 0, 0.25F, 1}, mask{0, 0, 0.5F, 1}, translucent{0.5F, 0, 0.75F, 1};
    RenderScene scene;
    scene.camera = {{0, 0, 6}, {}, Projection::orthographic};
    scene.camera.orthoHeight = 4;
    scene.clearColor = {};
    scene.sprites = {sprite(id, mask, {}, red), sprite(id, solid, {0, 0, -1}, blue)};
    scene.sprites[1].size = {3, 3};
    scene.meshes = {{Primitive::box, {{-0.45F, 0, 1}, {}, {0.34F, 1.2F, 0.18F}}, {{0, 1, 0}, 0, 1}, {}}};
    for (const auto projection : {Projection::orthographic, Projection::perspective}) {
        scene.camera.projection = projection;
        if (projection == Projection::perspective) { scene.camera.eye = {-0.65F, 1.2F, 6}; }
        const auto image = capture(renderer, scene);
        expect(channel(atWorld(image, scene.camera, {-0.88F, 0, 0}), 0), "cutout sprite did not draw in front of the blue sprite");
        expect(channel(atWorld(image, scene.camera, {-0.45F, 0, 1.09F}), 1), "foreground mesh did not occlude the sprite");
        expect(channel(atWorld(image, scene.camera, {0.55F, 0, 0}), 2), "transparent pixels hid a sprite behind the cutout");
    }
    scene.sprites[0] = sprite(id, solid, {}, red);
    scene.sprites[0].style.depthTest = false;
    scene.sprites.pop_back();
    expect(channel(atWorld(capture(renderer, scene), scene.camera, {-0.45F, 0, 1.09F}), 0),
           "occlusion diagnostic could not bypass mesh depth");

    scene.meshes.clear();
    scene.sprites = {sprite(id, translucent, {0, 0, 0.7F}, red), sprite(id, translucent, {}, blue)};
    for (auto& quad : scene.sprites) { quad.style = {SpriteFilter::nearest, SpriteBlend::alpha, false, 0}; }
    scene.sprites[0].billboard = Billboard::screenFacing;
    scene.sprites[1].billboard = Billboard::upright;
    scene.camera.eye = {0, 0, 6};
    const auto blended = atWorld(capture(renderer, scene), scene.camera, {});
    expect(blended[0] > blended[2] + 20 && blended[2] > 35 && blended[1] < 10,
           "blended sprites did not sort or composite back to front");
    scene.sprites[0].style.alphaCutoff = 0.75F;
    const auto clipped = atWorld(capture(renderer, scene), scene.camera, {});
    expect(clipped[0] < 10 && clipped[2] > 110, "custom alpha cutoff did not discard the foreground sprite");

    // A cutout without depth writes leaves depth available for a subsequent farther sprite.
    scene.sprites = {sprite(id, solid, {0, 0, 0.7F}, red), sprite(id, solid, {}, blue)};
    scene.sprites[0].style.depthWrite = false;
    expect(channel(atWorld(capture(renderer, scene), scene.camera, {}), 2), "sprite depth writing could not be disabled");

    scene.pixels = {160, 100, true, true, true, true};
    auto quad = sprite(id, {0.5F, 0, 1, 1}, {20, 20, 0}, {1, 1, 1, 1});
    quad.space = SpriteSpace::screen;
    quad.pivot = {0, 0};
    quad.size = {80, 30};
    scene.sprites = {quad};
    const auto nearest = capture(renderer, scene);
    expect(atScreen(nearest, scene.pixels, {59, 35})[0] > 240 && atScreen(nearest, scene.pixels, {60, 35})[0] < 10,
           "nearest filtering did not preserve the hard transition on the virtual canvas");
    scene.sprites[0].style.filter = SpriteFilter::linear;
    const auto linear = capture(renderer, scene);
    const auto mixed = atScreen(linear, scene.pixels, {59, 35})[0];
    expect(mixed > 110 && mixed < 230, "linear filtering produced no interpolated color");
    scene.pixels.width = 192;
    scene.pixels.height = 108;
    expect(atScreen(capture(renderer, scene), scene.pixels, {35, 35})[0] > 225, "virtual render target resize lost the sprite");

    const auto atlas = loadSpriteAtlas(demoAtlasPath());
    auto badAtlas = atlas;
    ++badAtlas.width;
    bool rejected = false;
    try { loadAtlasImage(badAtlas); } catch (const std::runtime_error&) { rejected = true; }
    expect(rejected, "PNG metadata width mismatch was accepted");
    badAtlas = atlas;
    badAtlas.texture = demoAtlasPath();
    rejected = false;
    try { loadAtlasImage(badAtlas); } catch (const std::runtime_error&) { rejected = true; }
    expect(rejected, "non-PNG file was accepted as an atlas image");

    const auto replacement = renderer.uploadSpriteTexture(loadAtlasImage(atlas));
    renderer.releaseSpriteTexture(id);
    expect(renderer.atlasPreview(id) == 0 && renderer.atlasPreview(replacement) != 0, "atlas lifetime/handle isolation failed");
    expect(atScreen(capture(renderer, scene), scene.pixels, {35, 35})[0] < 10, "released sprite atlas was still drawn");

    const auto& walk = atlas.actors.at("player").clips.at("walk");
    scene.sprites[0].texture = replacement;
    scene.sprites[0].size = {64, 80};
    scene.sprites[0].style.filter = SpriteFilter::nearest;
    scene.sprites[0].uv = atlas.uv(animationFrame(walk, 0, 0.0));
    const auto first = capture(renderer, scene);
    scene.sprites[0].uv = atlas.uv(animationFrame(walk, 0, 0.22));
    const auto next = capture(renderer, scene);
    expect(first.rgba != next.rgba, "authored walking cells rendered identically");
    contactShadow(renderer, atlas, replacement);
    renderer.releaseSpriteTexture(replacement);
    RenderScene analysisScene;analysisScene.clearColor={.02F,.03F,.04F};
    const auto clean=capture(renderer,analysisScene);
    unsigned overlayCalls{};
    const auto overlay=[&]{++overlayCalls;ImGui::GetForegroundDrawList()->AddRectFilled({16,16},{216,216},IM_COL32(255,0,0,255));};
    RgbaImage withOverlay,withoutOverlay;
    expect(renderer.render(analysisScene,overlay,&withOverlay),"overlay comparison capture failed");
    expect(withOverlay.rgba!=clean.rgba,"overlay did not contribute captured pixels");
    analysisScene.captureSceneOnly=true;
    expect(renderer.render(analysisScene,overlay,&withoutOverlay),"scene-only analysis capture failed");
    expect(overlayCalls==2&&withoutOverlay.rgba==clean.rgba,"analysis capture omitted input processing or retained overlay pixels");
    std::cout << "Sprite GPU readback passed: PNG validation, animated atlas pixels, atlas lifetime, two camera angles, mesh occlusion, alpha clipping, "
                 "sorted blending, optional depth writes, screen-space quads, filtering, virtual target resize, and floor/platform contact shadows.\n";
}
}  // namespace mrr
