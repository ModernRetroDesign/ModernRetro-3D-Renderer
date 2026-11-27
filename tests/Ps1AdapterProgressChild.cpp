// SPDX-License-Identifier: MIT
#include "AresAdapter.hpp"
#include "Ps1ProgressImage.hpp"
#include <ModernRetro3dRenderer/CartridgeSession.hpp>
#include <array>
#include <fstream>
#include <iostream>
#include <iterator>
#include <nlohmann/json.hpp>
#include <stdexcept>

namespace {
void require(bool value, const char *text) {
    if (!value)
        throw std::runtime_error(text);
}
void ok(mrr::EmulatorResult<> value) {
    require(std::holds_alternative<std::monostate>(value), "Backend lifecycle operation failed");
}
std::string hash(std::span<const std::byte> data) {
    const auto result =
        mrr::cartridgeSha256({reinterpret_cast<const std::uint8_t *>(data.data()), data.size()});
    require(bool(result), "Hash unavailable");
    return *result;
}
std::string fileHash(const std::filesystem::path &path) {
    std::ifstream input(path, std::ios::binary);
    require(bool(input), "Private card unreadable");
    const std::vector<char> bytes{std::istreambuf_iterator<char>(input), {}};
    return hash(std::as_bytes(std::span(bytes)));
}
std::array<std::uint32_t, 10> telemetry(mrr::ICartridgeBackend &core) {
    std::array<std::byte, 40> bytes{};
    std::array<std::uint32_t, 10> result{};
    if (!std::holds_alternative<std::monostate>(core.readMemory("cpu-ram", 0x1000, bytes)))
        return result;
    for (unsigned i = 0; i < result.size(); ++i)
        for (unsigned j = 0; j < 4; ++j)
            result[i] |= std::uint32_t(std::to_integer<unsigned>(bytes[4 * i + j])) << (8 * j);
    return result;
}
} // namespace
int main(int argc, char **argv) {
    try {
        require(argc == 5, "Expected write/read, private root, owned EXE, capture on/off");
        const bool write = std::string_view(argv[1]) == "write", capture = std::string_view(argv[4]) == "on";
        const std::array backends{mrr::CartridgeBackend{
            "ares", "ares", mrr::AresAdapter::version(), mrr::AresAdapter::availableSystems(),
            mrr::CartridgeFormat::psxExecutable, []() -> std::unique_ptr<mrr::ICartridgeBackend> {
                return std::make_unique<mrr::AresAdapter>();
            }}};
        mrr::CartridgeSession session(backends);
        const auto loaded =
            session.load(argv[3], "ares", "ps1", {}, argv[2], mrr::PeripheralConfiguration{3, 3});
        require(std::holds_alternative<std::monostate>(loaded), session.loadDiagnostic().c_str());
        auto &core = *session.active();
        require(core.graphicsCapture(capture), "Capture rejected");
        require(core.controllerMask() == 3 && core.progressDevices().size() == 2,
                "Native ports/cards not configured");
        for (const auto &device : core.progressDevices())
            require(device.initialized && std::filesystem::file_size(device.path) == 128 * 1024,
                    "Normal blank card was not committed before gameplay");
        const auto devices = core.progressDevices();
        const std::array initialCardHashes{fileHash(devices[0].path), fileHash(devices[1].path)};
        auto *states = dynamic_cast<mrr::IEmulatorSaveState *>(&core);
        require(states && !states->stateCapabilities().save && !states->stateCapabilities().load,
                "New peripheral configuration bypassed production state gate");
        unsigned steps{};
        bool busyObserved{}, independent{};
        const auto step = [&] {
            ok(core.stepFrame());
            ++steps;
            const auto saved = core.flushSaveData();
            if (!std::holds_alternative<std::monostate>(saved)) {
                require(std::get<mrr::EmulatorError>(saved) == mrr::EmulatorError::wrongState &&
                            core.saveDiagnostic().find("transfer") != std::string::npos,
                        "Unexpected progress failure");
                busyObserved = true;
            }
        };
        for (unsigned i = 0; i < 120 && telemetry(core)[0] != 0x4336324d; ++i)
            step();
        auto data = telemetry(core);
        require(data[0] == 0x4336324d && data[3] == (write ? 0U : 3U) && data[4] == (write ? 0U : 3U),
                "Original program failed to load progress");
        if (write)
            for (unsigned press = 0; press < 3; ++press) {
                ok(core.setPortInput(0, {.primary = true}));
                ok(core.setPortInput(1, {.faceX = true}));
                for (unsigned i = 0; i < 18; ++i) {
                    step();
                    data = telemetry(core);
                    independent |= data[7] == (1U << 14) && data[8] == (1U << 15);
                }
                ok(core.setPortInput(0, {}));
                ok(core.setPortInput(1, {}));
                for (unsigned i = 0; i < 6; ++i)
                    step();
            }
        for (unsigned i = 0; i < 12; ++i)
            step();
        data = telemetry(core);
        require(data[3] == 3 && data[6] == 0 && data[7] == 0 && data[8] == 0,
                "Native progress/independent release failed");
        require(!write || (data[5] == 3 && independent && busyObserved),
                "Writes, port routing or active-transfer refusal not observed");
        const auto rendered = std::get<mrr::VideoFrame>(core.videoFrame());
        require(ps1ProgressImage(
                    {reinterpret_cast<const std::uint8_t *>(rendered.rgba8.data()), rendered.rgba8.size()},
                    rendered.width, rendered.height, 3),
                "Original counter bits are not usable in native presentation");
        const auto frame = core.frameNumber();
        std::vector<std::byte> ram(2 * 1024 * 1024);
        ok(core.readMemory("cpu-ram", 0, ram));
        const auto beforeRam = hash(ram),
                   beforeVideo = hash(std::get<mrr::VideoFrame>(core.videoFrame()).rgba8),
                   beforeAudio =
                       hash(std::as_bytes(std::get<mrr::AudioSamples>(core.audioSamples()).interleaved));
        ok(core.flushSaveData());
        require(data[9] < 2, "Invalid original card-port telemetry");
        for (unsigned i = 0; i < 2; ++i)
            require((fileHash(devices[i].path) != initialCardHashes[i]) == (write && i == data[9]),
                    "Unselected card changed or selected card was not persisted");
        ok(core.readMemory("cpu-ram", 0, ram));
        require(core.frameNumber() == frame && hash(ram) == beforeRam &&
                    hash(std::get<mrr::VideoFrame>(core.videoFrame()).rgba8) == beforeVideo &&
                    hash(std::as_bytes(std::get<mrr::AudioSamples>(core.audioSamples()).interleaved)) ==
                        beforeAudio,
                "Checkpoint changed native observations");
        nlohmann::json report{
            {"mode", argv[1]},
            {"sha256", core.cartridge()->sha256},
            {"capture", capture},
            {"steps", steps},
            {"currentProgress", data[3]},
            {"loadedAtBoot", data[4]},
            {"completedGameSaves", data[5]},
            {"testedCardPort", data[9] + 1},
            {"unselectedCardUnchanged", true},
            {"gameErrors", data[6]},
            {"independentNativeDigitalPorts", independent},
            {"nativeCardBusyObserved", busyObserved},
            {"nativeVideoSha256", beforeVideo},
            {"nativeCounterPixelsVerified", true},
            {"checkpointFrozenObservation", true},
            {"nativeStateCalls", 0},
            {"normalBlankCardsBeforeGameplay", true},
            {"scope", "Production CartridgeSession/AresAdapter, original EXE, two private raw cards, normal "
                      "per-port inputs. Full published CPU RAM/native RGBA/PCM/frame around final flush. "
                      "Desktop UI, SDL and physical devices are separate."}};
        ok(core.unloadGame());
        std::cout << report.dump() << '\n';
        return 0;
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
