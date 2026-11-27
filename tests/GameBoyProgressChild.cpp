// SPDX-License-Identifier: MIT
#include "SameBoyAdapter.hpp"
#include <ModernRetro3dRenderer/CartridgeSession.hpp>
#include <array>
#include <iostream>
#include <nlohmann/json.hpp>
#include <stdexcept>

namespace {
void require(bool value, const char *message) {
    if (!value)
        throw std::runtime_error(message);
}
void ok(mrr::EmulatorResult<> value) {
    require(std::holds_alternative<std::monostate>(value), "Native lifecycle operation failed");
}
std::array<std::byte, 9> telemetry(mrr::SameBoyAdapter &core) {
    std::array<std::byte, 9> data{};
    ok(core.readMemory("wram", 0, data));
    return data;
}
std::string hash(std::span<const std::byte> bytes) {
    const auto value =
        mrr::cartridgeSha256({reinterpret_cast<const std::uint8_t *>(bytes.data()), bytes.size()});
    require(bool(value), "Hash unavailable");
    return *value;
}
} // namespace
int main(int argc, char **argv) {
    try {
        require(argc == 6, "Expected write/read, private root, ROM, system, capture-on/off");
        const std::string mode(argv[1]);
        require(mode == "write" || mode == "read", "Unknown mode");
        mrr::SameBoyAdapter core;
        core.configureSaveRoot(argv[2]);
        require(core.selectSystem(argv[4]), "System rejected");
        ok(core.initialize());
        ok(core.loadRom(argv[3]));
        const bool capture = std::string_view(argv[5]) == "on";
        require(core.graphicsCapture(capture), "Capture configuration rejected");
        require(core.saveFilesActive(), "Private persistence unavailable");
        std::array<std::byte, 9> data{};
        for (unsigned i = 0; i < 650; ++i) {
            ok(core.stepFrame());
            data = telemetry(core);
            if (data[0] == std::byte{'M'} && data[1] == std::byte{'2'} && data[2] == std::byte{'6'} &&
                data[3] == std::byte{'G'} && data[4] == std::byte{1})
                break;
        }
        require(data[0] == std::byte{'M'} && data[3] == std::byte{'G'}, "Original game did not initialize");
        const unsigned expected = mode == "write" ? 0 : 3;
        require(data[5] == std::byte(expected) && data[6] == std::byte(expected),
                "Game failed to load expected progress at boot");
        if (mode == "write")
            for (unsigned press = 0; press < 3; ++press) {
                ok(core.setInput({.primary = true}));
                for (unsigned i = 0; i < 3; ++i)
                    ok(core.stepFrame());
                ok(core.setInput({}));
                for (unsigned i = 0; i < 3; ++i)
                    ok(core.stepFrame());
            }
        for (unsigned i = 0; i < 3; ++i)
            ok(core.stepFrame());
        data = telemetry(core);
        require(data[5] == std::byte{3}, "Original game did not save three A-button changes");
        std::vector<std::byte> ram(8192);
        ok(core.readMemory("wram", 0, ram));
        const auto video = std::get<mrr::VideoFrame>(core.videoFrame());
        const auto audio = std::get<mrr::AudioSamples>(core.audioSamples());
        const auto beforeRam = hash(ram), beforeVideo = hash(video.rgba8),
                   beforeAudio = hash(std::as_bytes(audio.interleaved));
        const auto frame = core.frameNumber();
        ok(core.flushSaveData());
        ok(core.readMemory("wram", 0, ram));
        require(hash(ram) == beforeRam &&
                    hash(std::get<mrr::VideoFrame>(core.videoFrame()).rgba8) == beforeVideo &&
                    hash(std::as_bytes(std::get<mrr::AudioSamples>(core.audioSamples()).interleaved)) ==
                        beforeAudio &&
                    core.frameNumber() == frame,
                "Private checkpoint changed observed native RAM/video/audio/frame");
        const auto devices = core.progressDevices();
        require(devices.size() == 1 && devices[0].initialized, "Committed device metadata unavailable");
        nlohmann::json report{{"mode", mode},
                              {"graphicsCapture", capture},
                              {"system", argv[4]},
                              {"sha256", core.cartridge()->sha256},
                              {"backendVersion", core.version()},
                              {"frame", std::get<std::uint64_t>(frame)},
                              {"loadedAtBoot", expected},
                              {"currentProgress", 3},
                              {"nativeVideoSha256", beforeVideo},
                              {"deviceBytes", devices[0].bytes},
                              {"gameGeneratedWrites", mode == "write"},
                              {"checkpointFrozenObservation", true},
                              {"observationScope", "8192-byte published WRAM, native RGBA, published PCM and "
                                                   "frame around one checkpoint in this process"},
                              {"nativeStateCalls", 0}};
        ok(core.unloadGame());
        core.shutdown();
        std::cout << report.dump() << '\n';
        return 0;
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
