// SPDX-License-Identifier: MIT
#include "AresAdapter.hpp"
#include <ModernRetro3dRenderer/CartridgeSession.hpp>
#include <array>
#include <fstream>
#include <iostream>
#include <map>
#include <nlohmann/json.hpp>
namespace {
void need(bool b, const char *s) {
    if (!b)
        throw std::runtime_error(s);
}
void ok(mrr::EmulatorResult<> r) {
    if (auto *e = std::get_if<mrr::EmulatorError>(&r))
        throw std::runtime_error(std::string(mrr::emulatorErrorName(*e)));
}
std::string hash(std::span<const std::byte> b) {
    const auto h = mrr::cartridgeSha256({reinterpret_cast<const std::uint8_t *>(b.data()), b.size()});
    need(bool(h), "Hash");
    return *h;
}
} // namespace
int main(int argc, char **argv) {
    try {
        need(argc == 6 || argc == 7, "Expected write/read, private root, owned cartridge, system, "
                                     "observation on/off and optional private firmware config");
        const bool write = std::string_view(argv[1]) == "write";
        mrr::AresAdapter core;
        need(write || std::string_view(argv[1]) == "read", "mode");
        need(core.selectSystem(argv[4]), "system");
        if (std::string_view(argv[4]) == "snes") {
            need(argc == 7, "Normal SNES loading requires the existing private IPL configuration");
            std::ifstream file(argv[6]);
            nlohmann::json config;
            file >> config;
            need(core.configureFirmware(std::filesystem::path(config.at("snesRoot").get<std::string>())),
                 "Private normal SNES firmware configuration");
        }
        core.configureSaveRoot(argv[2]);
        ok(core.initialize());
        const auto loaded = core.loadRom(argv[3]);
        if (loaded != mrr::EmulatorResult<>{})
            throw std::runtime_error(core.loadDiagnostic());
        need(core.graphicsCapture(std::string_view(argv[5]) == "on"), "Observation configuration");
        need(core.saveFilesActive(), "Private save integration unavailable");
        const unsigned offset = std::string_view(argv[4]) == "nes-ntsc" ? 0x300 : 0x100;
        std::array<std::byte, 8> data{};
        unsigned steps{}, unpublishedWarmup{};
        bool booted = false;
        auto observe = [&] {
            const auto result = core.readMemory("cpu-ram", offset, data);
            if (!booted && result == mrr::EmulatorResult<>{mrr::EmulatorError::wrongState}) {
                ++unpublishedWarmup;
                return;
            }
            ok(result);
        };
        auto step = [&](mrr::InputState input = {}) {
            ok(core.setInput(input));
            ok(core.stepFrame());
            ++steps;
            observe();
        };
        for (unsigned i = 0; i < 180; ++i) {
            step();
            if (data[0] == std::byte{'M'} && data[1] == std::byte{'2'} && data[2] == std::byte{'6'} &&
                data[3] == std::byte{'P'} && data[4] == std::byte{1})
                break;
        }
        need(data[0] == std::byte{'M'} && data[3] == std::byte{'P'}, "Original cartridge did not boot");
        booted = true;
        need(data[5] == std::byte(write ? 0 : 3) && data[6] == std::byte(write ? 0 : 3),
             "Original cartridge failed to load expected progress");
        if (write)
            for (unsigned n = 0; n < 3; ++n) {
                for (unsigned i = 0; i < 12; ++i)
                    step({.primary = true});
                for (unsigned i = 0; i < 12; ++i)
                    step();
            }
        for (unsigned i = 0; i < 48; ++i)
            step();
        if (data[6] != std::byte{3} || (write && data[7] != std::byte{3}))
            std::cerr << "telemetry after " << steps
                      << " steps: loaded=" << std::to_integer<unsigned>(data[5])
                      << " current=" << std::to_integer<unsigned>(data[6])
                      << " saves=" << std::to_integer<unsigned>(data[7]) << '\n';
        need(data[6] == std::byte{3} && (!write || data[7] == std::byte{3}),
             "Game did not complete three original save operations");
        const auto video = std::get<mrr::VideoFrame>(core.videoFrame());
        need(video.width && video.height, "Native video unavailable");
        const auto at = (std::size_t(video.height / 2) * video.width + video.width / 2) * 4;
        const auto light = std::to_integer<unsigned>(video.rgba8[at]) +
                           std::to_integer<unsigned>(video.rgba8[at + 1]) +
                           std::to_integer<unsigned>(video.rgba8[at + 2]);
        need(light > 500, "Original progress-three white native presentation unavailable");
        nlohmann::json colorCounts = nlohmann::json::object();
        std::map<std::uint32_t, std::size_t> colors;
        for (std::size_t i = 0; i + 3 < video.rgba8.size(); i += 4) {
            std::uint32_t color{};
            for (unsigned c = 0; c < 4; ++c)
                color |= std::to_integer<std::uint32_t>(video.rgba8[i + c]) << (8 * c);
            ++colors[color];
        }
        for (const auto &[color, count] : colors)
            if (colorCounts.size() < 32)
                colorCounts[std::to_string(color)] = count;
        const auto beforeVideo = hash(video.rgba8),
                   beforeAudio =
                       hash(std::as_bytes(std::get<mrr::AudioSamples>(core.audioSamples()).interleaved));
        const auto frame = core.frameNumber();
        std::vector<std::byte> ram;
        for (const auto &r : std::get<std::span<const mrr::MemoryRegion>>(core.memoryRegions()))
            if (r.id == "cpu-ram")
                ram.resize(r.size);
        need(!ram.empty(), "Published main RAM unavailable");
        ok(core.readMemory("cpu-ram", 0, ram));
        const auto beforeRam = hash(ram);
        ok(core.flushSaveData());
        ok(core.readMemory("cpu-ram", 0, ram));
        need(hash(ram) == beforeRam && core.frameNumber() == frame &&
                 hash(std::get<mrr::VideoFrame>(core.videoFrame()).rgba8) == beforeVideo &&
                 hash(std::as_bytes(std::get<mrr::AudioSamples>(core.audioSamples()).interleaved)) ==
                     beforeAudio,
             "Checkpoint changed published observations");
        const auto devices = core.progressDevices();
        need(devices.size() == 1 && devices[0].initialized, "Native committed device");
        nlohmann::json report = {{"format", "mrr-m26-cartridge-progress"},
                                 {"mode", argv[1]},
                                 {"system", argv[4]},
                                 {"sha256", core.cartridge()->sha256},
                                 {"device", devices[0].device},
                                 {"deviceBytes", devices[0].bytes},
                                 {"steps", steps},
                                 {"unpublishedWarmup", unpublishedWarmup},
                                 {"loadedAtBoot", write ? 0 : 3},
                                 {"currentProgress", 3},
                                 {"gameSaves", std::to_integer<unsigned>(data[7])},
                                 {"nativeVideoSha256", beforeVideo},
                                 {"nativeWidth", video.width},
                                 {"nativeHeight", video.height},
                                 {"nativeColorCounts", colorCounts},
                                 {"nativeProgressColorVerified", true},
                                 {"checkpointFrozenObservation", true},
                                 {"nativeStateCalls", 0},
                                 {"graphicsObservation", argv[5]}};
        ok(core.unloadGame());
        std::cout << report.dump() << '\n';
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
