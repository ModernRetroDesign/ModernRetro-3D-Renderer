#include <doctest/doctest.h>
#include <ModernRetro3dRenderer/DemoPresentation.hpp>
#include "MockEmulator.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <sstream>

namespace mrr {
namespace {
constexpr float pi = std::numbers::pi_v<float>;

constexpr auto fixture = R"({
    "version":1,"texture":"test.png","width":32,"height":32,
    "grid":{"x":1,"y":2,"columns":2,"rows":2,"frameWidth":4,"frameHeight":6,"strideX":8},
    "frames":[{"x":20,"y":24,"width":12,"height":8}],
    "actors":{"test":{"size":[1,2],"pivot":[0.5,1],"defaultClip":"custom",
      "clips":{"custom":{"speed":2,"directions":[{"start":0,"stride":2,"durationsMs":[100,200]},
        {"frames":[{"index":4,"ms":300}],"flipY":true},{"start":3,"durationsMs":[300]},{"mirrorFrom":1}]}}}}
})";

TEST_CASE("Grid and explicit rectangles provide bounded top-left UVs and independent flips") {
    std::istringstream stream(fixture);
    const auto atlas = readSpriteAtlas(stream);
    REQUIRE(atlas.frames.size() == 5);
    const auto uv = atlas.uv(3);
    CHECK(uv.u0 == 9.0F / 32);
    CHECK(uv.v0 == 8.0F / 32);
    CHECK(uv.u1 == 13.0F / 32);
    CHECK(uv.v1 == 14.0F / 32);
    const auto flipped = atlas.uv(4, true, true);
    CHECK(flipped.u0 == 1);
    CHECK(flipped.v0 == 1);
    CHECK(flipped.u1 == 20.0F / 32);
    CHECK(flipped.v1 == 24.0F / 32);
    const auto& clip = atlas.actors.at("test").clips.at("custom");
    CHECK(clip.directions[1].flipY);
    CHECK(clip.directions[3].flipX);
    CHECK(clip.directions[3].flipY);
    CHECK(clip.directions[3].frames.front().index == 4);
    CHECK_THROWS(atlas.uv(5));
}
TEST_CASE("sprite identity indexing preserves ambiguity, hidden duplicates and despawn history") {
    std::istringstream input(fixture);auto atlas=readSpriteAtlas(input);const auto &definition=atlas.actors.at("test");
    SpriteAnimator animator;FrameState frame;ObjectState actor;actor.id=7;actor.animation=AnimationState{"custom",0,false};frame.objects={actor};
    const CameraState camera{{0,1,5},{},Projection::perspective};
    const auto advance=[&](std::uint64_t number,double time){frame.number=number;frame.simulationSeconds=time;animator.advance(frame,camera,[&](const auto&){return SpriteSelection{&definition,"custom"};});};
    advance(1,0);advance(2,.2);CHECK(animator.sample(actor,definition,atlas,1,camera,.2).animationSeconds==doctest::Approx(.2));
    auto duplicate=actor;duplicate.visible=false;frame.objects.push_back(duplicate);advance(3,.3);
    CHECK(animator.sample(actor,definition,atlas,1,camera,.3).animationSeconds==0);
    frame.objects.pop_back();advance(4,.4);CHECK(animator.sample(actor,definition,atlas,1,camera,.5).animationSeconds==doctest::Approx(.1));
    frame.objects.clear();advance(5,.6);frame.objects={actor};advance(6,.8);CHECK(animator.sample(actor,definition,atlas,1,camera,.9).animationSeconds==doctest::Approx(.1));
}

TEST_CASE("Animation time supports speed, nonuniform intervals, wrapping and hold-last") {
    std::istringstream stream(fixture);
    auto clip = readSpriteAtlas(stream).actors.at("test").clips.at("custom");
    CHECK(animationFrame(clip, 0, 0.049) == 0);
    CHECK(animationFrame(clip, 0, 0.05) == 2);
    CHECK(animationFrame(clip, 0, 0.149) == 2);
    CHECK(animationFrame(clip, 0, 0.15) == 0);
    CHECK(animationFrame(clip, 3, 5) == 4);
    clip.loop = false;
    CHECK(animationFrame(clip, 0, 90) == 2);
    CHECK(animationFrame(clip, 0, -1) == 0);
}

