// SPDX-License-Identifier: MIT
#include "AresBridge.h"
#include "Ps1ProgressImage.hpp"
#include <ModernRetro3dRenderer/CartridgeSession.hpp>
#include <ModernRetro3dRenderer/PersistentMedia.hpp>
#include <array>
#include <fstream>
#include <iostream>
#include <iterator>
#include <nlohmann/json.hpp>
#include <stdexcept>

namespace {
void require(bool value, const char *message) {
    if (!value)
        throw std::runtime_error(message);
}
std::vector<std::uint8_t> file(const char *name) {
    std::ifstream input(name, std::ios::binary);
    require(bool(input), "Fixture unavailable");
    return {std::istreambuf_iterator<char>(input), {}};
}
std::string hash(std::span<const std::uint8_t> data) {
    const auto result = mrr::cartridgeSha256(data);
    require(bool(result), "Hash unavailable");
    return *result;
}
std::span<const std::uint8_t> ram(MrrAres *core) {
    for (unsigned i = 0; i < mrrAresRegionCount(core); ++i) {
        MrrAresRegion region{};
        require(mrrAresRegion(core, i, &region) != 0, "Region query failed");
        if (std::string_view(region.id) == "cpu-ram") {
            const auto *data = mrrAresMemory(core, i);
            if (data)
                return {data, region.size};
        }
    }
    return {};
}
std::array<std::uint32_t, 10> telemetry(MrrAres *core) {
    const auto bytes = ram(core);
    std::array<std::uint32_t, 10> result{};
    if (bytes.size() < 0x1028)
        return result;
    for (unsigned i = 0; i < result.size(); ++i)
        for (unsigned j = 0; j < 4; ++j)
            result[i] |= std::uint32_t(bytes[0x1000 + 4 * i + j]) << (8 * j);
    return result;
}
std::string video(MrrAres *core) {
    unsigned width{}, height{};
    const auto *pixels = mrrAresVideo(core, &width, &height);
    require(pixels && width && height, "Native presentation unavailable");
    if (!ps1ProgressImage({pixels, std::size_t(width) * height * 4}, width, height, 3)) {
        nlohmann::json samples = nlohmann::json::array();
        for (unsigned bit = 0; bit < 8; ++bit) {
            const auto at = (std::size_t(80) * width + 28 + bit * 36) * 4;
            if (at + 2 < std::size_t(width) * height * 4)
                samples.push_back({pixels[at], pixels[at + 1], pixels[at + 2]});
        }
        std::cerr << nlohmann::json{{"format", "mrr-m26-ps1-progress-visual-failure"},
                                    {"width", width},
                                    {"height", height},
                                    {"telemetry", telemetry(core)},
                                    {"nativeVideoSha256", hash({pixels, std::size_t(width) * height * 4})},
                                    {"sampledCounterPixels", samples}}
                         .dump()
                  << '\n';
        require(false, "Original counter bits are not usable in native presentation");
    }
    return hash({pixels, std::size_t(width) * height * 4});
}
std::string audio(MrrAres *core) {
    unsigned count{};
    const auto *data = mrrAresAudio(core, &count);
    return hash({reinterpret_cast<const std::uint8_t *>(data), std::size_t(count) * sizeof(float)});
}
} // namespace
int main(int argc, char **argv) {
    try {
        require(argc == 5, "Expected write/read, private root, owned EXE, capture on/off");
        const bool write = std::string_view(argv[1]) == "write", capture = std::string_view(argv[4]) == "on";
        const auto image = file(argv[3]);
        const auto sha = hash(image);
        std::array<std::unique_ptr<mrr::PrivateSaveStore>, 2> stores;
        std::array<std::optional<std::vector<std::uint8_t>>, 2> initial;
        std::vector<MrrAresSaveData> imported;
        const std::array<const char *, 2> names{"card-1.mcd", "card-2.mcd"};
        for (unsigned i = 0; i < 2; ++i) {
            stores[i] =
                std::make_unique<mrr::PrivateSaveStore>(argv[2], "ares", "ps1", sha, names[i], 128 * 1024);
            initial[i] = stores[i]->read();
            require(write ? !initial[i] : bool(initial[i]), "Unexpected initial card ownership/state");
            if (initial[i])
                imported.push_back({names[i], initial[i]->size(), initial[i]->data()});
        }
        const MrrAresSessionOptions options{1, 3, 3};
        std::unique_ptr<MrrAres, decltype(&mrrAresClose)> core(
            mrrAresOpenSession(MRR_PS1, image.data(), image.size(), nullptr, 0, nullptr, imported.data(),
                               unsigned(imported.size()), 1, &options),
            mrrAresClose);
        require(bool(core), mrrAresLastLoadFailure());
        mrrAresCapture(core.get(), capture);
        require(mrrAresControllerMask(core.get()) == 3, "Two native ports not configured");
        std::array<MrrAresSaveData, 3> blank{};
        require(mrrAresExportSaves(core.get(), blank.data(), unsigned(blank.size())) == 2,
                "Initial native card export failed");
        const std::array initialCardHashes{hash({blank[0].data, blank[0].size}),
                                           hash({blank[1].data, blank[1].size})};
        unsigned steps{};
        bool busyObserved{};
        const auto step = [&](unsigned buttons) {
            mrrAresStep(core.get(), buttons);
            ++steps;
            if (mrrAresPs1CardBusy(core.get())) {
                busyObserved = true;
                std::array<MrrAresSaveData, 3> rejected{};
                require(mrrAresExportSaves(core.get(), rejected.data(), unsigned(rejected.size())) == -1,
                        "Active native card transaction was checkpointed");
            }
        };
        for (unsigned i = 0; i < 120 && telemetry(core.get())[0] != 0x4336324d; ++i)
            step(0);
        auto data = telemetry(core.get());
        require(data[0] == 0x4336324d && data[1] == 1, "Original PS1 program did not boot");
        require(data[3] == (write ? 0U : 3U) && data[4] == (write ? 0U : 3U),
                "Game did not load expected card progress");
        bool independentPort{};
        if (write)
            for (unsigned press = 0; press < 3; ++press) {
                require(mrrAresPortInput(core.get(), 1, MRR_X, 0, 0) != 0, "Second port rejected");
                for (unsigned i = 0; i < 18; ++i) {
                    step(MRR_A);
                    data = telemetry(core.get());
                    independentPort |= data[7] == (1U << 14) && data[8] == (1U << 15);
                }
                require(mrrAresPortInput(core.get(), 1, 0, 0, 0) != 0, "Second port neutral rejected");
                for (unsigned i = 0; i < 6; ++i)
                    step(0);
            }
        for (unsigned i = 0; i < 12; ++i)
            step(0);
        data = telemetry(core.get());
        require(data[3] == 3 && data[6] == 0, "Original PS1 card read/write failed");
        require(!write || (data[5] == 3 && independentPort),
                "Game writes or independent native ports unverified");
        require(data[7] == 0 && data[8] == 0, "Independent native port release failed");
        require(!mrrAresPs1CardBusy(core.get()), "Card still busy at final boundary");
        const auto beforeRam = hash(ram(core.get())), beforeVideo = video(core.get()),
                   beforeAudio = audio(core.get());
        std::array<MrrAresSaveData, 3> exported{};
        require(mrrAresExportSaves(core.get(), exported.data(), unsigned(exported.size())) == 2,
                "Native card export failed");
        for (unsigned i = 0; i < 2; ++i) {
            require(exported[i].name == std::string_view(names[i]) && exported[i].size == 128 * 1024,
                    "Wrong card export identity");
            require(data[9] < 2, "Invalid original card-port telemetry");
            const bool changed = hash({exported[i].data, exported[i].size}) != initialCardHashes[i];
            require(changed == (write && i == data[9]),
                    "Unselected card changed or selected card was not written");
            stores[i]->commit({exported[i].data, exported[i].size});
        }
        require(hash(ram(core.get())) == beforeRam && video(core.get()) == beforeVideo &&
                    audio(core.get()) == beforeAudio,
                "Card checkpoint changed published CPU RAM/video/PCM");
        nlohmann::json report{
            {"mode", argv[1]},
            {"sha256", sha},
            {"capture", capture},
            {"steps", steps},
            {"currentProgress", data[3]},
            {"loadedAtBoot", data[4]},
            {"completedGameSaves", data[5]},
            {"testedCardPort", data[9] + 1},
            {"unselectedCardUnchanged", true},
            {"gameErrors", data[6]},
            {"independentNativeDigitalPorts", independentPort},
            {"nativeCardBusyObserved", busyObserved},
            {"nativeVideoSha256", beforeVideo},
            {"nativeCounterPixelsVerified", true},
            {"checkpointFrozenObservation", true},
            {"nativeStateCalls", 0},
            {"scope", "Original EXE, normal upstream blank formatter or private card import, two digital "
                      "ports, full published 2MiB CPU RAM/native RGBA/published PCM around one final "
                      "checkpoint. No SDL/physical-device or retail qualification."}};
        core.reset();
        std::cout << report.dump() << '\n';
        return 0;
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
