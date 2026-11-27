// SPDX-License-Identifier: MIT
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "AresAdapter.hpp"
#include "Ps1ProgressImage.hpp"
#include <ModernRetro3dRenderer/Ps1MemoryCard.hpp>
#include <array>
#include <chrono>
#include <doctest/doctest.h>
#include <fstream>
#include <iterator>

namespace {
using namespace mrr;
struct Owned {
    std::filesystem::path parent = std::filesystem::canonical(std::filesystem::temp_directory_path());
    std::filesystem::path root =
        parent / ("mrr-owned-hot-cards-" +
                  std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    Owned() { REQUIRE(std::filesystem::create_directory(root)); }
    ~Owned() {
        std::error_code ec;
        if (root.parent_path() == parent && root.filename().string().starts_with("mrr-owned-hot-cards-") &&
            !std::filesystem::is_symlink(root, ec))
            std::filesystem::remove_all(root, ec);
    }
};
void ok(EmulatorResult<> value) { REQUIRE(std::holds_alternative<std::monostate>(value)); }
std::vector<std::uint8_t> file(const std::filesystem::path &path) {
    std::ifstream input(path, std::ios::binary);
    REQUIRE(input.good());
    return {std::istreambuf_iterator<char>(input), {}};
}
std::array<std::uint32_t, 10> telemetry(AresAdapter &core) {
    std::array<std::byte, 40> bytes{};
    ok(core.readMemory("cpu-ram", 0x1000, bytes));
    std::array<std::uint32_t, 10> out{};
    for (unsigned i = 0; i < out.size(); ++i)
        for (unsigned j = 0; j < 4; ++j)
            out[i] |= std::uint32_t(std::to_integer<unsigned>(bytes[i * 4 + j])) << (8 * j);
    return out;
}
ProgressDevice device(AresAdapter &core, std::string_view name) {
    for (const auto &d : core.progressDevices())
        if (d.device == name)
            return d;
    FAIL("Missing active progress device");
    return {};
}
std::array<std::uint32_t, 10> boot(AresAdapter &core) {
    for (unsigned i = 0; i < 120; ++i) {
        ok(core.stepFrame(StepMode::singleFrame));
        std::array<std::byte, 40> bytes{};
        if (!std::holds_alternative<std::monostate>(core.readMemory("cpu-ram", 0x1000, bytes)))
            continue;
        const auto data = telemetry(core);
        if (data[0] == 0x4336324d && data[1] == 1)
            return data;
    }
    FAIL("Original fixture did not initialize");
    return {};
}
} // namespace
TEST_CASE(
    "normal paused card profiles and native controller changes preserve original execution and prior files") {
    using namespace mrr;
    Owned owned;
    AresAdapter core;
    ok(core.initialize());
    REQUIRE(core.selectSystem("ps1"));
    core.configureSaveRoot(owned.root);
    REQUIRE(core.configurePeripherals({1, 0}));
    ok(core.loadRom(MRR_PS1_PROGRESS_ROM));
    CHECK(core.progressDevices().empty());
    CHECK(core.controllerMask() == 1);
    ok(core.pause());
    const auto firstFrame = core.frameNumber();
    ok(core.attachProgressDevice({"card-1.mcd", "default", true}));
    ok(core.attachProgressDevice({"card-2.mcd", "secondary", true}));
    CHECK(core.frameNumber() == firstFrame);
    REQUIRE(core.progressDevices().size() == 2);
    auto first = device(core, "card-1.mcd"), second = device(core, "card-2.mcd");
    CHECK(first.profile == "default");
    CHECK(second.profile == "secondary");
    CHECK(media::validPs1RawCard(file(first.path)));
    CHECK(media::validPs1RawCard(file(second.path)));
    ok(core.setControllerMask(3));
    CHECK(core.controllerMask() == 3);
    CHECK(core.frameNumber() == firstFrame);
    auto data = boot(core);
    CHECK(data[3] == 0);
    CHECK(data[6] == 0);
    bool busy{};
    for (unsigned press = 0; press < 3; ++press) {
        ok(core.setPortInput(0, {.primary = true}));
        ok(core.setPortInput(1, {.faceX = true}));
        for (unsigned i = 0; i < 18; ++i) {
            ok(core.stepFrame(StepMode::singleFrame));
            const auto saved = core.flushSaveData();
            if (std::holds_alternative<EmulatorError>(saved)) {
                REQUIRE(std::get<EmulatorError>(saved) == EmulatorError::wrongState);
                busy = true;
                CHECK(core.detachProgressDevice("card-1.mcd") == EmulatorResult<>{EmulatorError::wrongState});
                CHECK(core.attachProgressDevice({"card-1.mcd", "busy-request", true}) ==
                      EmulatorResult<>{EmulatorError::wrongState});
                CHECK(core.setControllerMask(1) == EmulatorResult<>{EmulatorError::wrongState});
                CHECK(core.controllerMask() == 3);
            }
        }
        ok(core.setPortInput(0, {}));
        ok(core.setPortInput(1, {}));
        for (unsigned i = 0; i < 6; ++i)
            ok(core.stepFrame(StepMode::singleFrame));
    }
    REQUIRE(busy);
    ok(core.flushSaveData());
    data = telemetry(core);
    REQUIRE(data[3] == 3);
    REQUIRE(data[5] == 3);
    REQUIRE(data[6] == 0);
    const auto original = file(first.path), other = file(second.path);
    const auto backup = core.backupProgressDevice("card-1.mcd");
    REQUIRE(std::holds_alternative<std::string>(backup));
    CHECK(file(first.path.parent_path() / std::get<std::string>(backup)) == original);
    const auto before = core.frameNumber();
    CHECK(core.attachProgressDevice({"card-1.mcd", "default", true}) ==
          EmulatorResult<>{EmulatorError::invalidContent});
    CHECK(core.attachProgressDevice({"card-1.mcd", "../escape", true}) ==
          EmulatorResult<>{EmulatorError::invalidContent});
    CHECK(file(first.path) == original);
    CHECK(core.frameNumber() == before);
    const auto bad =
        owned.root / "profiles" / "bad-card" / "ares" / "ps1" / core.cartridge()->sha256 / "card-1.mcd";
    REQUIRE(std::filesystem::create_directories(bad.parent_path()));
    {
        const std::vector<char> zeros(128 * 1024);
        std::ofstream output(bad, std::ios::binary);
        output.write(zeros.data(), zeros.size());
        REQUIRE(output.good());
    }
    CHECK(core.attachProgressDevice({"card-1.mcd", "bad-card", false}) ==
          EmulatorResult<>{EmulatorError::invalidContent});
    CHECK(file(first.path) == original);
    CHECK(file(bad) == std::vector<std::uint8_t>(128 * 1024));
    CHECK(device(core, "card-1.mcd").profile == "default");
    CHECK(core.frameNumber() == before);
    ok(core.attachProgressDevice({"card-1.mcd", "new-card", true}));
    CHECK(core.frameNumber() == before);
    CHECK(telemetry(core)[3] == 3);
    CHECK(file(first.path) == original);
    CHECK(file(second.path) == other);
    const auto replacement = device(core, "card-1.mcd");
    CHECK(replacement.profile == "new-card");
    CHECK(media::validPs1RawCard(file(replacement.path)));
    // An explicit normal game reset loads the selected physical card. This is
    // not machine-state restoration or a disc-swap/restart substitute.
    ok(core.reset());
    data = boot(core);
    CHECK(data[3] == 0);
    CHECK(data[4] == 0);
    ok(core.detachProgressDevice("card-1.mcd"));
    CHECK(core.progressDevices().size() == 1);
    CHECK(file(first.path) == original);
    ok(core.attachProgressDevice({"card-1.mcd", "default", false}));
    ok(core.reset());
    data = boot(core);
    CHECK(data[3] == 3);
    CHECK(data[4] == 3);
    ok(core.setPortInput(0, {.left = true}));
    ok(core.setPortInput(1, {.faceX = true}));
    for (unsigned i = 0; i < 3; ++i)
        ok(core.stepFrame(StepMode::singleFrame));
    CHECK(telemetry(core)[7] == (1U << 7));
    CHECK(telemetry(core)[8] == (1U << 15));
    const auto switchFrame = core.frameNumber();
    ok(core.setControllerMask(1));
    CHECK(core.frameNumber() == switchFrame);
    for (unsigned i = 0; i < 3; ++i)
        ok(core.stepFrame(StepMode::singleFrame));
    CHECK(telemetry(core)[7] == (1U << 7));
    CHECK(telemetry(core)[8] == 0);
    CHECK(core.setPortInput(1, {.faceY = true}) == EmulatorResult<>{EmulatorError::unsupported});
    ok(core.setControllerMask(3));
    ok(core.setPortInput(1, {.faceY = true}));
    for (unsigned i = 0; i < 12; ++i)
        ok(core.stepFrame(StepMode::singleFrame));
    CHECK(telemetry(core)[7] == (1U << 7));
    CHECK(telemetry(core)[8] == (1U << 12));
    const auto video = std::get<VideoFrame>(core.videoFrame());
    CHECK(ps1ProgressImage({reinterpret_cast<const std::uint8_t *>(video.rgba8.data()), video.rgba8.size()},
                           video.width, video.height, 3));
    CHECK_FALSE(core.stateCapabilities().save);
    CHECK_FALSE(core.stateCapabilities().load);
    CHECK(file(first.path) == original);
    CHECK(file(second.path) == other);
    ok(core.unloadGame());
}
