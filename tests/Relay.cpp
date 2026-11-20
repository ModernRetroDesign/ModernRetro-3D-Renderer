#include <doctest/doctest.h>
#include "AresAdapter.hpp"
#include <ModernRetro3dRenderer/FixedStep.hpp>
#include <ModernRetro3dRenderer/RelayDecoder.hpp>
#include <ModernRetro3dRenderer/Profiles.hpp>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <tuple>

namespace mrr {
namespace {
const DecoderMemory relayContract{std::string(relayDecoderId), "cpu-ram", relayOffset, relaySize, 1};
TEST_CASE("ares 2D graphics observation on/off preserves native execution memory video audio and inputs") {
    const auto digest = [](std::span<const std::byte> bytes) {
        std::uint64_t h = 14695981039346656037ULL;
        for (auto b : bytes) h = (h ^ std::to_integer<unsigned>(b)) * 1099511628211ULL;
        return h;
    };
    const auto check = [&](const std::filesystem::path& path, std::string_view system) {
        using Frame = std::tuple<std::uint64_t,std::uint64_t,std::uint64_t,std::uint64_t>;
        const auto run = [&](bool capture) {
            AresAdapter core;
            REQUIRE(core.initialize() == EmulatorResult<>{});
            REQUIRE(core.selectSystem(system));
            REQUIRE(core.loadRom(path) == EmulatorResult<>{});
            REQUIRE(core.graphicsCapture(capture));
            // SNES initializes unused WRAM randomly. Let the original fixture
            // initialize itself, then compare its declared state and outputs.
            if(system=="snes") for(unsigned i=0;i<64;++i)
                REQUIRE(core.stepFrame()==EmulatorResult<>{});
            const auto regions = std::get<std::span<const MemoryRegion>>(core.memoryRegions());
            const auto ram = std::ranges::find(regions, std::string_view("cpu-ram"), &MemoryRegion::id);
            REQUIRE(ram != regions.end());
            std::vector<std::byte> bytes(ram->size);
            std::vector<Frame> frames;
            std::vector<std::uint64_t> fullRam;
            for (unsigned i = 0; i < 96; ++i) {
                REQUIRE(core.setInput({.left=i>=64,.right=i<56,.primary=i==24,.secondary=i==48}) == EmulatorResult<>{});
                REQUIRE(core.stepFrame() == EmulatorResult<>{});
                const auto memory = core.readMemory("cpu-ram",0,bytes);
                // Some cores publish video before the first snapshot boundary.
                REQUIRE((memory == EmulatorResult<>{} || memory == EmulatorResult<>(EmulatorError::wrongState)));
                const auto video = std::get<VideoFrame>(core.videoFrame());
                const auto audio = std::get<AudioSamples>(core.audioSamples());
                const auto number = std::get<std::uint64_t>(core.frameNumber());
                CHECK(number == i + 1 + (system=="snes" ? 64 : 0));
                fullRam.push_back(memory == EmulatorResult<>{} ? digest(bytes) : 0);
                std::array<std::byte,relaySize> state{};
                if(system=="snes") {
                    REQUIRE(core.readMemory("cpu-ram",relayOffset,state)==EmulatorResult<>{});
                    REQUIRE(state[0]==std::byte{'M'});
                }
                frames.emplace_back(number,system=="snes" ? digest(state) : fullRam.back(),
                                    digest(video.rgba8),digest(std::as_bytes(audio.interleaved)));
            }
            std::array<std::byte,1> graphics{};
            const auto graphicsId = system == "nes-ntsc" ? "chr-rom" : "vram";
            CHECK((core.readMemory(graphicsId,0,graphics) == EmulatorResult<>{}) == capture);
            const auto frame = core.frameNumber();
            REQUIRE(core.graphicsCapture(!capture));
            CHECK(core.frameNumber() == frame); // Observation changes never step the emulator.
            if (capture) CHECK(core.readMemory(graphicsId,0,graphics) == EmulatorResult<>(EmulatorError::unsupported));
            return std::pair{frames,fullRam};
        };
        const auto [on,onRam] = run(true);
        const auto [off,offRam] = run(false);
        REQUIRE(on.size() == 96);
        for(unsigned i=0;i<on.size();++i) if(on[i]!=off[i]) {
            INFO("first difference frame " << i+1 << ": RAM " << (std::get<1>(on[i])!=std::get<1>(off[i]))
                 << ", video " << (std::get<2>(on[i])!=std::get<2>(off[i]))
                 << ", audio " << (std::get<3>(on[i])!=std::get<3>(off[i])));
            CHECK(on[i]==off[i]); break;
        }
        CHECK(on == off);
        REQUIRE(std::get<1>(on.back()) != 0);
        CHECK(std::get<1>(on.front()) != std::get<1>(on.back()));
        unsigned ramDifferences{};
        for(unsigned i=0;i<onRam.size();++i) ramDifferences+=onRam[i]!=offRam[i];
        std::cout << "Observation authority " << system << ": 96 input/frame, snapshot availability, "
                  << (system=="snes" ? "initialized fixture state after 64 native warmup frames" : "available full CPU RAM")
                  << ", video and audio compared; full RAM differs in " << ramDifferences << "/96 frames\n";
    };
    check(MRR_NES_ROM,"nes-ntsc");
    for (const auto& game : relayGames) {
        CAPTURE(game.system);
        check(std::filesystem::path(MRR_RELAY_DIR)/game.rom,game.system);
    }
}

FrameState boot(AresAdapter& adapter, RelayDecoder& decoder) {
    for (int i = 0; i < 120; ++i) {
        REQUIRE(adapter.stepFrame() == EmulatorResult<>{});
        if (const auto frame = decoder.decode()) { return *frame; }
    }
    FAIL("ROM did not reach a decoded frame: ", decoder.diagnostic());
    return {};
}

std::array<std::byte, relaySize> replay(AresAdapter& adapter, RelayDecoder& decoder, const RelayGame& game) {
    const auto start = boot(adapter, decoder);
    REQUIRE(start.player);
    REQUIRE(start.graphics);
    CHECK(start.objects[0].id == 1);
    CHECK(start.objects[1].id == 2);
    CHECK(start.objects[0].transform.position == Vec3{1.75F, 0, 0});
    CHECK(start.player->grounded);
    bool jumping{}, falling{}, onDeck{}, cameraMoves{}, sfx{};
    unsigned pickups{};
    FrameState last;
    for (unsigned i = 0; i < 64; ++i) {
        REQUIRE(adapter.setInput({.right = true, .primary = i == 24}) == EmulatorResult<>{});
        REQUIRE(adapter.stepFrame() == EmulatorResult<>{});
        const auto frame = decoder.decode();
        REQUIRE_MESSAGE(frame, decoder.diagnostic(), " at input frame ", i);
        last = *frame;
        CHECK(last.number == start.number + i + 1);
        const auto& pilot = last.objects[0];
        jumping |= pilot.actor->action == ActorAction::jump && pilot.velocity->y > 0;
        falling |= pilot.actor->action == ActorAction::fall && pilot.velocity->y < 0;
        onDeck |= last.player->grounded && pilot.transform.position.y == 2;
        cameraMoves |= last.camera->target.x > start.camera->target.x;
        const auto audio = std::get<AudioSamples>(adapter.audioSamples());
        CHECK(audio.channels == 2);
        CHECK(audio.sampleRate == 48000);
        sfx |= std::ranges::any_of(audio.interleaved, [](float value) { return std::abs(value) > .02F; });
        for (const auto& event : last.events) {
            CHECK(event.type == GameplayEventType::collectiblePickedUp);
            CHECK(event.id == 1);
            ++pickups;
        }
    }
    CHECK(jumping);
    CHECK(falling);
    CHECK(onDeck);
    CHECK(cameraMoves);
    if (game.system != "snes") { CHECK(sfx); }
    CHECK(pickups == 1);
    CHECK(last.player->collectibles == 1);
    CHECK_FALSE(last.objects[2].visible);
    CHECK(last.objects[1].transform.position.x != start.objects[1].transform.position.x);
    CHECK(last.objects[0].transform.position.x > 9);
    const auto liveVideo = std::get<VideoFrame>(adapter.videoFrame());
    const auto graphics = makeGraphicsExtractor(game.system)->extract(adapter);
    REQUIRE(graphics);
    CHECK(graphics->number == liveVideo.frame);
    CHECK(graphics->nativeWidth == liveVideo.width);
    CHECK(liveVideo.rowBytes == liveVideo.width * 4);
    CHECK(liveVideo.rgba8[3] == std::byte{255});
    REQUIRE(liveVideo.height > 145);
    const auto floorRow = liveVideo.rgba8.subspan(145 * liveVideo.rowBytes, liveVideo.rowBytes);
    const auto darkRow = liveVideo.rgba8.subspan(30 * liveVideo.rowBytes, liveVideo.rowBytes);
    unsigned floorPixels{}, skyPixels{};
    for (unsigned x = 0; x < liveVideo.width; ++x) {
        const auto offset = x * 4;
        const auto colored = [offset](auto row) {
            return row[offset] != std::byte{} || row[offset+1] != std::byte{} || row[offset+2] != std::byte{};
        };
        floorPixels += colored(floorRow);
        skyPixels += colored(darkRow);
    }
    CHECK(floorPixels > skyPixels + liveVideo.width / 2);
    REQUIRE_FALSE(graphics->patterns.empty());
    const auto floor = graphics->patterns[0].pixels(1);
    REQUIRE(floor);
    CHECK((*floor)[0] == 1);
    REQUIRE_FALSE(last.graphics->tilemaps.empty());
    CHECK(last.graphics->tilemaps[0].tiles[(last.graphics->tilemaps[0].rows - 15) *
        last.graphics->tilemaps[0].columns + 10] == 2);
    if (game.system == "genesis") {
        REQUIRE(last.graphics->tilemaps.size() == 2);
        CHECK(last.graphics->tilemaps[1].tiles == start.graphics->tilemaps[1].tiles);
        CHECK(last.graphics->tilemaps[1].scrollOffset.x > start.graphics->tilemaps[1].scrollOffset.x);
    }

    std::array<std::byte, relaySize> snapshot{};
    REQUIRE(adapter.readMemory("cpu-ram", relayOffset, snapshot) == EmulatorResult<>{});
    std::cout << game.system << " frame " << last.number << ", ROM tick " << *last.sourceFrame
              << ", player " << graphicsByte(snapshot, 11) << ',' << graphicsByte(snapshot, 12)
              << ", enemy " << graphicsByte(snapshot, 21) << ", scroll " << graphicsByte(snapshot, 26)
              << ", pickup " << pickups << '\n';
    return snapshot;
}

TEST_CASE("Signal Relay runs on each registered native ares core") {
    ProfileManager profiles(MRR_TEST_PROFILES);
    for (const auto& game : relayGames) {
        CAPTURE(game.system);
        AresAdapter adapter;
        REQUIRE(adapter.initialize() == EmulatorResult<>{});
        const auto image = std::filesystem::path(MRR_RELAY_DIR) / game.rom;
        REQUIRE(adapter.loadRom(image) == EmulatorResult<>{});
        REQUIRE(adapter.cartridge()->sha256 == game.digest);
        REQUIRE(profiles.matchRom(game.system, "ares", game.digest));
        CHECK_FALSE(profiles.matchRom(game.system, "sameboy", game.digest));
        RelayDecoder decoder(adapter, relayContract);
        CHECK(decoder.status() == DecodeStatus::waiting);
        const auto trace = replay(adapter, decoder, game);
        const auto info = adapter.systemInformation();
        const auto rate = static_cast<double>(info.frameRateNumerator) / info.frameRateDenominator;
        CHECK(rate > 58);
        CHECK(rate < 61);
        const auto scheduled = [&](unsigned intervals) {
            FixedStep clock(info.frameRateNumerator, info.frameRateDenominator);
            const auto interval = std::chrono::nanoseconds(std::chrono::seconds(1)) / intervals;
            unsigned ticks{};
            for (unsigned i = 0; i < intervals; ++i) { ticks += clock.advance(interval); }
            return ticks;
        };
        CHECK(scheduled(5) == scheduled(125));
        CHECK(scheduled(5) == static_cast<unsigned>(rate));
        REQUIRE(adapter.pause() == EmulatorResult<>{});
        const auto paused = std::get<std::uint64_t>(adapter.frameNumber());
        CHECK(adapter.stepFrame() == EmulatorResult<>(EmulatorError::wrongState));
        REQUIRE(adapter.stepFrame(StepMode::singleFrame) == EmulatorResult<>{});
        CHECK(std::get<std::uint64_t>(adapter.frameNumber()) == paused + 1);
        REQUIRE(adapter.resume() == EmulatorResult<>{});
        for (const auto& region : std::get<std::span<const MemoryRegion>>(adapter.memoryRegions())) {
            CAPTURE(region.id);
            std::array<std::byte, 1> byte{};
            CHECK(adapter.readMemory(region.id, region.size - 1, byte) == EmulatorResult<>{});
            CHECK(adapter.readMemory(region.id, region.size, byte) == EmulatorResult<>(EmulatorError::invalidAddress));
        }
        REQUIRE(adapter.reset() == EmulatorResult<>{});
        decoder.reset();
        CHECK(boot(adapter, decoder).objects[0].transform.position.x == 1.75F);
        REQUIRE(adapter.unloadGame() == EmulatorResult<>{});
        REQUIRE(adapter.loadRom(image) == EmulatorResult<>{});
        decoder.reset();
        CHECK(replay(adapter, decoder, game) == trace);
        adapter.shutdown();
        CHECK(adapter.stepFrame() == EmulatorResult<>(EmulatorError::wrongState));
    }
}

TEST_CASE("ares switches models in the same adapter and preserves a live cartridge on format rejection") {
    AresAdapter adapter;
    REQUIRE(adapter.initialize() == EmulatorResult<>{});
    const auto root = std::filesystem::path(MRR_RELAY_DIR);
    const std::array variants{"mark-iii", "mega-drive", "super-famicom", "gba"};
    for (std::size_t i = 0; i < variants.size(); ++i) {
        CAPTURE(variants[i]);
        REQUIRE(adapter.selectSystem(variants[i]));
        REQUIRE(adapter.loadRom(root / relayGames[i].rom) == EmulatorResult<>{});
        CHECK(adapter.systemInformation().systemId == variants[i]);
        for (int frame = 0; frame < 8; ++frame) { REQUIRE(adapter.stepFrame() == EmulatorResult<>{}); }
        REQUIRE(std::holds_alternative<VideoFrame>(adapter.videoFrame()));
        std::array<std::byte, 4> signature{};
        REQUIRE(adapter.readMemory("cpu-ram", relayOffset, signature) == EmulatorResult<>{});
        CHECK(signature == std::array{std::byte{'M'}, std::byte{'R'}, std::byte{'R'}, std::byte{'7'}});
        CHECK(adapter.readMemory("absent-region", 0, signature) == EmulatorResult<>(EmulatorError::unsupported));
        const auto before = adapter.frameNumber();
        const auto incompatible = relayGames[(i + 1) % variants.size()].rom;
        CHECK(adapter.loadRom(root / incompatible) == EmulatorResult<>(EmulatorError::invalidContent));
        CHECK(adapter.cartridge()->sha256 == relayGames[i].digest);
        CHECK(adapter.frameNumber() == before);
    }
}

TEST_CASE("Master System extraction decodes real Mode 4 priority, flips and palette") {
    const auto& game = relayGames.front();
    AresAdapter adapter;
    REQUIRE(adapter.initialize() == EmulatorResult<>{});
    REQUIRE(adapter.loadRom(std::filesystem::path(MRR_RELAY_DIR) / game.rom) == EmulatorResult<>{});
    RelayDecoder decoder(adapter, relayContract);
    static_cast<void>(boot(adapter, decoder));
    auto frame = makeGraphicsExtractor("master-system")->extract(adapter);
    REQUIRE(frame);
    CHECK(frame->displayMode == 8);
    CHECK(frame->nativeWidth == 256);
    CHECK(frame->nativeHeight == 192);
    REQUIRE(frame->layers.size() == 1);
    const auto& beacon = frame->layers[0].cells[9 * 32 + 25];
    CHECK(beacon.pattern == 4);
    CHECK(beacon.flipX);
    CHECK(beacon.priority == 1);
    CHECK(frame->palettes[0].colors[7] == PaletteColor{255, 255, 255, 255});
    REQUIRE(frame->sprites.size() == 3);
    CHECK(frame->sprites[0].x == 24);
    CHECK(frame->sprites[0].y == 136);
    CHECK(frame->sprites[0].pattern == 5);
}

TEST_CASE("Genesis graphics retain separate planes, window and linked sprites") {
    const auto& game = *relayGame("genesis");
    AresAdapter adapter;
    REQUIRE(adapter.initialize() == EmulatorResult<>{});
    REQUIRE(adapter.loadRom(std::filesystem::path(MRR_RELAY_DIR) / game.rom) == EmulatorResult<>{});
    RelayDecoder decoder(adapter, relayContract);
    static_cast<void>(boot(adapter, decoder));
    REQUIRE(adapter.setInput({.right = true}) == EmulatorResult<>{});
    for (unsigned i = 0; i < 42; ++i) { REQUIRE(adapter.stepFrame() == EmulatorResult<>{}); }
    const auto frame = makeGraphicsExtractor("genesis")->extract(adapter);
    REQUIRE(frame);
    CHECK(frame->displayMode == 5);
    CHECK(frame->nativeWidth == 320);
    CHECK(frame->nativeHeight == 224);
    REQUIRE(frame->layers.size() == 3);
    CHECK(frame->layers[0].name == "Plane A");
    CHECK(frame->layers[1].name == "Plane B");
    CHECK(frame->layers[1].scroll.x == frame->layers[0].scroll.x / 2);
    CHECK(frame->layers[0].scroll.x > 0);
    CHECK(frame->layers[1].cells[7 * 64 + 5].pattern == 3);
    CHECK_FALSE(frame->layers[2].visible);
    CHECK(frame->layers[2].window.has_value());
    CHECK(frame->layers[0].cells[9 * 64 + 25].flipX);
    CHECK(frame->layers[0].cells[9 * 64 + 25].priority == 1);
    CHECK(frame->palettes[0].colors[7] == PaletteColor{255,255,255,255});
    REQUIRE(frame->sprites.size() == 3);
    CHECK(frame->sprites[0].next == 1);
    CHECK(frame->sprites[1].next == 2);
    CHECK_FALSE(frame->sprites[2].next);
    CHECK(frame->sprites[0].priority == 1);
}

TEST_CASE("SNES Mode 1 extraction reads planar backgrounds, CGRAM and both OAM tables") {
    const auto& game = *relayGame("snes");
    AresAdapter adapter;
    REQUIRE(adapter.initialize() == EmulatorResult<>{});
    REQUIRE(adapter.loadRom(std::filesystem::path(MRR_RELAY_DIR) / game.rom) == EmulatorResult<>{});
    RelayDecoder decoder(adapter, relayContract);
    static_cast<void>(boot(adapter, decoder));
    const auto frame = makeGraphicsExtractor("snes")->extract(adapter);
    REQUIRE(frame);
    CHECK(frame->displayMode == 1);
    CHECK(frame->nativeWidth == 256);
    CHECK(frame->nativeHeight == 224);
    REQUIRE(frame->layers.size() == 3);
    CHECK(frame->layers[0].name == "BG1");
    CHECK(frame->layers[1].name == "BG2");
    CHECK_FALSE(frame->layers[2].visible);
    const auto& beacon = frame->layers[0].cells[9 * 32 + 25];
    CHECK(beacon.flipX);
    CHECK(beacon.priority == 1);
    CHECK(frame->palettes[0].colors[7] == PaletteColor{255, 255, 255, 255});
    REQUIRE(frame->sprites.size() == 128);
    CHECK(frame->sprites[0].x == 24);
    CHECK(frame->sprites[0].y == 136);
    CHECK(frame->sprites[0].priority == 3);
    CHECK(frame->sprites[4].hidden);
}

TEST_CASE("SNES Mode 7 diagnostic exposes signed affine parameters and an indexed tile map") {
    AresAdapter adapter;
    REQUIRE(adapter.initialize() == EmulatorResult<>{});
    REQUIRE(adapter.loadRom(std::filesystem::path(MRR_RELAY_DIR) / "mode7.sfc") == EmulatorResult<>{});
    RelayDecoder decoder(adapter, relayContract);
    CHECK(decoder.status() == DecodeStatus::incompatible);
    const auto extractor = makeGraphicsExtractor("snes");
    std::optional<GraphicsFrameState> frame;
    for (unsigned i = 0; i < 30; ++i) {
        REQUIRE(adapter.stepFrame() == EmulatorResult<>{});
        auto observation = extractor->extract(adapter);
        if (observation && observation->displayMode == 7 && !observation->layers.empty() &&
            observation->layers.front().visible) {
            frame = std::move(observation);
            break;
        }
    }
    REQUIRE(frame);
    const auto& background = frame->layers.front();
    REQUIRE(background.affine);
    const auto& affine = *background.affine;
    CHECK(background.columns == 128);
    CHECK(background.rows == 128);
    CHECK(background.scroll.x == 8);
    CHECK(background.scroll.y == -8);
    CHECK(affine.a == 256);
    CHECK(affine.b == -32);
    CHECK(affine.c == 16);
    CHECK(affine.d == 256);
    CHECK(affine.referenceX == 64);
    CHECK(affine.referenceY == 32);
    REQUIRE_FALSE(background.cells.empty());
    CHECK(background.cells.front().pattern == 1);
    REQUIRE_FALSE(frame->patterns.empty());
    const auto tile = frame->patterns.front().pixels(1);
    REQUIRE(tile);
    CHECK(tile->front() == 2);
    CHECK(frame->palettes.front().colors[2] == PaletteColor{0,255,0,255});
    REQUIRE(adapter.stepFrame() == EmulatorResult<>{});
    const auto video = std::get<VideoFrame>(adapter.videoFrame());
    const auto pixel = video.rgba8.subspan(110 * video.rowBytes + 128 * 4, 4);
    CHECK(pixel[1] > pixel[0]);
    CHECK(pixel[1] > pixel[2]);
}

TEST_CASE("GBA observes text and affine backgrounds, affine OBJ, and Mode 3 pixels") {
    const auto& game = *relayGame("gba");
    AresAdapter adapter;
    REQUIRE(adapter.initialize() == EmulatorResult<>{});
    REQUIRE(adapter.loadRom(std::filesystem::path(MRR_RELAY_DIR) / game.rom) == EmulatorResult<>{});
    RelayDecoder decoder(adapter, relayContract);
    static_cast<void>(boot(adapter, decoder));
    const auto extractor = makeGraphicsExtractor("gba");
    const auto initial = extractor->extract(adapter);
    REQUIRE(initial);
    CHECK(initial->nativeWidth == 240);
    CHECK(initial->nativeHeight == 160);
    CHECK(initial->displayMode == 1);
    REQUIRE(initial->layers.size() == 2);
    CHECK(initial->layers[0].name == "BG0");
    CHECK(initial->layers[0].cells[9 * 32 + 25].flipX);
    CHECK(initial->layers[0].priority == 1);
    CHECK(initial->layers[1].name == "BG2");
    CHECK(initial->layers[1].wrap);
    REQUIRE(initial->layers[1].affine);
    CHECK(initial->layers[1].affine->a == 256);
    CHECK(initial->layers[1].affine->b == -24);
    CHECK(initial->layers[1].affine->c == 16);
    REQUIRE(initial->sprites.size() >= 4);
    REQUIRE(initial->sprites[3].affine);
    CHECK(initial->sprites[3].affine->b == 48);
    CHECK(initial->sprites[3].affine->c == -48);
    CHECK(initial->sprites[4].hidden);
    CHECK(initial->palettes[0].colors[7] == PaletteColor{255,255,255,255});

    REQUIRE(adapter.setInput({.select = true}) == EmulatorResult<>{});
    std::optional<GraphicsFrameState> bitmap;
    // A bare-metal CPU fill spans several native frames before the display is enabled.
    for (int i = 0; i < 30; ++i) {
        REQUIRE(adapter.stepFrame() == EmulatorResult<>{});
        auto graphics = extractor->extract(adapter);
        if (graphics && !graphics->bitmaps.empty()) { bitmap = std::move(graphics); break; }
    }
    REQUIRE(bitmap);
    CHECK(bitmap->displayMode == 3);
    const auto& surface = bitmap->bitmaps.front();
    CHECK(surface.width == 240);
    CHECK(surface.height == 160);
    REQUIRE(surface.pixels.size() == 240 * 160);
    CHECK(surface.pixels[0] == PaletteColor{255,0,0,255});
    CHECK(surface.pixels[120] == PaletteColor{0,255,0,255});
    CHECK(surface.pixels[239] == PaletteColor{0,0,255,255});
    CHECK_FALSE(decoder.decode());
    REQUIRE(adapter.stepFrame() == EmulatorResult<>{});
    const auto video = std::get<VideoFrame>(adapter.videoFrame());
    for (unsigned channel = 0; channel < 3; ++channel) {
        const auto x = 40 + 80 * channel;
        const auto pixel = video.rgba8.subspan(80 * video.rowBytes + x * 4, 4);
        CHECK(pixel[channel] > pixel[(channel + 1) % 3]);
        CHECK(pixel[channel] > pixel[(channel + 2) % 3]);
    }
    REQUIRE(adapter.setInput({}) == EmulatorResult<>{});
    const auto resumed = boot(adapter, decoder);
    CHECK(resumed.objects[0].transform.position == Vec3{1.75F, 0, 0});
}
} // namespace
} // namespace mrr
