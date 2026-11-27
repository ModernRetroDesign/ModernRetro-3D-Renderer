#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

#include "AresAdapter.hpp"
#include <ModernRetro3dRenderer/CartridgeSession.hpp>
#include <ModernRetro3dRenderer/FixedStep.hpp>
#include <ModernRetro3dRenderer/NesDemoDecoder.hpp>
#include <ModernRetro3dRenderer/GraphicsExtraction.hpp>
#include <ModernRetro3dRenderer/CartridgeLayout.hpp>
#include <ModernRetro3dRenderer/Profiles.hpp>

#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>
#include <iterator>

namespace mrr {
namespace {
TEST_CASE("ordinary SNES LoROM and HiROM connect upstream SRAM maps without a host bus patch") {
    // Entirely original bounded test cartridge and SPC idle program, not retail
    // boot/playability evidence. The cartridge itself writes/reads its SRAM.
    const auto root=std::filesystem::temp_directory_path()/("mrr-snes-media-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    REQUIRE(std::filesystem::create_directory(root));
    struct Cleanup {std::filesystem::path root;~Cleanup(){std::error_code ec;std::filesystem::remove(root/"ipl.rom",ec);std::filesystem::remove(root/"test.sfc",ec);std::filesystem::remove(root,ec);}}cleanup{root};
    std::array<uint8_t,64> ipl{};ipl[0]=0x2f;ipl[1]=0xfe;ipl[62]=0xc0;ipl[63]=0xff;
    {std::ofstream out(root/"ipl.rom",std::ios::binary);out.write(reinterpret_cast<const char*>(ipl.data()),ipl.size());REQUIRE(out.good());}
    for(const bool hi:{false,true})for(const unsigned prefix:{0U,512U})for(const bool capture:{false,true}){
        CAPTURE(hi);CAPTURE(prefix);CAPTURE(capture);
        std::vector<std::uint8_t> rom(hi?65536:32768,0xff);const unsigned header=hi?0xffc0:0x7fc0,entry=hi?0x8000:0;
        std::fill_n(rom.begin()+header,21,uint8_t(' '));const std::string title="MRR SRAM MAP TEST";std::copy(title.begin(),title.end(),rom.begin()+header);
        rom[header+21]=hi?0x21:0x20;rom[header+22]=2;rom[header+23]=hi?6:5;rom[header+24]=3;rom[header+25]=1;rom[header+26]=0;rom[header+27]=0;
        rom[header+28]=rom[header+29]=0xff;rom[header+30]=rom[header+31]=0;rom[header+60]=0;rom[header+61]=0x80;
        const std::array<uint8_t,25> code{0x78,0x18,0xfb,0xe2,0x20,0xa9,0x5a,0x8f,0, uint8_t(hi?0x60:0),uint8_t(hi?0x20:0x70),0xa9,0,0xaf,0,uint8_t(hi?0x60:0),uint8_t(hi?0x20:0x70),0x8f,0,0,0x7e,0x80,0xfe,0xea,0xea};
        std::copy(code.begin(),code.end(),rom.begin()+entry);if(prefix)rom.insert(rom.begin(),prefix,0);
        const auto layout=snesLayout(rom,rom.size());REQUIRE(layout);CHECK(layout->hirom==hi);CHECK(layout->ramBytes==8192);
        {std::ofstream out(root/"test.sfc",std::ios::binary);out.write(reinterpret_cast<const char*>(rom.data()),rom.size());REQUIRE(out.good());}
        AresAdapter core;REQUIRE(core.initialize()==EmulatorResult<>{});REQUIRE(core.selectSystem("snes"));REQUIRE(core.configureFirmware(root));REQUIRE(core.loadRom(root/"test.sfc")==EmulatorResult<>{});REQUIRE(core.graphicsCapture(capture));
        for(unsigned n=0;n<3;++n)REQUIRE(core.stepFrame()==EmulatorResult<>{});
        std::array<std::byte,8192> save{};REQUIRE(core.readMemory("save-ram",0,save)==EmulatorResult<>{});CHECK(save[0]==std::byte{0x5a});CHECK(std::all_of(save.begin()+1,save.end(),[](auto b){return b==std::byte{0xff};}));
        std::array<std::byte,1> readBack{};REQUIRE(core.readMemory("cpu-ram",0,readBack)==EmulatorResult<>{});CHECK(readBack[0]==std::byte{0x5a});
        const auto frame=core.frameNumber();const auto identity=core.cartridge()->sha256;
        REQUIRE(core.configureFirmware({}));CHECK(core.loadRom(root/"test.sfc")==EmulatorResult<>(EmulatorError::unsupported));CHECK(core.loadDiagnostic().find("INTEGRATION_LIMITATION")!=std::string::npos);CHECK(core.cartridge()->sha256==identity);CHECK(core.frameNumber()==frame);
        // Unsupported DSP cartridge metadata must fail before replacing this core.
        rom[header+prefix+22]=3;{std::ofstream out(root/"test.sfc",std::ios::binary);out.write(reinterpret_cast<const char*>(rom.data()),rom.size());}
        CHECK(core.loadRom(root/"test.sfc")==EmulatorResult<>(EmulatorError::unsupported));CHECK(core.loadDiagnostic().find("coprocessors")!=std::string::npos);CHECK(core.cartridge()->sha256==identity);
        // MIA may describe an extra expansion-RAM device; do not drop it silently.
        rom[header+prefix+22]=2;rom[header+prefix+26]=0x33;rom[header+prefix-3]=3;
        {std::ofstream out(root/"test.sfc",std::ios::binary);out.write(reinterpret_cast<const char*>(rom.data()),rom.size());}
        REQUIRE(core.configureFirmware(root));CHECK(core.loadRom(root/"test.sfc")==EmulatorResult<>(EmulatorError::backendFailure));CHECK(core.loadDiagnostic().find("unsupported SNES cartridge board")!=std::string::npos);
    }
}
const DecoderMemory contract{std::string(signalYardDecoderId), "cpu-ram", signalYardOffset, signalYardBytes, 1};

class CorruptTelemetry final : public ICartridgeBackend {
public:
    explicit CorruptTelemetry(const AresAdapter& real) : real_(real) {}
    EmulatorResult<> initialize() override { return EmulatorError::unsupported; }
    void shutdown() noexcept override {}
    EmulatorResult<> loadGame(std::string_view) override { return EmulatorError::unsupported; }
    EmulatorResult<> loadRom(const std::filesystem::path&) override { return EmulatorError::unsupported; }
    EmulatorResult<> unloadGame() override { return EmulatorError::unsupported; }
    EmulatorResult<> reset() override { return EmulatorError::unsupported; }
    EmulatorResult<> stepFrame(StepMode) override { return EmulatorError::unsupported; }
    EmulatorResult<> setInput(InputState) override { return EmulatorError::unsupported; }
    bool selectSystem(std::string_view) noexcept override { return false; }
    bool paused() const noexcept override { return real_.paused(); }
    const CartridgeInfo* cartridge() const noexcept override { return real_.cartridge(); }
    SystemInformation systemInformation() const noexcept override { return real_.systemInformation(); }
    EmulatorResult<std::uint64_t> frameNumber() const noexcept override { return real_.frameNumber(); }
    EmulatorResult<> readMemory(std::string_view region, std::uint64_t offset, std::span<std::byte> bytes) const override {
        const auto result = real_.readMemory(region, offset, bytes);
        if (result == EmulatorResult<>{} && region == "cpu-ram" && offset == signalYardOffset && field < bytes.size()) {
            bytes[field] = value;
        }
        return result;
    }
    std::size_t field{};
    std::byte value{};
private:
    const AresAdapter& real_;
};

struct TemporaryRom {
    std::filesystem::path path;
    explicit TemporaryRom(const std::vector<std::uint8_t>& bytes) {
        path = std::filesystem::temp_directory_path() /
            ("mrr-nes-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".rom");
        std::ofstream out(path, std::ios::binary);
        out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        REQUIRE(out.good());
    }
    ~TemporaryRom() { std::error_code ec; std::filesystem::remove(path, ec); }
};

std::vector<std::uint8_t> romBytes() {
    std::ifstream file(MRR_NES_ROM, std::ios::binary);
    REQUIRE(file.good());
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

void start(AresAdapter& nes, std::string_view system = {}) {
    REQUIRE(nes.initialize() == EmulatorResult<>{});
    REQUIRE(nes.selectSystem(system));
    REQUIRE(nes.loadRom(MRR_NES_ROM) == EmulatorResult<>{});
    REQUIRE(nes.cartridge());
    CHECK(nes.cartridge()->sha256 == signalYardSha256);
}
FrameState boot(AresAdapter& nes, NesDemoDecoder& decoder) {
    for (unsigned i = 0; i < 30; ++i) {
        REQUIRE(nes.stepFrame() == EmulatorResult<>{});
        if (auto frame = decoder.decode()) { return *frame; }
    }
    FAIL("Signal Yard did not boot: ", decoder.diagnostic());
    return {};
}

std::array<std::byte, signalYardBytes> trajectory(AresAdapter& nes, NesDemoDecoder& decoder) {
    const auto initial = boot(nes, decoder);
    REQUIRE(initial.objects.size() == 3);
    CHECK(initial.objects[0].transform.position == Vec3{1.75F, 0, 0});
    CHECK(initial.objects[0].actor->health == 3);
    CHECK(initial.objects[0].id == 1);
    CHECK(initial.objects[1].id == 2);
    CHECK(initial.objects[2].id == 3);
    CHECK(initial.sceneId == "signal-yard");
    bool jump{}, fall{}, deck{}, scrolled{}, audio{};
    unsigned pickupEvents{};
    FrameState latest;
    for (unsigned i = 0; i < 64; ++i) {
        REQUIRE(nes.setInput({.right = true, .primary = i == 24}) == EmulatorResult<>{});
        REQUIRE(nes.stepFrame() == EmulatorResult<>{});
        const auto frame = decoder.decode();
        REQUIRE_MESSAGE(frame, decoder.diagnostic(), " at host frame ", i);
        latest = *frame;
        CHECK(latest.number == initial.number + i + 1);
        const auto& player = latest.objects[0];
        jump |= player.actor->action == ActorAction::jump && player.velocity->y > 0;
        fall |= player.actor->action == ActorAction::fall && player.velocity->y < 0;
        deck |= player.actor->grounded && player.transform.position.y == 2;
        scrolled |= latest.camera->target.x > initial.camera->target.x;
        const auto sound = std::get<AudioSamples>(nes.audioSamples());
        CHECK(sound.sampleRate == 48000);
        CHECK(sound.channels == 2);
        CHECK(sound.interleaved.size() % 2 == 0);
        audio |= std::ranges::any_of(sound.interleaved, [](float sample) { return std::abs(sample) > .005F; });
        for (const auto& event : latest.events) {
            if (event.type == GameplayEventType::collectiblePickedUp) {
                ++pickupEvents;
                CHECK(event.id == 1);
                CHECK(event.object == 3);
                CHECK(event.target == 1);
                CHECK(decoder.decode()->events.front().id == event.id);
            }
        }
    }
    CHECK(jump);
    CHECK(fall);
    CHECK(deck);
    CHECK(scrolled);
    CHECK(audio);
    CHECK(latest.objects[1].transform.position.x != initial.objects[1].transform.position.x);
    CHECK(latest.objects[0].transform.position.x > 9);
    CHECK(latest.player->collectibles == 1);
    CHECK_FALSE(latest.objects[2].visible);
    CHECK(pickupEvents == 1);
    CHECK(latest.sourceFrame.value() >= 63);

    const auto video = std::get<VideoFrame>(nes.videoFrame());
    CHECK(video.width == 256);
    CHECK(video.height == 240);
    CHECK(video.rowBytes == 1024);
    CHECK(video.rgba8.size() == 245760);
    CHECK(video.boundary == VideoBoundary::rendered);
    CHECK(video.frame == latest.number);
    CHECK(video.rgba8[3] == std::byte{255});
    CHECK(video.rgba8[201 * video.rowBytes + 4 * 12 + 2] != video.rgba8[30 * video.rowBytes + 4 * 12 + 2]);
    const auto gfx = readNesGraphics(nes);
    REQUIRE(gfx);
    CHECK(gfx->frame == video.frame);
    CHECK(gfx->verticalMirroring);
        // Mapper-aware logical snapshots may own distinct spans. Mirroring is
        // a property of the mapped bytes, rather than their host addresses.
        CHECK(std::ranges::equal(gfx->nametable(0), gfx->nametable(2)));
        CHECK(std::ranges::equal(gfx->nametable(1), gfx->nametable(3)));
    CHECK(gfx->nametable(0)[21 * 32 + 10] == std::byte{2});
    CHECK(gfx->nametable(1)[21 * 32 + 10] == std::byte{0});
    CHECK(gfx->backgroundPalette(0, 10, 21) == 1);
    CHECK(gfx->colorIndex(1) == 0x11);
    CHECK(gfx->colorIndex(0x10) == gfx->colorIndex(0));
    CHECK(gfx->patternPixel(0, 1, 0, 0) == 1);
    CHECK(gfx->patternPixel(0, 1, 1, 1) == 2);
    CHECK(gfx->sprite(0)->x == 116);
    CHECK(gfx->sprite(0)->height == 8);
    CHECK(gfx->spritePixel(0, 0, 0) == 0);
    CHECK(gfx->sprite(2)->hidden);
    REQUIRE(latest.graphics->tilemaps.size() == 1);
    const auto& map = latest.graphics->tilemaps.front();
    CHECK(map.columns == 64);
    CHECK(map.rows == 30);
    CHECK(map.tiles[(29 - 21) * 64 + 10] == 2);

    std::array<std::byte, signalYardBytes> snapshot{};
    REQUIRE(nes.readMemory("cpu-ram", signalYardOffset, snapshot) == EmulatorResult<>{});
    std::cout << "Signal Yard host frame " << latest.number << ", ROM tick " << *latest.sourceFrame
              << ", player (" << latest.objects[0].transform.position.x << ", " << latest.objects[0].transform.position.y
              << "), enemy X " << latest.objects[1].transform.position.x << ", scroll "
              << std::to_integer<unsigned>(snapshot[24]) << " pixels, pickup events " << pickupEvents << '\n';
    return snapshot;
}

TEST_CASE("ares executes Signal Yard deterministically and exposes matching native memory, video and audio") {
    AresAdapter nes;
    CHECK(nes.stepFrame() == EmulatorResult<>(EmulatorError::wrongState));
    start(nes);
    NesDemoDecoder decoder(nes, contract);
    const auto first = trajectory(nes, decoder);
    REQUIRE(nes.unloadGame() == EmulatorResult<>{});
    REQUIRE(nes.loadRom(MRR_NES_ROM) == EmulatorResult<>{});
    decoder.reset();
    CHECK(trajectory(nes, decoder) == first);
    const auto before = decoder.decode()->objects[0].transform.position.x;
    REQUIRE(nes.setInput({.left = true}) == EmulatorResult<>{});
    for (unsigned i = 0; i < 3; ++i) { REQUIRE(nes.stepFrame() == EmulatorResult<>{}); }
    REQUIRE(decoder.decode());
    CHECK(decoder.decode()->objects[0].transform.position.x < before);
    CHECK(decoder.decode()->objects[0].transform.rotation.y < 0);
}

TEST_CASE("Signal Yard decoder rejects corrupt committed fields and OAM misalignment") {
    AresAdapter nes;
    start(nes);
    NesDemoDecoder good(nes, contract);
    const auto initial = boot(nes, good);
    CorruptTelemetry filtered(nes);
    NesDemoDecoder decoder(filtered, contract);
    for (const auto [field, value] : std::array{
        std::pair{4U, std::byte{2}}, std::pair{30U, std::byte{254}},
        std::pair{14U, std::byte{255}}, std::pair{9U, std::byte{29}}
    }) {
        CAPTURE(field);
        filtered.field = field;
        filtered.value = value;
        decoder.reset();
        CHECK_FALSE(decoder.decode());
        CHECK(decoder.status() == DecodeStatus::invalid);
    }
    CHECK(good.decode()->number == initial.number);
}

TEST_CASE("ares regional clock, lifecycle, frame boundaries and read bounds") {
    AresAdapter nes;
    start(nes);
    for (const auto system : nesSystems) {
        CAPTURE(system);
        REQUIRE(nes.selectSystem(system));
        REQUIRE(nes.loadRom(MRR_NES_ROM) == EmulatorResult<>{});
        const auto info = nes.systemInformation();
        CHECK(info.systemId == system);
        CHECK(supports(info.capabilities, Capability::audio | Capability::pause | Capability::singleStep));
        CHECK_FALSE(supports(info.capabilities, Capability::cartridgeRam));
        CHECK(nes.exportBattery() == EmulatorResult<std::vector<std::byte>>(EmulatorError::unsupported));
        const bool pal = system == "nes-pal";
        const auto hz = static_cast<double>(info.frameRateNumerator) / info.frameRateDenominator;
        CHECK(hz == doctest::Approx(pal ? 50.007 : 60.0985).epsilon(.00001));
        FixedStep steps(info.frameRateNumerator, info.frameRateDenominator);
        unsigned elapsed{};
        for (unsigned i = 0; i < 4; ++i) { elapsed += steps.advance(std::chrono::milliseconds(250)); }
        CHECK(elapsed == (pal ? 50 : 60));
        CHECK(std::get<VideoFrame>(nes.videoFrame()).boundary == VideoBoundary::unavailable);
        NesDemoDecoder decoder(nes, contract);
        static_cast<void>(boot(nes, decoder));
        REQUIRE(nes.stepFrame() == EmulatorResult<>{});
        const auto last = std::get<std::uint64_t>(nes.frameNumber());
        const auto video = std::get<VideoFrame>(nes.videoFrame());
        CHECK(video.rgba8[201 * video.rowBytes + 4 * 12 + 2] != video.rgba8[30 * video.rowBytes + 4 * 12 + 2]);
        REQUIRE(nes.pause() == EmulatorResult<>{});
        CHECK(nes.stepFrame() == EmulatorResult<>(EmulatorError::wrongState));
        REQUIRE(nes.stepFrame(StepMode::singleFrame) == EmulatorResult<>{});
        CHECK(nes.frameNumber() == EmulatorResult<std::uint64_t>(last + 1));
        REQUIRE(nes.resume() == EmulatorResult<>{});
        for (const auto& region : std::get<std::span<const MemoryRegion>>(nes.memoryRegions())) {
            CAPTURE(region.id);
            std::array<std::byte, 2> dest{};
            CHECK(nes.readMemory(region.id, region.size - 1, std::span(dest).first(1)) == EmulatorResult<>{});
            CHECK(nes.readMemory(region.id, region.size, {}) == EmulatorResult<>{});
            CHECK(nes.readMemory(region.id, region.size - 1, dest) == EmulatorResult<>(EmulatorError::invalidAddress));
            CHECK(nes.readMemory(region.id, UINT64_MAX, dest) == EmulatorResult<>(EmulatorError::invalidAddress));
        }
        REQUIRE(nes.reset() == EmulatorResult<>{});
        CHECK(nes.frameNumber() == EmulatorResult<std::uint64_t>(std::uint64_t{0}));
        decoder.reset();
        CHECK_FALSE(decoder.decode());
        CHECK(boot(nes, decoder).objects[0].transform.position.x == 1.75F);
    }
    REQUIRE(nes.unloadGame() == EmulatorResult<>{});
    CHECK(std::get<EmulatorError>(nes.videoFrame()) == EmulatorError::wrongState);
    nes.shutdown();
    CHECK(nes.loadRom(MRR_NES_ROM) == EmulatorResult<>(EmulatorError::wrongState));
}

TEST_CASE("cartridge identification and profile activation require the exact known ROM") {
    auto bytes = romBytes();
    REQUIRE(bytes.size() == 40976);
    CHECK(cartridgeSha256(bytes) == signalYardSha256);
    bytes.back() ^= 1;
    const TemporaryRom unknown(bytes);
    const std::array available{CartridgeBackend{"ares", "ares", AresAdapter::version(), nesSystems, CartridgeFormat::ines,
        []() -> std::unique_ptr<ICartridgeBackend> { return std::make_unique<AresAdapter>(); }}};
    CartridgeSession session(available);
    REQUIRE(session.load(unknown.path) == EmulatorResult<>{});
    REQUIRE(session.active());
    CHECK(NesDemoDecoder(*session.active(), contract).status() == DecodeStatus::incompatible);
    ProfileManager profiles(MRR_TEST_PROFILES);
    CHECK_FALSE(profiles.matchRom("nes-ntsc", "ares", session.active()->cartridge()->sha256));
    REQUIRE(session.load(MRR_NES_ROM, "ares", "nes-ntsc") == EmulatorResult<>{});
    REQUIRE(profiles.matchRom("nes-ntsc", "ares", signalYardSha256));
    CHECK_FALSE(profiles.matchRom("nes-ntsc", "sameboy", signalYardSha256));
    CHECK_FALSE(profiles.matchRom("nes-pal", "ares", signalYardSha256));
    CHECK(NesDemoDecoder(*session.active(), {"mrr-signal-yard", "cpu-ram", 0x301, 36, 1}).status() == DecodeStatus::incompatible);
    CHECK(session.load(MRR_NES_ROM, "ares", "gameboy") == EmulatorResult<>(EmulatorError::unsupported));
    AresAdapter occupied;
    REQUIRE(occupied.initialize() == EmulatorResult<>{});
    CHECK(occupied.loadRom(MRR_NES_ROM) == EmulatorResult<>(EmulatorError::backendFailure));
    CHECK(session.active()->cartridge()->sha256 == signalYardSha256);

    std::vector<std::uint8_t> ambiguous(32768);
    std::ranges::copy_n(bytes.begin(), 4, ambiguous.begin());
    ambiguous[0x14d] = 0xe7;
    const TemporaryRom dualHeader(ambiguous);
    CHECK(session.load(dualHeader.path) == EmulatorResult<>(EmulatorError::ambiguousContent));

    bytes[6] |= 0x90; // Mapper 9 remains unsupported; mapper 1 is now supported.
    const TemporaryRom unsupported(bytes);
    CHECK(session.load(unsupported.path) == EmulatorResult<>(EmulatorError::unsupported));
    CHECK(session.active()->cartridge()->sha256 == signalYardSha256);
    bytes[6] = 0;
    bytes.pop_back();
    const TemporaryRom truncated(bytes);
    CHECK(session.load(truncated.path) == EmulatorResult<>(EmulatorError::invalidContent));
    bytes.push_back(0);
    const TemporaryRom horizontal(bytes);
    REQUIRE(session.load(horizontal.path) == EmulatorResult<>{});
    REQUIRE(session.active()->stepFrame() == EmulatorResult<>{});
    const auto gfx = readNesGraphics(*session.active());
    REQUIRE(gfx);
    CHECK_FALSE(gfx->verticalMirroring);
    CHECK(std::ranges::equal(gfx->nametable(0), gfx->nametable(1)));
    CHECK(gfx->nametable(0).data() != gfx->nametable(2).data());
}

TEST_CASE("pattern and OAM helpers decode palette quadrants, flips, priority, and 8x16 tile banks") {
    NesGraphics gfx;
    gfx.ciram[960] = std::byte{0b11100100};
    CHECK(gfx.backgroundPalette(0, 0, 0) == 0);
    CHECK(gfx.backgroundPalette(0, 2, 0) == 1);
    CHECK(gfx.backgroundPalette(0, 0, 2) == 2);
    CHECK(gfx.backgroundPalette(0, 2, 2) == 3);
    gfx.ppu[5] = std::byte{16};
    gfx.oam[1] = std::byte{3};
    gfx.oam[2] = std::byte{0xe2};
    gfx.chr[4096 + 3 * 16 + 7] = std::byte{1};
    gfx.chr[4096 + 3 * 16 + 15] = std::byte{1};
    const auto sprite = gfx.sprite(0);
    REQUIRE(sprite);
    CHECK(sprite->flipX);
    CHECK(sprite->flipY);
    CHECK(sprite->behindBackground);
    CHECK(sprite->palette == 2);
    CHECK(gfx.spritePixel(0, 0, 0) == 3);
    CHECK(gfx.spritePixel(0, 7, 0) == 0);
    CHECK_FALSE(gfx.sprite(64));
}
} // namespace
} // namespace mrr

TEST_CASE("NES analysis uses captured sprite control and 8x16 tile-bank rules") {
    mrr::NesGraphics g;g.ppu[0]=std::byte{0};g.ppu[4]=std::byte{1};g.ppu[5]=std::byte{8};g.oam[1]=std::byte{7};g.oam[2]=std::byte{0xc0};
    auto f=mrr::nesGraphicsFrame(g);REQUIRE(f.sprites.size()==64);CHECK(f.sprites[0].patternBank==1);CHECK(f.sprites[0].pattern==7);CHECK(f.sprites[0].flipX);CHECK(f.sprites[0].flipY);
    g.ppu[0]=std::byte{8};g.ppu[4]=std::byte{0};f=mrr::nesGraphicsFrame(g);CHECK(f.sprites[0].patternBank==0);
    g.ppu[5]=std::byte{16};g.oam[1]=std::byte{5};f=mrr::nesGraphicsFrame(g);CHECK(f.sprites[0].patternBank==1);CHECK(f.sprites[0].pattern==4);CHECK(f.sprites[0].height==16);
}
TEST_CASE("NES complete pattern images match the established OAM sampler across banks heights and flips") {
    mrr::NesGraphics g;
    for (unsigned i = 0; i < g.chr.size(); ++i) g.chr[i] = std::byte((i * 73 + i / 16) & 255);
    for (unsigned height : {8u, 16u}) for (unsigned bank : {0u, 1u}) for (unsigned flips : {0u, 64u, 128u, 192u}) {
        g.ppu[4] = std::byte(bank); g.ppu[5] = std::byte(height);
        g.oam[1] = std::byte(5); g.oam[2] = std::byte(flips);
        const auto graphics = mrr::nesGraphicsFrame(g);
        const auto image = mrr::spritePatternImage(graphics, graphics.sprites[0]);
        REQUIRE(image);
        REQUIRE(image->indices.size() == 8 * height);
        for (unsigned y = 0; y < height; ++y) for (unsigned x = 0; x < 8; ++x)
            CHECK(image->indices[y * 8 + x] == g.spritePixel(0, x, y));
    }
}