TEST_CASE("Sprite atlas loader rejects invalid UVs, durations, paths and mirror chains") {
    for (const auto [needle, replacement] : {std::pair{"\"x\":20", "\"x\":21"}, {"[100,200]", "[0,200]"},
            {"test.png", "../test.png"}, {"test.png", "test.jpg"}, {"\"version\":1", "\"version\":3"},
            {"\"mirrorFrom\":1", "\"mirrorFrom\":3"}, {"\"index\":4", "\"index\":5"}}) {
        auto json = std::string(fixture);
        json.replace(json.find(needle), std::char_traits<char>::length(needle), replacement);
        std::istringstream stream(json);
        CHECK_THROWS(readSpriteAtlas(stream));
    }
    std::istringstream truncated("{");
    CHECK_THROWS(readSpriteAtlas(truncated));
    CHECK_THROWS(loadSpriteAtlas("missing-atlas.json"));
}

TEST_CASE("Four, eight and sixteen view sectors wrap and honor angular hysteresis") {
    for (const auto count : {4U, 8U, 16U}) {
        const float sector = 2 * pi / static_cast<float>(count);
        for (unsigned i = 0; i < count; ++i) {
            const auto center = static_cast<float>(i) * sector;
            CHECK(selectDirection(center, count, 0) == i);
            CHECK(selectDirection(center - 2 * pi, count, 0) == i);
        }
        const float hysteresis = sector * 0.12F;
        CHECK(selectDirection(sector * 0.52F, count, hysteresis, 0) == 0);
        CHECK(selectDirection(sector * 0.65F, count, hysteresis, 0) == 1);
        CHECK(selectDirection(sector * 0.48F, count, hysteresis, 1) == 1);
        CHECK(selectDirection(sector * 0.35F, count, hysteresis, 1) == 0);
        CHECK(selectDirection(-sector * 0.52F, count, hysteresis, 0) == 0);
        CHECK(selectDirection(-sector * 0.65F, count, hysteresis, 0) == count - 1);
    }
    CameraState camera{{5, 1, 0}, {0, 1, 0}};
    CHECK(viewAngle(camera, {}, 0).value() == doctest::Approx(pi / 2));
    CHECK(viewAngle(camera, {}, pi / 2).value() == doctest::Approx(0));
    camera.projection = Projection::orthographic;
    CHECK(viewAngle(camera, {10, 0, 0}, 0).value() == doctest::Approx(pi / 2));
    camera.eye = {0, 10, 0};
    camera.target = {};
    CHECK_FALSE(viewAngle(camera, {}, 0));
}

