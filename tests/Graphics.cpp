#include <ModernRetro3dRenderer/Gltf.hpp>
#include <ModernRetro3dRenderer/Particles.hpp>
#include <ModernRetro3dRenderer/Profiles.hpp>
#include <doctest/doctest.h>
#include <fstream>
#include <chrono>
#include <limits>
#include <nlohmann/json.hpp>
#include <sstream>

namespace mrr {
namespace {
using Json = nlohmann::json;
std::string read(const std::filesystem::path &path) {
    std::ifstream file(path, std::ios::binary);
    REQUIRE(file.good());
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}
TEST_CASE("Advanced graphics presets validate and follow hardware limits") {
    for (const auto quality : {Quality::low, Quality::medium, Quality::high, Quality::ultra}) {
        auto settings = graphicsPreset(quality);
        CHECK_NOTHROW(validateGraphics(settings));
        const auto legacy = constrainGraphics(settings, {});
        CHECK_FALSE(legacy.enabled);
        CHECK_FALSE(legacy.shadows);
        settings.requestRayTracing = true;
        GraphicsCapabilities caps;
        caps.hdr = caps.sampledDepth = true;
        caps.maxImageDimension = 1024;
        const auto compatible = constrainGraphics(settings, caps);
        CHECK(compatible.enabled);
        CHECK(compatible.shadowResolution * 3 <= caps.maxImageDimension);
        CHECK_FALSE(compatible.requestRayTracing);
    }
    GraphicsSettings invalid;
    invalid.exposure = std::numeric_limits<float>::quiet_NaN();
    CHECK_THROWS_AS(validateGraphics(invalid), std::invalid_argument);
    invalid = {};
    invalid.shadowResolution = 513;
    CHECK_THROWS_AS(validateGraphics(invalid), std::invalid_argument);
    CHECK_THROWS_AS(parseGraphics(R"({"version":1,"quality":2,"roughness":2,"exposure":-1})"),
                    std::invalid_argument);
}
TEST_CASE("Graphics settings publish and replace a persisted user configuration") {
    const auto suffix=std::chrono::steady_clock::now().time_since_epoch().count();
    const auto path = std::filesystem::temp_directory_path() / ("mrr-graphics-"+std::to_string(suffix)+".json");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
        }
    } cleanup{path};
    auto settings = graphicsPreset(Quality::medium);
    saveGraphics(path, settings);
    CHECK(loadGraphics(path) == settings);
    settings.exposure = 2;
    settings.bloom = false;
    settings.ambient = {.2F, .3F, .4F};
    saveGraphics(path, settings);
    CHECK(loadGraphics(path) == settings);
}
TEST_CASE("Directional point and spot lights reject invalid ranges and cones") {
    for (const auto type : {LightType::directional, LightType::point, LightType::spot}) {
        Light light;
        light.type = type;
        CHECK_NOTHROW(validateLight(light));
        light.range = 0;
        CHECK_THROWS_AS(validateLight(light), std::invalid_argument);
    }
    Light invalid;
    invalid.innerCone = invalid.outerCone;
    CHECK_THROWS_AS(validateLight(invalid), std::invalid_argument);
    invalid = {};
    invalid.direction = {};
    CHECK_THROWS_AS(validateLight(invalid), std::invalid_argument);
}
TEST_CASE("Material fallback and PBR factors have bounded linear values") {
    Material material{{1, 1, 1}};
    CHECK_NOTHROW(validateMaterial(material));
    CHECK(material.metallic == 0);
    CHECK(material.roughness == .75F);
    CHECK(material.opacity == 1);
    material.roughness = 2;
    CHECK_THROWS_AS(validateMaterial(material), std::invalid_argument);
    material.roughness = .5F;
    material.normalScale = std::numeric_limits<float>::quiet_NaN();
    CHECK_THROWS_AS(validateMaterial(material), std::invalid_argument);
}
TEST_CASE("Visibility testing uses the Vulkan depth range and conservative bounds") {
    const auto clip = clipFromWorld({{0, 0, 5}, {}, Projection::perspective, .7F, 8, .1F, 100}, 1);
    CHECK(visibleBounds(clip, {{-1, -1, -1}, {1, 1, 1}}));
    CHECK_FALSE(visibleBounds(clip, {{100, -1, -1}, {102, 1, 1}}));
    CHECK_FALSE(visibleBounds(clip, {{-1, -1, 6}, {1, 1, 7}}));
}
TEST_CASE("Particles deduplicate events, pause with snapshots, honor budgets and reset") {
    ParticleSystem particles;
    FrameState frame;
    frame.number = 1;
    frame.simulationSeconds = 1;
    frame.events.push_back({GameplayEventType::collectiblePickedUp, 3, 1, 1, {0, 1, 0}});
    particles.observe(frame);
    REQUIRE(particles.size() == 1);
    particles.observe(frame);
    CHECK(particles.size() == 1);
    RenderScene first;
    first.presentationSeconds = 1.2;
    particles.append(first, 9, 8);
    REQUIRE(first.sprites.size() == 8);
    CHECK(first.sprites[0].style.depthTest);
    CHECK_FALSE(first.sprites[0].style.depthWrite);
    RenderScene repeated;
    repeated.presentationSeconds = 1.2;
    particles.append(repeated, 9, 8);
    CHECK(repeated.sprites[0].position == first.sprites[0].position);
    CHECK(repeated.sprites[0].roll == first.sprites[0].roll);
    frame.number = 120;
    frame.simulationSeconds = 3;
    frame.events.clear();
    particles.observe(frame);
    CHECK(particles.size() == 0);
    CHECK_FALSE(particles.emit(1, {}, 3, {}));
    particles.reset();
    CHECK(particles.emit(1, {}, 0, {}));
    frame.number = 0;
    frame.simulationSeconds = 0;
    particles.observe(frame);
    particles.reset();
    CHECK(particles.size() == 0);
}
TEST_CASE("Static glTF geometry and metallic roughness factors load with bounded accessors") {
    const auto root = std::filesystem::path(MRR_TEST_PROFILES) / "assets";
    const auto source = read(root / "pbr-barricade.gltf");
    const auto load = [&](std::string_view name) { return read(root / std::string(name)); };
    const auto mesh = readGltfMesh(source, load);
    CHECK(mesh.mesh.vertices.size() >= 24);
    CHECK(mesh.mesh.indices.size() % 3 == 0);
    CHECK(mesh.material.metallic == .8F);
    CHECK(mesh.material.roughness == .3F);
    CHECK(mesh.material.doubleSided);
    auto invalid = Json::parse(source);
    invalid["accessors"][0]["byteOffset"] = 999999;
    CHECK_THROWS(readGltfMesh(invalid.dump(), load));
    invalid = Json::parse(source);
    invalid["buffers"][0]["uri"] = "https://example.org/mesh.bin";
    CHECK_THROWS(readGltfMesh(invalid.dump(), load));
    invalid = Json::parse(source);
    invalid["materials"][0]["pbrMetallicRoughness"]["roughnessFactor"] = 2;
    CHECK_THROWS(readGltfMesh(invalid.dump(), load));
    invalid = Json::parse(source);
    invalid["extensionsRequired"] = {"Unsupported"};
    CHECK_THROWS(readGltfMesh(invalid.dump(), load));
}
TEST_CASE("Advanced profiles load material maps, lights and strict optional settings") {
    ProfileManager manager(MRR_TEST_PROFILES);
    const auto profile = manager.prepare("arena-modern-hybrid");
    REQUIRE(profile->graphics.enabled);
    CHECK(profile->lights.size() == 3);
    CHECK(profile->assets.at("pbr-normal")->linear);
    CHECK_FALSE(profile->assets.at("environment")->linear);
    CHECK(profile->assets.at("armor")->meshMaterial.has_value());
    CHECK(profile->materials.at("cladding").value.roughness == .45F);
    CHECK(profile->materials.at("cladding").normalTexture == "pbr-normal");
    CHECK(profile->presentation.style.shadow == SpriteShadow::proxy);
}
} // namespace
} // namespace mrr
