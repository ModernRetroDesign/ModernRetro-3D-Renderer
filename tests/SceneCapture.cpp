// SPDX-License-Identifier: MIT
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <ModernRetro3dRenderer/ImageIO.hpp>
#include <ModernRetro3dRenderer/OfflineScene.hpp>
#include <ModernRetro3dRenderer/RemasterPackage.hpp>
#include <ModernRetro3dRenderer/SceneCapture.hpp>
#include <ModernRetro3dRenderer/DisplayJson.hpp>
#include <chrono>
#include <doctest/doctest.h>
#include <fstream>
#include <limits>
#include <thread>
using namespace mrr;
namespace {
std::filesystem::path directory() {
    static std::atomic_uint sequence{};
    auto p =
        std::filesystem::current_path() / "out" /
        ("m27-capture-unit-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) +
         "-" + std::to_string(++sequence));
    std::filesystem::create_directories(p);
    return p;
}
scene_capture::Origin origin() {
    scene_capture::Origin o;
    o.system = "owned-renderer";
    o.backend = "renderer-fixture";
    o.backendVersion = "1";
    o.backendRevision = "original-fixture-source-1";
    o.gameSha256 = project::sha256("original owned renderer capture fixture");
    o.observationFrame = 42;
    o.videoFrame = 41;
    o.videoBoundary = 1;
    o.provenance = "Original authored unit fixture, not native emulator execution";
    return o;
}
struct Renderer final : IRenderer {
    unsigned next = 1;
    std::map<TextureId, std::shared_ptr<const scene_capture::Texture>> textures;
    std::map<MeshId, std::shared_ptr<const MeshData>> meshes;
    void resize() noexcept override {}
    bool render(const RenderScene &, const Overlay &, RgbaImage *) override { return true; }
    TextureId uploadSpriteTexture(const RgbaImage &i) override {
        auto id = next++;
        textures[id] = std::make_shared<const scene_capture::Texture>(scene_capture::Texture{i, false});
        return id;
    }
    TextureId uploadDataTexture(const RgbaImage &i) override {
        auto id = next++;
        textures[id] = std::make_shared<const scene_capture::Texture>(scene_capture::Texture{i, true});
        return id;
    }
    void releaseSpriteTexture(TextureId id) override { textures.erase(id); }
    MeshId uploadMesh(const MeshData &m) override {
        auto id = next++;
        meshes[id] = std::make_shared<const MeshData>(m);
        return id;
    }
    void releaseMesh(MeshId id) override { meshes.erase(id); }
    std::uint64_t atlasPreview(TextureId) const noexcept override { return 0; }
    std::optional<double> gpuFrameMilliseconds() const noexcept override { return {}; }
    std::string_view deviceName() const noexcept override { return "Unit data renderer; no GPU/emulator"; }
    bool validationEnabled() const noexcept override { return false; }
    scene_capture::Reader reader() {
        return {[this](auto id) {
                    auto it = textures.find(id);
                    return it == textures.end() ? nullptr : it->second;
                },
                [this](auto id) {
                    auto it = meshes.find(id);
                    return it == meshes.end() ? nullptr : it->second;
                }};
    }
};
struct Fixture {
    Renderer renderer;
    RenderScene scene;
    std::string clip = "original-walk";
    Fixture() {
        RgbaImage image{2, 2, {255, 0, 0, 255, 0, 255, 0, 128, 0, 0, 255, 0, 255, 255, 255, 255}};
        auto texture = renderer.uploadSpriteTexture(image);
        auto linear = renderer.uploadDataTexture(image);
        MeshData mesh;
        mesh.vertices = {{{-1, 0, 0}, {0, 0, 1}, {0, 0}, {1, 0, 0}},
                         {{1, 0, 0}, {0, 0, 1}, {1, 0}, {0, 1, 0}},
                         {{0, 2, 0}, {0, 0, 1}, {.5F, 1}, {0, 0, 1}}};
        mesh.indices = {0, 1, 2};
        for (auto &v : mesh.vertices) {
            v.weights = {1, 0, 0, 0};
        }
        MeshInstance m{Primitive::box, {}, Material{{1, 1, 1}}};
        m.mesh = renderer.uploadMesh(mesh);
        m.material.texture = texture;
        m.material.normalTexture = linear;
        m.source = 7;
        m.artAsset = "owned-original-triangle";
        m.skin = std::make_shared<const std::vector<Matrix>>(
            std::vector<Matrix>{{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}});
        scene.meshes.push_back(m);
        SpriteInstance sprite;
        sprite.texture = texture;
        sprite.source = 9;
        sprite.clip = clip;
        sprite.position = {1, 1, 0};
        sprite.layer = 3;
        sprite.logicalSize = {2, 3};
        sprite.sourceSize = {2, 2};
        scene.sprites.push_back(sprite);
        scene.backgrounds.push_back(sprite);
        scene.camera.eye = {0, 1, 6};
        scene.camera.target = {0, 1, 0};
        scene.pixels = {320, 240, false, true, true};
        scene.originalFrame = SourceView{texture, 2, 2};
        scene.atmosphere.enabled = true;
        scene.atmosphere.sky = true;
        scene.atmosphere.clouds = .3F;
        scene.atmosphere.seconds = 2;
        scene.lights.push_back({});
        scene.presentationSeconds = 2;
        auto ui = std::make_shared<UIPresentation>();
        ui->sourceFrame = 40;
        auto profile = std::make_shared<UIProfile>();
        UIBinding binding;
        binding.id = "owned-panel";
        binding.source = "owned-panel";
        binding.required = false;
        profile->bindings.push_back(binding);
        ui->profile = profile;
        auto state = std::make_shared<UIFrameState>();
        state->sourceFrame = 40;
        state->width = 320;
        state->height = 240;
        ui->state = state;
        auto resources = std::make_shared<UIResources>();
        auto atlas = std::make_shared<SpriteAtlas>();
        atlas->width = atlas->height = 2;
        atlas->frames = {{0, 0, 2, 2}};
        atlas->texture = "C:/private-input/original-font.png";
        resources->textures["owned-panel"] = {texture, 2, 2, atlas};
        ui->resources = resources;
        scene.ui = ui;
    }
    scene_capture::Snapshot snapshot() { return scene_capture::take(scene, origin(), renderer.reader()); }
};
std::string bytes(const std::filesystem::path &p) { return project::readFile(p, 64 * 1024 * 1024); }
void writeBytes(const std::filesystem::path &p, const std::string &s) {
    std::ofstream f(p, std::ios::binary);
    f.write(s.data(), std::streamsize(s.size()));
}
std::filesystem::path mutate(const std::filesystem::path &root, const std::string &file,
                             const std::function<void(project::Json &)> &change) {
    std::size_t length{};
    for (unsigned i = 0; i < 8; ++i)
        length |= std::size_t(static_cast<unsigned char>(file[8 + i])) << (8 * i);
    auto j = project::Json::parse(file.substr(16, length));
    change(j);
    j["resourceDigest"] = project::sha256(j.at("resources").dump());
    j.erase("manifestDigest");
    j["manifestDigest"] = project::sha256(j.dump());
    auto text = j.dump();
    std::string out = "MRRSCN1\n";
    for (unsigned i = 0; i < 8; ++i)
        out.push_back(char(std::uint64_t(text.size()) >> (8 * i)));
    out += text;
    out += file.substr(16 + length);
    static unsigned id{};
    auto path = root / ("malformed-" + std::to_string(++id) + ".mrrscene");
    writeBytes(path, out);
    return path;
}
} // namespace
TEST_CASE("Photo camera moves preserve source values and orthographic zoom changes real projection") {
    CameraState c;c.eye={0,0,3};c.target={};const auto original=c;
    const auto pan=scene_capture::photoCamera(c,scene_capture::PhotoMove::panUp);
    CHECK(dot(pan.eye-pan.target,pan.eye-pan.target)==doctest::Approx(9));CHECK(pan.target!=c.target);
    const auto orbit=scene_capture::photoCamera(c,scene_capture::PhotoMove::orbitLeft);
    CHECK(dot(orbit.eye-orbit.target,orbit.eye-orbit.target)==doctest::Approx(9));CHECK(orbit.target==c.target);
    const auto rolled=scene_capture::photoCamera(c,scene_capture::PhotoMove::rollRight);CHECK(rolled.up!=c.up);
    CHECK(dot(cameraBasis(rolled).up,cameraBasis(rolled).forward)==doctest::Approx(0));
    CHECK(scene_capture::photoCamera(c,scene_capture::PhotoMove::zoomIn).eye.z==doctest::Approx(2.4));
    CHECK(c.eye==original.eye);CHECK(c.up==original.up);
    c.projection=Projection::orthographic;c.orthoHeight=8;
    const auto before=projectToNdc(clipFromWorld(c,1),{1,0,0});
    const auto zoom=scene_capture::photoCamera(c,scene_capture::PhotoMove::zoomIn);
    const auto after=projectToNdc(clipFromWorld(zoom,1),{1,0,0});
    REQUIRE(before);REQUIRE(after);CHECK(after->x>before->x);CHECK(zoom.eye==c.eye);
}
TEST_CASE("photo viewpoints bind capture project and profile identity and use existing history") {
    Fixture f;const auto root=directory();const auto file=root/"photo.mrrscene";
    f.scene.display=displayPreset(CrtPreset::consumer);
    f.scene.meshes[0].visible=false;
    scene_capture::write(file,f.snapshot());const auto immutable=bytes(file);
    auto w=scene_capture::Workspace::create(root/"photo-project",file);
    CHECK(w->base()->scene.display==f.scene.display);
    CHECK_FALSE(w->base()->scene.meshes[0].visible);
    const auto initial=w->state().at("scene");w->saveBookmark("Original light and camera");
    REQUIRE(w->state().at("bookmarks").size()==1);
    const auto bookmark=w->state().at("bookmarks").at(0);
    CHECK(bookmark.at("capture")==w->base()->origin.id);
    CHECK(bookmark.at("project")==w->session().document().id);
    CHECK(bookmark.at("presentation").at("camera")==initial.at("camera"));
    w->edit("Photo camera and grade",[](auto &s){s["scene"]["camera"]["eye"]["x"]=3.0;s["scene"]["graphics"]["exposure"]=1.8;s["scene"]["display"]["scanlines"]=.8;});
    const auto adjusted=w->state().at("scene");w->restoreBookmark(0);
    CHECK(w->state().at("scene")==initial);w->session().undo();CHECK(w->state().at("scene")==adjusted);
    w->session().redo();CHECK(w->state().at("scene")==initial);
    w->exportBookmark(0,root/"viewpoint.json");CHECK_THROWS(w->exportBookmark(0,root/"viewpoint.json"));
    const auto exported=nlohmann::json::parse(bytes(root/"viewpoint.json"));CHECK(exported==bookmark);
    w->edit("Untrusted mismatched viewpoint",[](auto &s){s["bookmarks"][0]["capture"]="unrelated";});
    const auto valid=w->state();CHECK_THROWS(w->restoreBookmark(0));CHECK(w->state()==valid);
    w->session().undo();w->deleteBookmark(0);CHECK(w->state().at("bookmarks").empty());
    w->session().undo();CHECK(w->state().at("bookmarks").size()==1);
    w->session().save();w->session().close(project::Close::save);w.reset();
    w=scene_capture::Workspace::open(root/"photo-project");w->restoreBookmark(0);
    CHECK(w->state().at("scene")==initial);CHECK(bytes(file)==immutable);
    w->session().close(project::Close::save);
}
TEST_CASE("immutable static scene owns strings poses UI and resource closure") {
    Fixture f;
    auto p = f.snapshot();
    f.clip = "changed original string after snapshot";
    f.scene.meshes[0].transform.position.x = 100;
    f.scene.sprites.clear();
    CHECK(p->scene.sprites[0].clip == "original-walk");
    CHECK(p->scene.meshes[0].transform.position.x == 0);
    CHECK(p->scene.ui->resources->textures.at("owned-panel").atlas->texture.empty());
    CHECK(p->textures.size() == 2);
    CHECK(p->meshes.size() == 1);
    CHECK(p->objects.size() == 3);
    CHECK(p->origin.observationEvidence["uiSourceFrame"] == 40);
    CHECK_FALSE(p->origin.worldComplete);
    auto path = directory() / "scene.mrrscene";
    scene_capture::write(path, p);
    auto loaded = scene_capture::read(path);
    CHECK(loaded->scene.meshes[0].skin->size() == 1);
    CHECK(loaded->scene.sprites[0].clip == "original-walk");
    CHECK(loaded->scene.atmosphere.clouds == doctest::Approx(.3));
    CHECK(loaded->textures.at(1)->image.rgba == p->textures.at(1)->image.rgba);
    CHECK(loaded->textures.at(2)->linearData);
    CHECK(loaded->meshes.at(1)->indices == std::vector<std::uint16_t>{0, 1, 2});
    CHECK(loaded->meshes.at(1)->vertices[2].position.y == 2);
    CHECK(bytes(path).find("C:/private-input") == std::string::npos);
    CHECK_FALSE(loaded->distributable);
    Renderer offline;
    {
        scene_capture::Loaded resources(offline, loaded);
        CHECK(offline.textures.size() == 2);
        CHECK(offline.meshes.size() == 1);
        CHECK(resources.scene().meshes[0].mesh != 0);
        CHECK(resources.scene().ui->resources->textures.at("owned-panel").texture ==
              resources.scene().sprites[0].texture);
    }
    CHECK(offline.textures.empty());
    CHECK(offline.meshes.empty());
    CHECK_THROWS(scene_capture::write(path, p));
}
TEST_CASE("untrusted lengths hashes versions offsets executables and missing dependencies fail safely") {
    Fixture f;
    const auto root = directory();
    const auto good = root / "good.mrrscene";
    scene_capture::write(good, f.snapshot());
    const auto original = bytes(good);
    for (const auto &change : std::vector<std::function<void(project::Json &)>>{
             [](auto &j) { j["version"] = 2; },
             [](auto &j) { j["rendererFeature"] = "incompatible-renderer"; },
             [](auto &j) { j["resources"][0]["offset"] = std::numeric_limits<std::uint64_t>::max(); },
             [](auto &j) { j["resources"][0]["bytes"] = -1; },
             [](auto &j) { j["resources"][0]["width"] = 999999999; },
             [](auto &j) { j["resources"][0]["kind"] = "executable"; },
             [](auto &j) { j["scene"]["nativeState"] = "forbidden"; },
             [](auto &j) { j["origin"]["observationFrame"] = -1; },
             [](auto &j) { j["completeness"]["nativeMachineState"] = true; },
             [](auto &j) { j["scene"]["meshes"][0]["mesh"] = 9999; }}) {
        auto bad = mutate(root, original, change);
        CHECK_THROWS(scene_capture::read(bad));
    }
    auto corrupted = original;
    corrupted.back() ^= 1;
    writeBytes(root / "corrupt.mrrscene", corrupted);
    CHECK_THROWS(scene_capture::read(root / "corrupt.mrrscene"));
    writeBytes(root / "truncated.mrrscene", original.substr(0, original.size() - 1));
    CHECK_THROWS(scene_capture::read(root / "truncated.mrrscene"));
    scene_capture::Limits small;
    small.totalBytes = 1024;
    small.resourceBytes = 1024;
    CHECK_THROWS(scene_capture::read(good, small));
    CHECK(bytes(good) == original);
}
TEST_CASE("incomplete source resources are reported without placeholders or activation") {
    Fixture f;
    auto reader = f.renderer.reader();
    reader.mesh = {};
    auto p = scene_capture::take(f.scene, origin(), reader);
    REQUIRE(p->missing.size() == 1);
    CHECK_FALSE(p->completeResources());
    const auto path = directory() / "partial.mrrscene";
    scene_capture::write(path, p);
    auto opened = scene_capture::read(path);
    CHECK_FALSE(opened->completeResources());
    Renderer offline;
    CHECK_THROWS(scene_capture::Loaded(offline, opened));
    CHECK(offline.textures.empty());
}
TEST_CASE("cancellation concurrency and distinct rights review preserve immutable files") {
    Fixture f;
    auto p = f.snapshot();
    const auto root = directory();
    const auto path = root / "cancelled.mrrscene";
    project::Operation cancelled;
    cancelled.cancelled = [] { return true; };
    CHECK_THROWS(scene_capture::write(path, p, {}, cancelled));
    CHECK_FALSE(std::filesystem::exists(path));
    scene_capture::Writer writer;
    writer.start(root / "async.mrrscene", p);
    CHECK_THROWS(writer.start(root / "second.mrrscene", p));
    while (writer.busy())
        std::this_thread::yield();
    auto result = writer.poll();
    REQUIRE(result);
    CHECK(result->empty());
    CHECK(scene_capture::read(root / "async.mrrscene")->origin.id == p->origin.id);
    CHECK_THROWS(scene_capture::exportReviewed(root / "public.mrrscene", p, {}));
    project::Rights review{"Original fixture author",
                           "MIT",
                           "Authored test fixture source",
                           "Original project notice",
                           {},
                           true,
                           true,
                           true};
    scene_capture::exportReviewed(root / "reviewed.mrrscene", p, review);
    CHECK(scene_capture::read(root / "reviewed.mrrscene")->distributable);
    CHECK_FALSE(p->distributable);
}
TEST_CASE("offline draft reuses project undo autosave recovery private closure and historical comparisons") {
    Fixture f;
    const auto root = directory();
    auto file = root / "base.mrrscene";
    scene_capture::write(file, f.snapshot());
    const auto immutable = bytes(file);
    auto w = scene_capture::Workspace::create(root / "project", file);
    const auto base = scene_capture::presentation(w->base());
    w->edit("Material edit", [](auto &s) { s["scene"]["meshes"][0]["material"]["roughness"] = .8; });
    CHECK(w->draft()->scene.meshes[0].material.roughness == doctest::Approx(.8));
    w->session().undo();
    CHECK(scene_capture::presentation(w->draft()) == base);
    w->session().redo();
    CHECK(w->draft()->scene.meshes[0].material.roughness == doctest::Approx(.8));
    const auto valid = w->state();
    CHECK_THROWS(
        w->edit("Bad resource", [](auto &s) { s["scene"]["meshes"][0]["material"]["texture"] = 9999; }));
    CHECK(w->state() == valid);
    w->review("mesh/0", "replaced", "Original authored test material assigned, not verified in gameplay");
    CHECK_THROWS(w->review("mesh/0", "verified", "A claim cannot create verification"));
    CHECK(w->coverage()["counts"]["verified"] == 0);
    RgbaImage a{2, 2, {255, 0, 0, 255, 0, 255, 0, 128, 0, 0, 255, 0, 255, 255, 255, 255}}, b = a;
    b.rgba[0] = 0;
    w->comparison(a, b, w->state()["scene"]["camera"]);
    auto comparison = w->state()["comparisons"][0];
    w->verifyOffline("mesh/0", 1,
                     "Reviewed original authored material against the saved measured static comparison; no "
                     "gameplay claim");
    CHECK(w->coverage()["counts"]["verified"] == 1);
    w->edit("Later material", [](auto &s) { s["scene"]["meshes"][0]["material"]["roughness"] = .2; });
    CHECK(w->state()["comparisons"][0] == comparison);
    CHECK(comparison["draft"].get<std::string>() != project::sha256(w->state()["scene"].dump()));
    CHECK(w->coverage()["counts"]["verified"] == 0);
    CHECK(w->coverage()["historicalVerificationCount"] == 1);
    CHECK_THROWS(w->verifyOffline("mesh/0", 1, "Historical evidence must not verify the current draft"));
    auto second = f.snapshot();
    auto secondFile = root / "second.mrrscene";
    scene_capture::write(secondFile, second);
    w->addInventory(secondFile);
    CHECK(w->coverage()["denominator"] == 6);
    CHECK_THROWS(w->addInventory(secondFile));
    w->screenshot(root / "screenshot.png", a, "native framebuffer");
    const auto png = encodePng(a);
    CHECK(bytes(root / "screenshot.png") ==
          std::string(reinterpret_cast<const char *>(png.data()), png.size()));
    CHECK_THROWS(w->screenshot(root / "screenshot.png", a, "native framebuffer"));
    w->session().autosave();
    w->session().save();
    auto package = project::packageProjection(w->session().document());
    CHECK(package.project.authoring.empty());
    CHECK(package.project.files.empty());
    CHECK(w->usage()["orphanDeletionAvailable"] == false);
    CHECK_FALSE(w->usage()["references"].empty());
    w->recordUsage();
    CHECK(w->state()["usageReports"].size() == 1);
    w->session().save();
    auto final = w->state();
    w.reset();
    w = scene_capture::Workspace::open(root / "project");
    CHECK(w->state() == final);
    CHECK(w->coverage()["counts"]["replaced"] == 1);
    CHECK(bytes(file) == immutable);
    CHECK(scene_capture::presentation(w->base()) == base);
}
TEST_CASE("replacement resources validate before activation and retain original capture and old revisions") {
    Fixture fixture;
    auto root = directory();
    auto file = root / "original.mrrscene";
    scene_capture::write(file, fixture.snapshot());
    auto workspace = scene_capture::Workspace::create(root / "project", file);
    auto original = workspace->base();
    auto texture = *original->textures.at(1);
    texture.image.rgba[0] ^= 255;
    auto candidate =
        scene_capture::replaceTexture(workspace->draft(), 1, texture, "owned-unit-texture-revision-2");
    const auto previous = workspace->state();
    CHECK_THROWS(workspace->replace(candidate, "owned-unit-texture-revision-2",
                                    [](auto) { throw std::runtime_error("GPU activation refused"); }));
    CHECK(workspace->state() == previous);
    CHECK_FALSE(workspace->usage()["unreferencedCandidates"].empty());
    Renderer gpu;
    std::unique_ptr<scene_capture::Loaded> uploaded;
    workspace->replace(candidate, "owned-unit-texture-revision-2",
                       [&](auto packet) { uploaded = std::make_unique<scene_capture::Loaded>(gpu, packet); });
    CHECK(workspace->draft()->textures.at(1)->image.rgba == texture.image.rgba);
    CHECK(workspace->base()->textures.at(1)->image.rgba != texture.image.rgba);
    REQUIRE(workspace->draft()->scene.originalFrame);
    CHECK(workspace->draft()->textures.at(workspace->draft()->scene.originalFrame->texture)->image.rgba ==
          original->textures.at(original->scene.originalFrame->texture)->image.rgba);
    CHECK_NOTHROW(uploaded->resolve(workspace->draft()));
    workspace->session().undo();
    CHECK(workspace->draft()->textures.at(1)->image.rgba == original->textures.at(1)->image.rgba);
    workspace->session().redo();
    CHECK(workspace->draft()->textures.at(1)->image.rgba == texture.image.rgba);
    workspace->session().autosave();
    const auto unsaved = workspace->state();
    workspace.reset();
    workspace = scene_capture::Workspace::open(root / "project");
    CHECK(workspace->session().recovery().interrupted);
    REQUIRE_FALSE(workspace->session().recovery().candidates.empty());
    workspace->session().recover(workspace->session().recovery().candidates.front());
    CHECK(workspace->state() == unsaved);
    CHECK(workspace->draft()->textures.at(1)->image.rgba == texture.image.rgba);
    CHECK(project::packageProjection(workspace->session().document()).project.files.empty());
    CHECK(scene_capture::read(file)->textures.at(1)->image.rgba == original->textures.at(1)->image.rgba);
}
TEST_CASE(
    "attached captures open inside the existing unified project without replacing other editor drafts") {
    Fixture f;
    auto root = directory();
    auto file = root / "attached.mrrscene";
    auto packet = f.snapshot();
    scene_capture::write(file, packet);
    project::Document document;
    document.id = "existing-user-project";
    document.name = "Existing unified project";
    document.creator = "Original fixture author";
    const auto &o = packet->origin;
    document.target = {o.system,
                       o.backend,
                       o.backendVersion,
                       o.backendRevision,
                       {project::sha256("another qualified content revision"), o.gameSha256}};
    document.authoring["existingEditorDraft"] = "preserve unrelated authored work";
    auto session = project::Session::create(root / "existing-project", document);
    auto stored = session->vault().import(file);
    const std::string key = "private/offline/captures/attached.mrrscene";
    session->edit("Attach private capture", [&](auto &d) {
        d.files[key] = stored;
        d.authoring["offlineCaptures"].push_back({{"file", key}, {"capture", o.id}});
    });
    session->close(project::Close::save);
    session.reset();
    auto workspace = scene_capture::Workspace::open(root / "existing-project");
    CHECK(workspace->session().document().id == "existing-user-project");
    CHECK(workspace->session().document().authoring["existingEditorDraft"] ==
          "preserve unrelated authored work");
    CHECK(workspace->base()->origin.id == o.id);
    CHECK(workspace->session().canUndo());
    workspace->session().close(project::Close::save);
    workspace.reset();
    workspace = scene_capture::Workspace::open(root / "existing-project");
    CHECK_FALSE(workspace->session().recovery().interrupted);
    CHECK(workspace->session().document().files.contains(key));
    CHECK(project::packageProjection(workspace->session().document()).project.files.empty());
}