TEST_CASE("Projection, billboard modes, anchors and pixel alignment share camera math") {
    CameraState camera{{0, 0, 5}, {0, 0, 0}};
    camera.nearPlane = 1;
    camera.farPlane = 9;
    for (const auto projection : {Projection::perspective, Projection::orthographic}) {
        camera.projection = projection;
        const auto clip = clipFromWorld(camera, 1.5F);
        CHECK(projectToNdc(clip, {0, 0, 4})->z == doctest::Approx(0));
        CHECK(projectToNdc(clip, {0, 0, -4})->z == doctest::Approx(1));
        CHECK(projectToNdc(clip, {0, 1, 0})->y < 0);
    }
    camera.eye = {1, 8, 5};
    SpriteInstance sprite;
    sprite.position = {2, 1, 4};
    sprite.size = {2, 3};
    for (const auto billboard : {Billboard::screenFacing, Billboard::upright, Billboard::fixed}) {
        sprite.billboard = billboard;
        const auto [o, r, d] = spritePlane(sprite, camera, false);
        CHECK(dot(r, r) == doctest::Approx(4));
        CHECK(dot(d, d) == doctest::Approx(9));
        CHECK(dot(r, d) == doctest::Approx(0));
        CHECK((o + r * 0.5F + d).z == doctest::Approx(sprite.position.z));
        if (billboard == Billboard::upright) { CHECK(d == Vec3{0, -3, 0}); }
        if (billboard == Billboard::fixed) { CHECK(r == Vec3{2, 0, 0}); }
        if (billboard == Billboard::screenFacing) { CHECK(dot(r, cameraBasis(camera).forward) == doctest::Approx(0)); }
    }
    camera.eye = sprite.position;
    camera.target = sprite.position;
    CHECK(std::isfinite(spritePlane(sprite, camera, false).origin.y));
    for (const auto mode : {Billboard::screenFacing, Billboard::upright}) {
        sprite.billboard = mode;
        camera.target = sprite.position;
        camera.eye = sprite.position + Vec3{0.002F, 5, 0};
        const auto first = spritePlane(sprite, camera, false);
        camera.eye = sprite.position + Vec3{-0.002F, 5, 0};
        const auto second = spritePlane(sprite, camera, false);
        CHECK(dot(first.right, second.right) > 3.9F);
    }
    sprite.space = SpriteSpace::screen;
    sprite.position = {9.4F, 10.6F, 0};
    CHECK(spritePlane(sprite, camera, true).origin == Vec3{8, 8, 0});
    PixelSettings pixels;
    const auto viewport = pixelViewport(pixels, 1000, 700);
    CHECK(viewport.width == 960);
    CHECK(viewport.height == 600);
    CHECK(viewport.x == 20);
    CHECK(viewport.y == 50);
    CHECK(pixelViewport(pixels, 160, 110).width == 160);
}

TEST_CASE("Directional history advances on ticks and a reappearing actor starts its own clip") {
    const auto atlas = loadSpriteAtlas(MRR_TEST_ATLAS);
    const auto& actor = atlas.actors.at("player");
    const std::array binding{SpriteBinding{ObjectType::player, &actor}};
    FrameState frame;
    frame.objects.push_back({41, ObjectType::player, {}, {}, AnimationState{"walk", 0}, true, {}, {}});
    SpriteAnimator animator;
    CameraState camera{{0, 1, 8}, {0, 0, 0}};
    animator.advance(frame, camera, binding);
    const auto sample = [&](double time) { return animator.sample(frame.objects.front(), actor, atlas, 1, camera, time); };
    CHECK(sample(0).direction == 0);
    CHECK(sample(0).clip == "walk");
    const auto first = sample(0).frame;
    CHECK(sample(0.16).frame != first);
    camera.eye = {3.46F, 1, 8}; // In the hysteresis band on the far side of the 22.5 degree boundary.
    for (unsigned i = 0; i < 30; ++i) { CHECK(sample(0.16).direction == 0); }
    frame.number = 1;
    frame.simulationSeconds = 0.16;
    animator.advance(frame, camera, binding);
    CHECK(sample(0.16).direction == 0);
    camera.eye.x = 5;
    ++frame.number;
    animator.advance(frame, camera, binding);
    CHECK(sample(0.16).direction == 1);
    camera.eye = {0, 10, 0};
    ++frame.number;
    animator.advance(frame, camera, binding);
    CHECK(sample(0.16).direction == 1);

    const auto saved = frame.objects.front();
    frame.objects.clear();
    ++frame.number;
    animator.advance(frame, camera, binding);
    frame.objects.push_back(saved);
    ++frame.number;
    frame.simulationSeconds = 0.65;
    animator.advance(frame, camera, binding);
    CHECK(sample(0.65).direction == 0);
    CHECK(sample(0.65).frame == first);
    frame.objects.front().animation = AnimationState{"unknown-core-animation", 0};
    animator.advance(frame, camera, binding);
    CHECK(sample(0.65).clip == "idle");
}

