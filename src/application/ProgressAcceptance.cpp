// SPDX-License-Identifier: MIT
#include "ProgressAcceptance.hpp"
#include <ModernRetro3dRenderer/RemasterProject.hpp>
#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <iostream>
namespace mrr {
namespace {
void need(bool b, std::string_view text) {
    if (!b)
        throw std::runtime_error("Application progress acceptance: " + std::string(text));
}
std::string hash(std::span<const std::byte> bytes) {
    const auto h = cartridgeSha256({reinterpret_cast<const std::uint8_t *>(bytes.data()), bytes.size()});
    need(bool(h), "hash");
    return *h;
}
bool counterPixels(const VideoFrame &v) {
    if (v.width != 320 || v.height != 240 || v.rgba8.size() != 320 * 240 * 4)
        return false;
    for (unsigned bit = 0; bit < 8; ++bit) {
        const auto at = (80 * v.width + 28 + 36 * bit) * 4;
        const auto sum = std::to_integer<unsigned>(v.rgba8[at]) + std::to_integer<unsigned>(v.rgba8[at + 1]) +
                         std::to_integer<unsigned>(v.rgba8[at + 2]);
        if ((sum > 500) != bool(3 & (1U << bit)))
            return false;
    }
    return true;
}
} // namespace
int progressApplicationAcceptance(ICartridgeBackend &core, GameProgressWorkspace &workspace,
                                  IRenderer &renderer, const std::filesystem::path &report,
                                  std::string_view mode, const std::function<void(InputState)> &tick,
                                  const std::function<const RenderScene &()> &scene,
                                  const std::function<void()> &overlay) {
    need(mode == "write" || mode == "read", "mode");
    need(core.cartridge() && core.saveFilesActive(), "persistent game not loaded");
    const bool gb = core.systemInformation().systemId == "gameboy" ||
                    core.systemInformation().systemId == "gameboy-color";
    need(gb || core.systemInformation().systemId == "ps1", "owned GB/PS1 scenario only");
    const std::string region = gb ? "wram" : "cpu-ram";
    std::array<std::uint32_t, 10> telemetry{};
    auto observe = [&] {
        std::array<std::byte, 40> bytes{};
        need(core.readMemory(region, gb ? 0 : 0x1000, bytes) == EmulatorResult<>{}, "telemetry read");
        telemetry = {};
        for (unsigned i = 0; i < (gb ? 9U : 10U); ++i)
            for (unsigned j = 0; j < (gb ? 1U : 4U); ++j)
                telemetry[i] |= std::to_integer<std::uint32_t>(bytes[(gb ? i : 4 * i) + j]) << (8 * j);
    };
    unsigned steps{}, rendered{};
    auto render = [&](bool ui, RgbaImage *capture = nullptr) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
        };
        if (renderer.render(scene(), ui ? overlay : IRenderer::Overlay{}, capture))
            ++rendered;
    };
    auto step = [&](InputState input) {
        tick(input);
        ++steps;
        if (steps % 16 == 0)
            render(false);
        observe();
    };
    for (unsigned i = 0; i < (gb ? 650U : 120U); ++i) {
        step({});
        if (gb ? (telemetry[0] == 'M' && telemetry[3] == 'G' && telemetry[4] == 1)
               : (telemetry[0] == 0x4336324d && telemetry[1] == 1))
            break;
    }
    need(gb ? (telemetry[0] == 'M' && telemetry[1] == '2' && telemetry[2] == '6' && telemetry[3] == 'G')
            : (telemetry[0] == 0x4336324d),
         "original game boot");
    const unsigned expected = mode == "write" ? 0 : 3;
    need(telemetry[gb ? 5 : 3] == expected && telemetry[gb ? 6 : 4] == expected,
         "original game did not load expected progress");
    if (!gb) {
        if (mode == "write") {
            need(core.pause() == EmulatorResult<>{}, "pause before explicit named-card creation");
            workspace.update();
            GameProgressWorkspace::Request request;
            request.operation = GameProgressWorkspace::Operation::attach;
            request.card = "card-1.mcd";
            request.profile = "desktop-progress";
            request.create = request.confirmed = true;
            workspace.request(request);
            workspace.update();
            need(core.resume() == EmulatorResult<>{}, "resume after native card attachment");
        }
        const auto attached = core.progressDevices();
        need(std::ranges::any_of(
                 attached,
                 [](const auto &d) { return d.device == "card-1.mcd" && d.profile == "desktop-progress"; }),
             "named card selection was not created/restored through production launch preferences");
    }
    if (mode == "write")
        for (unsigned press = 0; press < 3; ++press) {
            for (unsigned i = 0; i < (gb ? 3U : 18U); ++i)
                step({.primary = true});
            for (unsigned i = 0; i < (gb ? 3U : 6U); ++i)
                step({});
        }
    for (unsigned i = 0; i < (gb ? 3U : 12U); ++i)
        step({});
    need(telemetry[gb ? 5 : 3] == 3, "original game counter");
    if (!gb)
        need(telemetry[6] == 0 && (mode == "read" || telemetry[5] == 3), "original native card operations");
    const auto pixels = std::get<VideoFrame>(core.videoFrame());
    need(gb || counterPixels(pixels), "native counter presentation");
    need(core.pause() == EmulatorResult<>{}, "pause");
    workspace.update();
    const auto frame = core.frameNumber();
    std::vector<std::byte> ram(gb ? 8192 : 2 * 1024 * 1024);
    need(core.readMemory(region, 0, ram) == EmulatorResult<>{}, "full published RAM");
    const auto ramHash = hash(ram), videoHash = hash(pixels.rgba8),
               audioHash = hash(std::as_bytes(std::get<AudioSamples>(core.audioSamples()).interleaved));
    workspace.request({GameProgressWorkspace::Operation::save});
    workspace.update();
    need(core.readMemory(region, 0, ram) == EmulatorResult<>{} && hash(ram) == ramHash &&
             hash(std::get<VideoFrame>(core.videoFrame()).rgba8) == videoHash &&
             hash(std::as_bytes(std::get<AudioSamples>(core.audioSamples()).interleaved)) == audioHash &&
             core.frameNumber() == frame,
         "save command changed native observations");
    const auto devices = core.progressDevices();
    need(!devices.empty() && std::ranges::all_of(devices, [](const auto &d) { return d.initialized; }),
         "committed private devices");
    workspace.visible = true;
    RgbaImage original, withUi;
    for (unsigned i = 0; i < 4 && original.rgba.empty(); ++i)
        render(false, &original);
    for (unsigned i = 0; i < 4 && withUi.rgba.empty(); ++i)
        render(true, &withUi);
    need(rendered && original.width && original.height && withUi.width && withUi.height,
         "application Vulkan capture");
    project::Json result = {
        {"format", "mrr-m26-application-progress"},
        {"version", 1},
        {"mode", mode},
        {"system", std::string(core.systemInformation().systemId)},
        {"sha256", core.cartridge()->sha256},
        {"steps", steps},
        {"loadedAtBoot", expected},
        {"currentProgress", 3},
        {"nativeVideoSha256", videoHash},
        {"renderedFrames", rendered},
        {"vulkanReadback", true},
        {"gameSavesWindowRendered", true},
        {"productionSaveCommand", true},
        {"checkpointFrozenObservation", true},
        {"nativeStateCalls", 0},
        {"nativeCounterPixelsVerified", !gb},
        {"scope", "Full application process; production session, original owned GB/PS1 game and queued save "
                  "command; published full main RAM/RGBA/PCM/frame frozen around save. Automated UI "
                  "rendering is not a manual widget-interaction claim."}};
    need(!report.empty() && !std::filesystem::exists(report), "report must be a new private file");
    std::filesystem::create_directories(report.parent_path());
    project::atomicJson(report.parent_path(), report.filename().generic_string(), result);
    std::cout << result.dump() << '\n';
    need(core.unloadGame() == EmulatorResult<>{}, "normal shutdown persistence");
    return 0;
}
} // namespace mrr
