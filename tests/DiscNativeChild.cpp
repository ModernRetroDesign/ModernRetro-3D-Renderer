// SPDX-License-Identifier: MIT
#include "AresAdapter.hpp"
#include "Ps1ProgressImage.hpp"
#include "Ps1PresentationTrace.hpp"
#include <ModernRetro3dRenderer/GameLibrary.hpp>
#include <ModernRetro3dRenderer/Performance.hpp>
#include <ModernRetro3dRenderer/RemasterProject.hpp>
#include <array>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <stdexcept>
namespace {
using namespace mrr;
void need(bool v, std::string_view why) {
    if (!v)
        throw std::runtime_error(std::string(why));
}
void ok(EmulatorResult<> r, std::string_view why) { need(std::holds_alternative<std::monostate>(r), why); }
std::array<unsigned, 16> telemetry(AresAdapter &c) {
    std::array<std::byte, 64> b{};
    std::array<unsigned, 16> v{};
    if (!std::holds_alternative<std::monostate>(c.readMemory("cpu-ram", 0x1000, b)))
        return v;
    for (unsigned i = 0; i < 16; ++i)
        for (unsigned j = 0; j < 4; ++j)
            v[i] |= std::to_integer<unsigned>(b[i * 4 + j]) << (j * 8);
    return v;
}
struct Frozen {
    std::vector<std::byte> ram, video;
    std::vector<float> audio;
    EmulatorResult<std::uint64_t> frame;
    explicit Frozen(AresAdapter &c) : ram(2 * 1024 * 1024), frame(c.frameNumber()) {
        ok(c.readMemory("cpu-ram", 0, ram), "RAM unavailable");
        const auto v = std::get<VideoFrame>(c.videoFrame());
        video.assign(v.rgba8.begin(), v.rgba8.end());
        const auto a = std::get<AudioSamples>(c.audioSamples());
        audio.assign(a.interleaved.begin(), a.interleaved.end());
    }
    void check(AresAdapter &c) {
        Frozen after(c);
        need(ram == after.ram && video == after.video && audio == after.audio && frame == after.frame,
             "Tray/validation operation changed frozen published RAM/video/PCM/frame");
    }
};
std::filesystem::path utf8(std::string_view s) {
    return std::filesystem::path(std::u8string(s.begin(), s.end()));
}
} // namespace
int main(int argc, char **argv) {
    try {
        using namespace mrr;
        need(argc == 6 || argc == 7,
             "Expected write/read, owned private root, original-disc directory, private firmware "
             "configuration, capture on/off");
        const bool write = std::string_view(argv[1]) == "write", capture = std::string_view(argv[5]) == "on";
        const bool continuation = std::string_view(argv[1]) == "continue";
        need(write || continuation || std::string_view(argv[1]) == "read", "Unknown original-disc scenario");
        const bool observeOnly = argc == 7 && std::string_view(argv[6]) == "--observe-continuation";
        need(argc == 6 || observeOnly, "Unknown diagnostic option");
        const auto root = std::filesystem::absolute(utf8(argv[2]));
        std::filesystem::create_directories(root);
        project::safeRoot(root);
        const auto input = std::filesystem::absolute(utf8(argv[3]));
        const auto mediaRoot = root / "original-media";
        if (write) {
            need(!std::filesystem::exists(mediaRoot), "Owned media target already exists");
            std::filesystem::create_directory(mediaRoot);
            for (const auto name :
                 {"original-disc-1.cue", "original-disc-1.bin", "original-disc-2.cue", "original-disc-2.bin"})
                std::filesystem::copy_file(input / name, mediaRoot / name,
                                           std::filesystem::copy_options::none);
        }
        const auto firmwareConfig = nlohmann::json::parse(project::readFile(utf8(argv[4]), 16384));
        const auto firmware = utf8(firmwareConfig.at("firmwareRoot").get<std::string>());
        media::GameSet set;
        set.id = "owned-disc-continuation";
        set.label = "Original two-disc progress fixture";
        set.region = "NTSC-U";
        set.current = write || continuation ? 0 : 1;
        for (unsigned i = 1; i <= 2; ++i) {
            const auto path = mediaRoot / ("original-disc-" + std::to_string(i) + ".cue");
            set.discs.push_back(
                {"Original disc " + std::to_string(i), compatibility::inspectCue(path).sha256, "cue", path});
        }
        const auto group = media::identity(set);
        AresAdapter core;
        ok(core.initialize(), "Initialize failed");
        need(core.selectSystem("ps1"), "PS1 unavailable");
        need(core.configureFirmware(firmware), "Private firmware root unavailable");
        core.configureSaveRoot(root / "progress");
        PeripheralConfiguration config;
        config.ps1GameSet = set;
        need(core.configurePeripherals(config), "Game-set configuration rejected");
        PerformanceHistory costs;
        auto measured = [&](std::string_view stage, auto &&action) {
            const auto start = std::chrono::steady_clock::now();
            auto result = action();
            costs.add(
                stage,
                std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
            return result;
        };
        auto loaded =
            measured("native-disc-and-card-load", [&] { return core.loadRom(set.discs[set.current].path); });
        ok(loaded, core.loadDiagnostic());
        need(core.graphicsCapture(capture), "Capture configuration rejected");
        Ps1PresentationTrace trace(core);
        unsigned steps{}, frozen{};
        auto step = [&] {
            ok(core.stepFrame(), "Native frame failed");
            ++steps;
            trace.record();
        };
        for (unsigned i = 0; i < 2400 && telemetry(core)[0] != 0x4436324d; ++i)
            step();
        auto data = telemetry(core);
        need(data[0] == 0x4436324d, "Owned ISO did not reach original program through ordinary BIOS boot");
        need(data[4] == (write ? 0U : 3U) && data[6] == 0,
             "Original BIOS-booted program failed to load its card progress");
        if (write)
            for (unsigned press = 0; press < 3; ++press) {
                ok(core.setInput({.primary = true}), "Input failed");
                for (unsigned i = 0; i < 18; ++i)
                    step();
                ok(core.setInput({}), "Release failed");
                for (unsigned i = 0; i < 6; ++i)
                    step();
            }
        auto readMarker = [&](unsigned expected) {
            const auto before = telemetry(core)[11];
            ok(core.setInput({.start = true}), "CD input failed");
            for (unsigned i = 0; i < 300; ++i) {
                step();
                const auto t = telemetry(core);
                if (t[12] || t[11] > before)
                    break;
            }
            ok(core.setInput({}), "CD release failed");
            for (unsigned i = 0; i < 4; ++i)
                step();
            const auto t = telemetry(core);
            if (t[10] != expected || t[11] <= before || t[12])
                throw std::runtime_error("Original CD read failed: " + nlohmann::json(t).dump());
        };
        readMarker(write || continuation ? 1 : 2);
        trace.record("before-any-tray-change");
        const auto beforeSwapVideo = std::get<VideoFrame>(core.videoFrame());
        const bool usableBeforeSwap =
            ps1ProgressImage({reinterpret_cast<const std::uint8_t *>(beforeSwapVideo.rgba8.data()),
                              beforeSwapVideo.rgba8.size()},
                             beforeSwapVideo.width, beforeSwapVideo.height, 3);
        need(telemetry(core)[3] == 3, "Original game did not save all changes");
        ok(core.pause(), "Pause failed");
        ok(core.flushSaveData(), core.saveDiagnostic());
        const auto devices = core.progressDevices();
        need(devices.size() == 2, "Private cards missing");
        std::array<std::string, 2> cardHashes;
        for (unsigned i = 0; i < 2; ++i) {
            need(devices[i].gameSha256 == group, "Cards are not bound to stable game-set identity");
            cardHashes[i] = project::fileSha256(devices[i].path, 132 * 1024);
        }
        bool swapped = false, negativeVerified = false, shutdownOpen = false;
        if (write || continuation) {
            ok(core.resume(), "Resume failed");
            need(core.ejectDisc() == EmulatorResult<>{EmulatorError::wrongState}, "Unpaused eject accepted");
            ok(core.pause(), "Pause failed");
            const auto beforeLoop = telemetry(core)[2];
            Frozen before(core);
            ok(measured("native-tray-eject", [&] { return core.ejectDisc(); }), core.discDiagnostic());
            trace.record("native-tray-ejected");
            before.check(core);
            ++frozen;
            need(core.discStatus().trayOpen, "Tray did not open");
            need(!std::holds_alternative<std::monostate>(core.insertDisc(16)), "Out-of-set disc accepted");
            before.check(core);
            ++frozen;
            need(!std::holds_alternative<std::monostate>(core.insertDisc(1, [] { return true; })),
                 "Cancelled disc accepted");
            before.check(core);
            ++frozen;
            const auto cue = mediaRoot / "original-disc-2.cue", held = mediaRoot / "original-disc-2-held.cue";
            std::filesystem::rename(cue, held);
            auto missing = core.insertDisc(1);
            std::filesystem::rename(held, cue);
            need(!std::holds_alternative<std::monostate>(missing), "Missing disc accepted");
            before.check(core);
            ++frozen;
            const auto track = mediaRoot / "original-disc-2.bin";
            const auto original = project::readFile(track, 1024 * 1024);
            {
                std::fstream file(track, std::ios::in | std::ios::out | std::ios::binary);
                file.seekp(100);
                file.put(char(original[100] ^ 1));
            }
            auto wrong = core.insertDisc(1);
            {
                std::fstream file(track, std::ios::in | std::ios::out | std::ios::binary);
                file.seekp(100);
                file.put(original[100]);
            }
            need(!std::holds_alternative<std::monostate>(wrong), "Changed original fixture disc accepted");
            before.check(core);
            ++frozen;
            ok(measured("validated-native-insert", [&] { return core.insertDisc(1); }),
               core.discDiagnostic());
            before.check(core);
            ++frozen;
            need(core.cartridge()->sha256 == set.discs[1].sha256 && core.discStatus().gameSet->current == 1,
                 "Inserted identity was not published");
            trace.record("native-disc-two-inserted");
            ok(core.resume(), "Resume failed");
            readMarker(2);
            trace.record("disc-two-content-read");
            need(telemetry(core)[2] > beforeLoop && telemetry(core)[3] == 3,
                 "Disc change reset original gameplay");
            ok(core.pause(), "Pause failed");
            Frozen second(core);
            ok(measured("native-tray-eject", [&] { return core.ejectDisc(); }), core.discDiagnostic());
            trace.record("native-tray-ejected");
            ok(measured("validated-native-insert", [&] { return core.insertDisc(0); }),
               core.discDiagnostic());
            second.check(core);
            trace.record("native-disc-one-inserted");
            ++frozen;
            ok(core.resume(), "Resume failed");
            readMarker(1);
            trace.record("previous-disc-content-read");
            ok(core.pause(), "Pause failed");
            swapped = negativeVerified = true;
            for (unsigned i = 0; i < 2; ++i)
                need(project::fileSha256(devices[i].path, 132 * 1024) == cardHashes[i],
                     "Disc changes altered persistent cards");
        }
        data = telemetry(core);
        auto video = std::get<VideoFrame>(core.videoFrame());
        const bool visualPassed =
            ps1ProgressImage({reinterpret_cast<const std::uint8_t *>(video.rgba8.data()), video.rgba8.size()},
                             video.width, video.height, 3);
        nlohmann::json presentationFailure = nullptr;
        if (!visualPassed) {
            nlohmann::json pixels = nlohmann::json::array();
            nlohmann::json vramPixels = nlohmann::json::array();
            for (unsigned bit = 0; bit < 8; ++bit) {
                const auto at = (std::size_t(80) * video.width + 28 + bit * 36) * 4;
                if (at + 2 < video.rgba8.size())
                    pixels.push_back({std::to_integer<unsigned>(video.rgba8[at]),
                                      std::to_integer<unsigned>(video.rgba8[at + 1]),
                                      std::to_integer<unsigned>(video.rgba8[at + 2])});
                std::array<std::byte, 2> source{};
                if (std::holds_alternative<std::monostate>(
                        core.readMemory("vram", (80 * 1024 + 28 + bit * 36) * 2, source)))
                    vramPixels.push_back(std::to_integer<unsigned>(source[0]) |
                                         (std::to_integer<unsigned>(source[1]) << 8));
            }
            auto words = [&](std::string_view region, unsigned count) {
                std::vector<std::byte> raw(count * 4);
                nlohmann::json values = nlohmann::json::array();
                if (std::holds_alternative<std::monostate>(core.readMemory(region, 0, raw)))
                    for (unsigned i = 0; i < count; ++i) {
                        unsigned value = 0;
                        for (unsigned j = 0; j < 4; ++j)
                            value |= std::to_integer<unsigned>(raw[i * 4 + j]) << (j * 8);
                        values.push_back(value);
                    }
                return values;
            };
            unsigned nonblack = 0;
            for (std::size_t at = 0; at + 3 < video.rgba8.size(); at += 4)
                if (video.rgba8[at] != std::byte{} || video.rgba8[at + 1] != std::byte{} ||
                    video.rgba8[at + 2] != std::byte{})
                    ++nonblack;
            presentationFailure = nlohmann::json{{"width", video.width},
                                                 {"height", video.height},
                                                 {"bytes", video.rgba8.size()},
                                                 {"frame", video.frame},
                                                 {"boundary", unsigned(video.boundary)},
                                                 {"counterPixels", pixels},
                                                 {"capturedVramPixels", vramPixels},
                                                 {"nonblackNativePixels", nonblack},
                                                 {"telemetry", data},
                                                 {"usableBeforeAnySwap", usableBeforeSwap},
                                                 {"captureState", words("ps1-capture-state", 8)},
                                                 {"gp0Words", words("ps1-gp0", 40)},
                                                 {"firstDraw", words("ps1-gpu", 64)},
                                                 {"sourceCpu", words("cpu-execution", 4)}};
            if (!observeOnly)
                throw std::runtime_error("Original counter presentation check failed: " +
                                         presentationFailure.dump());
        }
        need(!core.stateCapabilities().save && !core.stateCapabilities().load,
             "Disc session bypassed production state restriction");
        ok(core.flushSaveData(), core.saveDiagnostic());
        if (write || continuation) {
            ok(core.ejectDisc(), core.discDiagnostic());
            shutdownOpen = true;
        }
        ok(core.unloadGame(), core.saveDiagnostic());
        nlohmann::json timings = nlohmann::json::object();
        for (const auto &stage : costs.names()) {
            const auto s = costs.statistics(stage);
            timings[stage] = {{"count", s.count}, {"mean", s.mean}, {"maximum", s.maximum}};
        }
        std::cout << nlohmann::json{{"format", "mrr-m26-native-disc-continuation"},
                                    {"hostOperationMilliseconds", timings},
                                    {"version", 1},
                                    {"mode", argv[1]},
                                    {"capture", capture},
                                    {"corePin", "ares-v148-0aafd85789215e84e1e43415c07d4c88461b7899"},
                                    {"firmwareSha256",
                                     project::fileSha256(firmware / "PSX_3.0(A).bin", 512 * 1024)},
                                    {"gameSetSha256", group},
                                    {"discOneSha256", set.discs[0].sha256},
                                    {"discTwoSha256", set.discs[1].sha256},
                                    {"steps", steps},
                                    {"progress", data[3]},
                                    {"loadedAtBoot", data[4]},
                                    {"originalCardSaves", data[5]},
                                    {"cardErrors", data[6]},
                                    {"discNumber", data[10]},
                                    {"successfulNativeDiscReads", data[11]},
                                    {"discErrors", data[12]},
                                    {"normalBiosBoot", true},
                                    {"noEmulatorResetOrStateLoad", true},
                                    {"machineStateCalls", 0},
                                    {"discTwoReadAndReinsertPrevious", swapped},
                                    {"negativeSelectionVerified", negativeVerified},
                                    {"frozenPublicationChecks", frozen},
                                    {"cardHashesRetained", cardHashes},
                                    {"shutdownWithTrayOpen", shutdownOpen},
                                    {"nativeCounterPixelsVerified", visualPassed},
                                    {"usableBeforeAnySwap", usableBeforeSwap},
                                    {"qualificationStatus", visualPassed && usableBeforeSwap
                                                                ? "IMPLEMENTED_AND_VERIFIED"
                                                                : "PARTIAL"},
                                    {"presentationFailure", presentationFailure},
                                    {"observationOnly", observeOnly}}
                         .dump()
                  << '\n';
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