TEST_CASE("Live representation switches preserve the mock replay and object lifetime") {
    const auto atlas = loadSpriteAtlas(MRR_TEST_ATLAS);
    DemoPresentation visual(atlas, 9);
    MockEmulator emulator, reference;
    for (auto* instance : {&emulator, &reference}) {
        REQUIRE(instance->initialize() == EmulatorResult<>{});
        REQUIRE(instance->loadGame(mockGame) == EmulatorResult<>{});
    }
    MockDecoder decoder(emulator);
    FrameState previous = decoder.decode().value();
    visual.advance(previous, *previous.camera, scriptedRoamingCamera(0));
    bool sawPickup = false;
    CameraRig rig;
    CameraSettings view;
    PresentationSettings settings;
    for (unsigned i = 0; i < 105; ++i) {
        const InputState input{false, i < 70, i == 34};
        REQUIRE(emulator.setInput(input) == EmulatorResult<>{});
        REQUIRE(reference.setInput(input) == EmulatorResult<>{});
        REQUIRE(emulator.stepFrame() == EmulatorResult<>{});
        REQUIRE(reference.stepFrame() == EmulatorResult<>{});
        const auto frame = decoder.decode().value();
        const auto camera = rig.resolve(view, *frame.camera, false);
        const auto lab = rig.resolve(view, scriptedRoamingCamera(frame.simulationSeconds), true);
        visual.advance(frame, camera, lab);

        settings.mode = PresentationMode::meshes;
        const auto meshes = visual.compose(previous, frame, 0.5F, settings, camera);
        REQUIRE(meshes.sprites.empty());
        CHECK(std::ranges::any_of(meshes.meshes, [](const MeshInstance& mesh) { return mesh.source == 1; }));
        settings.mode = PresentationMode::hybrid;
        const auto hybrid = visual.compose(previous, frame, 0.5F, settings, camera);
        REQUIRE(hybrid.sprites.size() == 2);
        CHECK(hybrid.sprites[0].source == 1);
        CHECK(hybrid.sprites[0].texture == 9);
        CHECK(hybrid.sprites[0].position == interpolatePosition(previous, frame, frame.objects[0], 0.5F));
        CHECK_FALSE(std::ranges::any_of(hybrid.meshes, [](const MeshInstance& mesh) { return mesh.source == 1; }));
        CHECK(std::ranges::any_of(hybrid.meshes, [](const MeshInstance& mesh) { return mesh.source == 3; }) == (frame.player->collectibles == 0));
        if (frame.player->collectibles) { sawPickup = true; }

        settings.mode = (i % 2 == 0) ? PresentationMode::flat : PresentationMode::roaming;
        const bool courtyard = settings.mode == PresentationMode::roaming;
        const auto other = visual.compose(previous, frame, 0.5F, settings, courtyard ? lab : camera);
        REQUIRE_FALSE(other.sprites.empty());
        CHECK(other.meshes.empty() != courtyard);
        CHECK(other.sprites.back().space == (courtyard ? SpriteSpace::world : SpriteSpace::screen));
        const auto actual = emulator.snapshot().value(), expected = reference.snapshot().value();
        CHECK(actual.number == expected.number);
        CHECK(actual.x == expected.x);
        CHECK(actual.y == expected.y);
        CHECK(actual.enemyX == expected.enemyX);
        CHECK(actual.cameraX == expected.cameraX);
        CHECK(actual.collected == expected.collected);
        previous = frame;
    }
    CHECK(sawPickup);
}

TEST_CASE("Courtyard motion changes both ground axes and the free camera moves independently") {
    const auto first = scriptedRoamingFrame(0, 0);
    const auto next = scriptedRoamingFrame(60, 1);
    CHECK(first.objects[0].transform.position.x != next.objects[0].transform.position.x);
    CHECK(first.objects[0].transform.position.z != next.objects[0].transform.position.z);
    auto initial = scriptedRoamingCamera(0);
    CameraRig rig;
    rig.seedFree(initial);
    rig.moveFree({1, 0, 1}, {0.35F, -0.1F}, 0.25F);
    CameraSettings settings;
    settings.mode = CameraMode::free;
    settings.projection = Projection::orthographic;
    const auto visual = rig.resolve(settings, initial, true);
    CHECK(visual.projection == Projection::orthographic);
    CHECK_FALSE(visual.eye == initial.eye);
    CHECK_FALSE(cameraBasis(visual).forward == cameraBasis(initial).forward);
    CHECK(scriptedRoamingFrame(60, 1).objects[0].transform.position == next.objects[0].transform.position);
}

}  // namespace
}  // namespace mrr
