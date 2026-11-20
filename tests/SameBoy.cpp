#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

#include "HomebrewDecoder.hpp"
#include "SameBoyAdapter.hpp"
#include <ModernRetro3dRenderer/FixedStep.hpp>
#include <ModernRetro3dRenderer/ProfilePresentation.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iterator>
#include <iostream>

namespace mrr {
namespace {
const DecoderMemory demoMemory{std::string(skyDockDecoderId), "wram", 0x100, 36, 1};
TEST_CASE("SameBoy observation on/off preserves initialized fixture state video audio and input frames") {
    const auto digest = [](std::span<const std::byte> bytes) {
        std::uint64_t h=14695981039346656037ULL;
        for(auto b:bytes) h=(h^std::to_integer<unsigned>(b))*1099511628211ULL;
        return h;
    };
    struct Replay {
        std::vector<std::array<std::uint64_t,4>> initialized;
        std::vector<std::uint64_t> fullWram;
        std::uint64_t readyFrame{};
    };
    const auto run = [&](bool capture) {
        SameBoyAdapter core;
        REQUIRE(core.initialize() == EmulatorResult<>{});
        REQUIRE(core.loadRom(MRR_GB_ROM) == EmulatorResult<>{});
        REQUIRE(core.graphicsCapture(capture));
        const auto regions=std::get<std::span<const MemoryRegion>>(core.memoryRegions());
        const auto ram=std::ranges::find(regions,std::string_view("wram"),&MemoryRegion::id);
        REQUIRE(ram!=regions.end());
        std::vector<std::byte> bytes(ram->size);
        Replay replay;
        // The original fixture initializes its telemetry, but not unused WRAM.
        // Preserve native randomized power-on data; never seed or overwrite it.
        for(unsigned i=0;i<120;++i) {
            REQUIRE(core.stepFrame() == EmulatorResult<>{});
            std::array<std::byte,36> state{};
            REQUIRE(core.readMemory("wram",demoMemory.offset,state)==EmulatorResult<>{});
            if(state[0]==std::byte{'M'} && state[1]==std::byte{'R'} && state[2]==std::byte{'R'} &&
               state[3]==std::byte{'5'} && state[4]==std::byte{1} && state[5]==std::byte{36} &&
               state[6]==state[30] && state[7]==state[31]) {
                replay.readyFrame=std::get<std::uint64_t>(core.frameNumber()); break;
            }
        }
        REQUIRE(replay.readyFrame>0);
        std::array<std::byte,36> telemetry{};
        for(unsigned i=0;i<96;++i) {
            REQUIRE(core.setInput({.left=i>=64,.right=i<56,.primary=i==24,.secondary=i==48}) == EmulatorResult<>{});
            REQUIRE(core.stepFrame() == EmulatorResult<>{});
            REQUIRE(core.readMemory("wram",0,bytes) == EmulatorResult<>{});
            REQUIRE(core.readMemory("wram",demoMemory.offset,telemetry) == EmulatorResult<>{});
            const auto video=std::get<VideoFrame>(core.videoFrame());
            const auto audio=std::get<AudioSamples>(core.audioSamples());
            const auto number=std::get<std::uint64_t>(core.frameNumber());
            CHECK(number==replay.readyFrame+i+1);
            replay.fullWram.push_back(digest(bytes));
            replay.initialized.push_back({number,digest(telemetry),digest(video.rgba8),digest(std::as_bytes(audio.interleaved))});
        }
        std::array<std::byte,1> pixel{};
        CHECK((core.readMemory("vram",0,pixel)==EmulatorResult<>{})==capture);
        const auto frame=core.frameNumber();
        REQUIRE(core.graphicsCapture(!capture));
        CHECK(core.frameNumber()==frame);
        return replay;
    };
    const auto on=run(true),off=run(false);
    CHECK(on.readyFrame==off.readyFrame);
    CHECK(on.initialized==off.initialized);
    REQUIRE(on.fullWram.size()==off.fullWram.size());
    unsigned different{};
    for(unsigned i=0;i<on.fullWram.size();++i) different+=on.fullWram[i]!=off.fullWram[i];
    std::cout << "SameBoy observation: ready at " << on.readyFrame
              << ", 96 initialized 36-byte fixture-state/video/audio/input frames compared; full WRAM differs in "
              << different << "/96 cold-run frames (native power-on data; full-state equivalence unavailable)\n";
}

struct CartridgeFixture {
    std::filesystem::path file;
    explicit CartridgeFixture(const std::vector<unsigned char>& bytes) {
        const auto name = "mrr-skydock-test-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".gb";
        file = std::filesystem::temp_directory_path() / name;
        std::ofstream output(file, std::ios::binary);
        output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        REQUIRE(output.good());
    }
    ~CartridgeFixture() { std::error_code error; std::filesystem::remove(file, error); }
};
std::vector<unsigned char> romBytes() {
    std::ifstream input(MRR_GB_ROM, std::ios::binary);
    REQUIRE(input.good());
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}
void updateHeader(std::vector<unsigned char>& rom) {
    unsigned checksum{};
    for (unsigned i = 0x134; i < 0x14d; ++i) { checksum -= rom[i] + 1; }
    rom[0x14d] = static_cast<unsigned char>(checksum);
}

class PatchedSnapshot final : public IEmulatorBackend {
public:
    explicit PatchedSnapshot(const SameBoyAdapter& source) : source_(source) {}
    EmulatorResult<> initialize() override { return EmulatorError::unsupported; }
    void shutdown() noexcept override {}
    EmulatorResult<> loadGame(std::string_view) override { return EmulatorError::unsupported; }
    EmulatorResult<> unloadGame() override { return EmulatorError::unsupported; }
    EmulatorResult<> reset() override { return EmulatorError::unsupported; }
    EmulatorResult<> stepFrame(StepMode) override { return EmulatorError::unsupported; }
    EmulatorResult<> setInput(InputState) override { return EmulatorError::unsupported; }
    EmulatorResult<> readMemory(std::string_view region, std::uint64_t offset, std::span<std::byte> dest) const override {
        const auto result = source_.readMemory(region, offset, dest);
        if (std::holds_alternative<std::monostate>(result) && region == "wram" && offset == 0x100 && position < dest.size()) {
            dest[position] = value;
        }
        return result;
    }
    EmulatorResult<std::span<const MemoryRegion>> memoryRegions() const override { return source_.memoryRegions(); }
    SystemInformation systemInformation() const noexcept override { return source_.systemInformation(); }
    EmulatorResult<std::uint64_t> frameNumber() const noexcept override { return source_.frameNumber(); }
    std::size_t position{};
    std::byte value{};
private:
    const SameBoyAdapter& source_;
};

void start(SameBoyAdapter& gb) {
    REQUIRE(gb.initialize() == EmulatorResult<>{});
    REQUIRE(gb.loadRom(MRR_GB_ROM) == EmulatorResult<>{});
    REQUIRE(gb.cartridge());
    CHECK(gb.cartridge()->sha256 == skyDockSha256);
}
FrameState boot(SameBoyAdapter& gb, HomebrewDecoder& decoder) {
    for (unsigned i = 0; i < 320; ++i) {
        REQUIRE(gb.stepFrame() == EmulatorResult<>{});
        if (auto state = decoder.decode()) { return *state; }
    }
    FAIL("Boot did not reach valid telemetry: ", decoder.diagnostic());
    return {};
}

TEST_CASE("SameBoy executes Sky Dock and publishes stable WRAM, graphics and video snapshots") {
    SameBoyAdapter gb;
    CHECK(gb.stepFrame() == EmulatorResult<>(EmulatorError::wrongState));
    start(gb);
    HomebrewDecoder decoder(gb, gb.cartridge()->sha256, demoMemory);
    const auto initial = boot(gb, decoder);
    REQUIRE(initial.objects.size() == 3);
    CHECK(initial.objects.front().transform.position == skyDockWorld(24, 128));
    const auto firstEnemy = initial.objects[1].transform.position.x;
    bool rose = false, fell = false, landed = false, deck = false, scrolled = false, pickedUp = false, heard = false;
    unsigned renders = 0;
    for (unsigned i = 0; i < 57; ++i) {
        REQUIRE(gb.setInput({.right = true, .primary = i == 17}) == EmulatorResult<>{});
        REQUIRE(gb.stepFrame() == EmulatorResult<>{});
        const auto frame = decoder.decode();
        REQUIRE_MESSAGE(frame, decoder.diagnostic());
        const auto& pilot = frame->objects.front();
        rose |= pilot.velocity->y > 0;
        fell |= pilot.velocity->y < 0;
        landed |= pilot.actor->action == ActorAction::land;
        deck |= pilot.actor->grounded && pilot.transform.position.y == 2;
        scrolled |= frame->camera->target.x > initial.camera->target.x;
        pickedUp |= frame->player->collectibles == 1;
        const auto video = std::get<VideoFrame>(gb.videoFrame());
        CHECK(video.frame == frame->number);
        REQUIRE(video.rgba8.size() == gbWidth * gbHeight * 4);
        renders += video.boundary == VideoBoundary::rendered;
        const auto audio = std::get<AudioSamples>(gb.audioSamples());
        heard |= std::ranges::any_of(audio.interleaved, [](float value) { return std::abs(value) > .01F; });
        const auto graphics = readGameBoyGraphics(gb);
        REQUIRE(graphics);
        const float originalX = static_cast<float>(std::to_integer<unsigned>(graphics->oam[1])) - 4;
        const float reconstructedX = pilot.transform.position.x * 16 - static_cast<float>(graphics->reg(0x43));
        CHECK(originalX == reconstructedX);
        const float originalY = static_cast<float>(std::to_integer<unsigned>(graphics->oam[0])) - 8;
        CHECK(originalY == 128.F - pilot.transform.position.y * 16);
        REQUIRE(frame->graphics);
        REQUIRE(frame->graphics->tilemaps.front().tiles.size() == 1024);
    }
    CHECK(rose);
    CHECK(fell);
    CHECK(landed);
    CHECK(deck);
    CHECK(scrolled);
    CHECK(pickedUp);
    CHECK(heard);
    CHECK(renders > 50);
    CHECK(decoder.decode()->objects[1].transform.position.x != firstEnemy);
    CHECK(std::get<VideoFrame>(gb.videoFrame()).rgba8[3] == std::byte{255});
}

TEST_CASE("SameBoy lifecycle, ranges, reset and single-step stay bounded") {
    SameBoyAdapter gb;
    start(gb);
    CHECK(gb.loadRom("unavailable.gb") == EmulatorResult<>(EmulatorError::unreadableFile));
    REQUIRE(gb.cartridge());
    CHECK(gb.cartridge()->sha256 == skyDockSha256);
    const auto regions = std::get<std::span<const MemoryRegion>>(gb.memoryRegions());
    const auto ram = std::ranges::find(regions, "wram", &MemoryRegion::id);
    REQUIRE(ram != regions.end());
    CHECK(ram->base == 0xc000);
    CHECK(ram->size == 0x2000);
    CHECK(ram->bankSize == 0x1000);
    std::array<std::byte, 4> bytes{};
    CHECK(gb.readMemory("wram", ram->size - bytes.size(), bytes) == EmulatorResult<>{});
    CHECK(gb.readMemory("wram", ram->size - bytes.size() + 1, bytes) == EmulatorResult<>(EmulatorError::invalidAddress));
    CHECK(gb.readMemory("missing", 0, bytes) == EmulatorResult<>(EmulatorError::unsupported));
    CHECK(gb.readMemory("cart-ram", 0, bytes) == EmulatorResult<>(EmulatorError::unsupported));
    HomebrewDecoder decoder(gb, gb.cartridge()->sha256, demoMemory);
    const auto before = boot(gb, decoder);
    CHECK(gb.pause() == EmulatorResult<>{});
    CHECK(gb.stepFrame() == EmulatorResult<>(EmulatorError::wrongState));
    CHECK(gb.frameNumber() == EmulatorResult<std::uint64_t>(before.number));
    CHECK(gb.stepFrame(StepMode::singleFrame) == EmulatorResult<>{});
    CHECK(gb.frameNumber() == EmulatorResult<std::uint64_t>(before.number + 1));
    CHECK(gb.resume() == EmulatorResult<>{});
    REQUIRE(gb.reset() == EmulatorResult<>{});
    decoder.reset();
    CHECK(gb.frameNumber() == EmulatorResult<std::uint64_t>(std::uint64_t{0}));
    CHECK(boot(gb, decoder).objects.front().transform.position == before.objects.front().transform.position);
    CHECK(gb.unloadGame() == EmulatorResult<>{});
    CHECK(gb.videoFrame().index() == 1);
    gb.shutdown();
    gb.shutdown();
    start(gb);
}

TEST_CASE("Cartridge validation and CGB physical snapshots support unrecognized content without guessing") {
    ProfileManager manager(MRR_TEST_PROFILES);
    SameBoyAdapter gb;
    start(gb);
    auto raw = romBytes();
    raw[0x14d] ^= 1;
    const CartridgeFixture bad(raw);
    CHECK(gb.loadRom(bad.file) == EmulatorResult<>(EmulatorError::invalidContent));
    CHECK(gb.cartridge()->sha256 == skyDockSha256);

    raw[0x143] = 0x80;
    raw[0x101] = 0xc3;
    raw[0x102] = 0;
    raw[0x103] = 0x70;
    updateHeader(raw);
    // A tiny CGB program selects VRAM bank 1 and WRAM bank 3, then writes sentinels in their windows.
    const std::array<unsigned char, 34> program{0xf3, 0xf0, 0x44, 0xfe, 0x90, 0x38, 0xfa, 0xaf, 0xe0, 0x40,
        0x3e, 0x01, 0xe0, 0x4f, 0x3e, 0x5a, 0xea, 0, 0x80, 0x3e, 0x03, 0xe0, 0x70,
        0x3e, 0x9b, 0xea, 0, 0xd0, 0x3e, 0x91, 0xe0, 0x40, 0x18, 0xfe};
    std::ranges::copy(program, raw.begin() + 0x7000);
    const CartridgeFixture cgb(raw);
    REQUIRE(gb.loadRom(cgb.file) == EmulatorResult<>{});
    CHECK(gb.systemInformation().systemId == "gameboy-color");
    CHECK_FALSE(manager.matchRom("gameboy-color", "sameboy", gb.cartridge()->sha256));
    HomebrewDecoder decoder(gb, gb.cartridge()->sha256, demoMemory);
    CHECK(decoder.status() == DecodeStatus::incompatible);
    CHECK_FALSE(decoder.decode());
    bool wrote = false;
    for (unsigned i = 0; i < 320 && !wrote; ++i) {
        REQUIRE(gb.stepFrame() == EmulatorResult<>{});
        const auto hw = readGameBoyGraphics(gb);
        REQUIRE(hw);
        wrote = hw->vram[0x2000] == std::byte{0x5a};
    }
    REQUIRE(wrote);
    const auto hw = readGameBoyGraphics(gb);
    CHECK(hw->vramBytes == 0x4000);
    CHECK(hw->vramBank == 1);
    CHECK(hw->colorPalettes);
    const auto regions = std::get<std::span<const MemoryRegion>>(gb.memoryRegions());
    const auto ram = std::ranges::find(regions, "wram", &MemoryRegion::id);
    REQUIRE(ram != regions.end());
    CHECK(ram->bankSize == 0x1000);
    CHECK(ram->selectedBank == 3);
    std::array<std::byte, 1> byte{};
    REQUIRE(gb.readMemory("wram", 0x3000, byte) == EmulatorResult<>{});
    CHECK(byte[0] == std::byte{0x9b});
    const auto frame = std::get<VideoFrame>(gb.videoFrame());
    CHECK(frame.width == 160);
    CHECK(frame.height == 144);
    CHECK(frame.boundary != VideoBoundary::unavailable);
}

TEST_CASE("Exact profile binding, decoder contract and invalid snapshots are enforced") {
    ProfileManager manager(MRR_TEST_PROFILES);
    const auto match = manager.matchRom("gameboy", "sameboy", skyDockSha256);
    REQUIRE(match);
    CHECK(match->id == "sky-dock");
    CHECK(match->defaultVisual == "sky-dock-2d");
    CHECK(match->decoder == demoMemory);
    CHECK_FALSE(manager.matchRom("gameboy", "sameboy", skyDockSha256, "platformer"));
    CHECK_FALSE(manager.matchRom("gameboy", "mock-2d", skyDockSha256));
    CHECK_FALSE(manager.matchRom("gameboy-color", "sameboy", skyDockSha256));
    for (const auto id : {"sky-dock-2d", "sky-dock-hybrid", "sky-dock-3d"}) {
        const auto profile = manager.prepare(id);
        CHECK(profile->appliesTo("sameboy", match->content, skyDockSha256));
        CHECK_FALSE(profile->appliesTo("sameboy", match->content, "incorrect revision"));
        CHECK_FALSE(profile->appliesTo("sameboy", match->content));
    }
    SameBoyAdapter gb;
    start(gb);
    HomebrewDecoder decoder(gb, gb.cartridge()->sha256, demoMemory);
    const auto initial = boot(gb, decoder);
    CHECK(initial.sceneId == "sky-dock");
    REQUIRE(initial.sourceFrame);
    auto badContract = demoMemory;
    badContract.version = 2;
    CHECK(HomebrewDecoder(gb, skyDockSha256, badContract).status() == DecodeStatus::incompatible);
    PatchedSnapshot patched(gb);
    for (const auto& [field, value] : std::array{std::pair{0U, std::byte{0}}, std::pair{4U, std::byte{2}},
        std::pair{30U, std::byte{255}}, std::pair{17U, std::byte{3}}}) {
        patched.position = field;
        patched.value = value;
        HomebrewDecoder suspicious(patched, skyDockSha256, demoMemory);
        CHECK_FALSE(suspicious.decode());
        CHECK(suspicious.status() == (field == 0 ? DecodeStatus::waiting : DecodeStatus::invalid));
    }
    REQUIRE(gb.setInput({.left = true}) == EmulatorResult<>{});
    std::optional<FrameState> next;
    for (unsigned i = 0; i < 4; ++i) {
        REQUIRE(gb.stepFrame() == EmulatorResult<>{});
        next = decoder.decode();
        if (next && next->sourceFrame != initial.sourceFrame) { break; }
    }
    REQUIRE(next);
    CHECK(next->objects.front().transform.position.x < initial.objects.front().transform.position.x);
    CHECK(next->objects.front().transform.rotation.y < 0);
    CHECK(next->objects.front().velocity->x == doctest::Approx(-2.0 * gbRateNumerator / gbRateDenominator / 16));
}

TEST_CASE("Battery data uses the original cartridge RAM format and validates lengths") {
    auto raw = romBytes();
    raw[0x147] = 3; // MBC1 with RAM and battery.
    raw[0x149] = 2; // 8 KiB of cartridge RAM.
    updateHeader(raw);
    const CartridgeFixture battery(raw);
    SameBoyAdapter gb;
    start(gb);
    CHECK(gb.exportBattery().index() == 1);
    REQUIRE(gb.loadRom(battery.file) == EmulatorResult<>{});
    CHECK(supports(gb.systemInformation().capabilities, Capability::batteryData | Capability::cartridgeRam));
    const auto initial = gb.exportBattery();
    const auto* exported = std::get_if<std::vector<std::byte>>(&initial);
    REQUIRE(exported);
    REQUIRE(exported->size() == 0x2000);
    std::vector<std::byte> save(0x2000, std::byte{0x7c});
    CHECK(gb.importBattery(std::span(save).first(0x1fff)) == EmulatorResult<>(EmulatorError::invalidContent));
    REQUIRE(gb.importBattery(save) == EmulatorResult<>{});
    CHECK(std::get<std::vector<std::byte>>(gb.exportBattery()) == save);
    std::array<std::byte, 2> inspect{};
    REQUIRE(gb.readMemory("cart-ram", 0x1ffe, inspect) == EmulatorResult<>{});
    CHECK(inspect == std::array{std::byte{0x7c}, std::byte{0x7c}});
}

TEST_CASE("Profile switching preserves the real ROM, hardware frame and graphics state over a fixed-step replay") {
    using namespace std::chrono_literals;
    SameBoyAdapter live, reference;
    start(live);
    start(reference);
    HomebrewDecoder decoder(live, skyDockSha256, demoMemory), other(reference, skyDockSha256, demoMemory);
    const auto first = boot(live, decoder);
    CHECK(boot(reference, other).number == first.number);
    ProfileManager manager(MRR_TEST_PROFILES);
    const auto theme2d = manager.prepare("sky-dock-2d");
    const auto themeHybrid = manager.prepare("sky-dock-hybrid");
    const auto theme3d = manager.prepare("sky-dock-3d");
    const auto makeScene = [&](unsigned i) {
        if (i == 0) { return ProfilePresentation(theme2d, {{"robots", {1}}}, nullptr, 0); }
        if (i == 1) { return ProfilePresentation(themeHybrid, {{"robots", {1}}}, nullptr, 0); }
        return ProfilePresentation(theme3d, {{"pilot-model", {0, 1}}, {"drone-model", {0, 2}}, {"panel", {2}}}, nullptr, 0);
    };
    auto appearance = makeScene(0);
    FixedStep scheduler(gbRateNumerator, gbRateDenominator);
    unsigned ticks{};
    bool stomped{};
    for (int render = 0; render < 223; ++render) {
        if (render == 48 || render == 90) { appearance = makeScene(render == 48 ? 1 : 2); }
        for (auto steps = scheduler.advance(8ms); steps > 0; --steps) {
            const auto current = decoder.decode();
            REQUIRE(current);
            const auto& pilot = current->objects[0];
            const auto dx = current->objects[1].transform.position.x - pilot.transform.position.x;
            const bool approach = ticks < 52;
            const InputState input{.left = !approach && dx < -.16F, .right = approach || dx > .16F,
                .primary = !approach && pilot.actor->grounded && ticks % 2 == 0};
            for (auto* gb : {&live, &reference}) {
                REQUIRE(gb->setInput(input) == EmulatorResult<>{});
                REQUIRE(gb->stepFrame() == EmulatorResult<>{});
            }
            const auto a = decoder.decode();
            const auto b = other.decode();
            REQUIRE(a);
            REQUIRE(b);
            CHECK(a->sourceFrame == b->sourceFrame);
            CHECK(a->number == first.number + ++ticks);
            REQUIRE(a->objects.size() == b->objects.size());
            for (std::size_t i = 0; i < a->objects.size(); ++i) {
                CHECK(a->objects[i].transform.position == b->objects[i].transform.position);
                CHECK(a->objects[i].velocity == b->objects[i].velocity);
                CHECK(a->objects[i].visible == b->objects[i].visible);
            }
            CHECK(a->player->collectibles == b->player->collectibles);
            REQUIRE(a->events.size() == b->events.size());
            for (std::size_t i = 0; i < a->events.size(); ++i) {
                CHECK(a->events[i].id == b->events[i].id);
                CHECK(a->events[i].type == b->events[i].type);
                stomped |= a->events[i].type == GameplayEventType::death;
            }
            const auto av = std::get<VideoFrame>(live.videoFrame());
            const auto bv = std::get<VideoFrame>(reference.videoFrame());
            CHECK(std::ranges::equal(av.rgba8, bv.rgba8));
            RenderScene scene;
            scene.camera = *a->camera;
            appearance.advance(*a, scene.camera);
            appearance.apply(scene, *a, *a, 1);
            CHECK(scene.meshes.size() > 64);
        }
    }
    CHECK(ticks == 106);
    CHECK(stomped);
    const auto stable = decoder.decode().value();
    auto modified = stable;
    REQUIRE(modified.graphics);
    REQUIRE(modified.graphics->tilemaps.front().tiles.front() == 0);
    modified.graphics->tilemaps.front().tiles.front() = 1;
    const auto meshCount = [&](const FrameState& state) {
        RenderScene scene;
        scene.camera = *state.camera;
        appearance.apply(scene, state, state, 1);
        return scene.meshes.size();
    };
    const auto baseline = meshCount(stable);
    CHECK(meshCount(modified) == baseline + 1);
    CHECK(meshCount(stable) == baseline);
}
}
} // namespace mrr
