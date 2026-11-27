// SPDX-License-Identifier: MIT
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "AresAdapter.hpp"
#include "ConsoleControllers.hpp"
#include "GameProgressWorkspace.hpp"
#include "Ps1ProgressImage.hpp"
#include <ModernRetro3dRenderer/RemasterProject.hpp>
#include <chrono>
#include <doctest/doctest.h>
#include <fstream>
#include <imgui.h>
namespace {
using namespace mrr;
struct Owned {
    std::filesystem::path parent = std::filesystem::canonical(std::filesystem::temp_directory_path());
    std::filesystem::path root =
        parent / ("mrr-owned-progress-workflow-" +
                  std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    Owned() { REQUIRE(std::filesystem::create_directory(root)); }
    ~Owned() {
        std::error_code ec;
        if (root.parent_path() == parent &&
            root.filename().string().starts_with("mrr-owned-progress-workflow-") &&
            !std::filesystem::is_symlink(root, ec))
            std::filesystem::remove_all(root, ec);
    }
};
void ok(EmulatorResult<> r) { REQUIRE(std::holds_alternative<std::monostate>(r)); }
std::array<unsigned, 10> telemetry(AresAdapter &c) {
    std::array<std::byte, 40> raw{};
    ok(c.readMemory("cpu-ram", 0x1000, raw));
    std::array<unsigned, 10> v{};
    for (unsigned i = 0; i < 10; ++i)
        for (unsigned j = 0; j < 4; ++j)
            v[i] |= std::to_integer<unsigned>(raw[i * 4 + j]) << (8 * j);
    return v;
}
struct Frozen {
    std::vector<std::byte> ram, video;
    std::vector<float> audio;
    EmulatorResult<std::uint64_t> frame;
    explicit Frozen(AresAdapter &c) : ram(2 * 1024 * 1024), frame(c.frameNumber()) {
        ok(c.readMemory("cpu-ram", 0, ram));
        auto v = std::get<VideoFrame>(c.videoFrame());
        video.assign(v.rgba8.begin(), v.rgba8.end());
        auto a = std::get<AudioSamples>(c.audioSamples());
        audio.assign(a.interleaved.begin(), a.interleaved.end());
    }
    void check(AresAdapter &c) {
        Frozen after(c);
        CHECK(ram == after.ram);
        CHECK(video == after.video);
        CHECK(audio == after.audio);
        CHECK(frame == after.frame);
    }
};
struct ImGuiScope {
    ImGuiScope() {
        ImGui::CreateContext();
        auto &io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.DisplaySize = {1100, 900};
        io.DeltaTime = 1.F / 60;
        unsigned char *pixels{};
        int w{}, h{};
        io.Fonts->GetTexDataAsRGBA32(&pixels, &w, &h);
        REQUIRE(pixels);
    }
    ~ImGuiScope() { ImGui::DestroyContext(); }
};
} // namespace
TEST_CASE(
    "production game-save workspace queues real card workflows without changing frozen native observations") {
    using namespace mrr;
    Owned owned;
    AresAdapter c;
    ok(c.initialize());
    REQUIRE(c.selectSystem("ps1"));
    c.configureSaveRoot(owned.root / "saves");
    ok(c.loadRom(MRR_PS1_PROGRESS_ROM));
    for (unsigned i = 0; i < 120; ++i) {
        ok(c.stepFrame());
        if (telemetry(c)[0] == 0x4336324d)
            break;
    }
    REQUIRE(telemetry(c)[0] == 0x4336324d);
    for (unsigned press = 0; press < 3; ++press) {
        ok(c.setInput({.primary = true}));
        for (unsigned i = 0; i < 18; ++i)
            ok(c.stepFrame());
        ok(c.setInput({}));
        for (unsigned i = 0; i < 6; ++i)
            ok(c.stepFrame());
    }
    ok(c.pause());
    REQUIRE(telemetry(c)[3] == 3);
    ImGuiScope gui;
    GameProgressWorkspace ui;
    ui.visible = true;
    ui.bind(&c, owned.root / "saves");
    auto execute = [&](GameProgressWorkspace::Request r) {
        Frozen before(c);
        ui.request(std::move(r));
        CHECK(ui.pending());
        ImGui::NewFrame();
        ui.draw();
        ImGui::Render();
        before.check(c);
        ui.update();
        before.check(c);
        CHECK_FALSE(ui.pending());
    };
    ui.update();
    REQUIRE(ui.devices().size() == 2);
    auto d = ui.devices()[0];
    REQUIRE(d.device == "card-1.mcd");
    execute({GameProgressWorkspace::Operation::save});
    CHECK(ui.status().find("Completed native") != std::string::npos);
    const auto saved = project::readFile(d.path, d.bytes);
    execute({GameProgressWorkspace::Operation::backup, d});
    CHECK(ui.status().find("Created private backup") != std::string::npos);
    GameProgressWorkspace::Request r{GameProgressWorkspace::Operation::exportFiles, d};
    r.path = owned.root / "private-export";
    execute(r);
    CHECK(project::readFile(r.path / d.device, d.bytes) == saved);
    r.operation = GameProgressWorkspace::Operation::importFiles;
    r.confirmed = true;
    execute(r);
    CHECK(ui.status().find("unload") != std::string::npos);
    CHECK(project::readFile(d.path, d.bytes) == saved);
    r = {GameProgressWorkspace::Operation::detach};
    r.confirmed = true;
    execute(r);
    CHECK(ui.status().find("detached") != std::string::npos);
    CHECK_FALSE(ui.mounted(d));
    r = {GameProgressWorkspace::Operation::importFiles, d};
    r.confirmed = true;
    r.path = owned.root / "private-export";
    execute(r);
    CHECK(ui.status().find("replaced while unmounted") != std::string::npos);
    r = {GameProgressWorkspace::Operation::attach};
    r.confirmed = true;
    r.profile = "default";
    execute(r);
    CHECK(ui.status().find("connected") != std::string::npos);
    CHECK(ui.mounted(d));
    r.profile = "new-ui-profile";
    r.create = true;
    execute(r);
    CHECK(ui.status().find("connected") != std::string::npos);
    CHECK(project::readFile(d.path, d.bytes) == saved);
    r.profile = "../bad";
    execute(r);
    CHECK(ui.status().find("Game Saves:") != std::string::npos);
    CHECK(project::readFile(d.path, d.bytes) == saved);
    CHECK_FALSE(c.stateCapabilities().save);
    CHECK_FALSE(c.stateCapabilities().load);
    auto frame = std::get<VideoFrame>(c.videoFrame());
    CHECK(ps1ProgressImage({reinterpret_cast<const std::uint8_t *>(frame.rgba8.data()), frame.rgba8.size()},
                           frame.width, frame.height, 3));
    ui.bind(nullptr);
    ok(c.unloadGame());
}
