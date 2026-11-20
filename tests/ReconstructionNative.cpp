// SPDX-License-Identifier: MIT
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>
#include <ModernRetro3dRenderer/ProceduralReconstruction.hpp>
#include <ModernRetro3dRenderer/NesDemoDecoder.hpp>
#include <ModernRetro3dRenderer/NesGraphics.hpp>
#include <ModernRetro3dRenderer/RelayDecoder.hpp>
#include <ModernRetro3dRenderer/N64Graphics.hpp>
#include <ModernRetro3dRenderer/Ps1Graphics.hpp>
#include "AresAdapter.hpp"
#include <algorithm>
#include <chrono>
#include <iostream>
#ifdef MRR_RECONSTRUCTION_GB_ROM
#include "SameBoyAdapter.hpp"
#include "HomebrewDecoder.hpp"
#endif

using namespace mrr;
using namespace mrr::reconstruction;
namespace {
bool ok(const EmulatorResult<> &result) {
    return std::holds_alternative<std::monostate>(result);
}
analysis::Context context(const ICartridgeBackend &core) {
    return {"ares", std::string(core.systemInformation().systemId), core.cartridge()->sha256,
            std::string(AresAdapter::version()), "original reconstruction fixtures"};
}
GraphicsFrameState nesFrame(const ICartridgeBackend &core) {
    const auto hardware = readNesGraphics(core);
    REQUIRE(hardware);
    GraphicsFrameState frame;
    frame.number = hardware->frame;
    frame.nativeWidth = 256;
    frame.nativeHeight = 240;
    for (unsigned bank = 0; bank < 2; ++bank)
        frame.patterns.push_back({bank,
                                  2,
                                  TileEncoding::nesPlanar,
                                  {hardware->chr.begin() + bank * 4096, hardware->chr.begin() + (bank + 1) * 4096}});
    for (unsigned slot = 0; slot < 64; ++slot) {
        const auto sprite = hardware->sprite(slot);
        if (!sprite)
            continue;
        SpritePrimitive p;
        p.slot = slot;
        p.x = int(sprite->x);
        p.y = int(sprite->y);
        p.width = 8;
        p.height = sprite->height;
        p.pattern = sprite->tile;
        p.patternBank = (hardware->reg(0) & 8) ? 1 : 0;
        p.palette = sprite->palette;
        p.priority = sprite->behindBackground ? 1 : 0;
        p.hidden = sprite->hidden;
        frame.sprites.push_back(p);
    }
    return frame;
}
} // namespace
#ifndef MRR_RECONSTRUCTION_ONLY_3D
TEST_CASE("Real original NES composite sprite candidates are generated before oracle identity is consulted") {
    AresAdapter core;
    REQUIRE(ok(core.initialize()));
    REQUIRE(core.selectSystem("nes-ntsc"));
    REQUIRE(ok(core.loadRom(MRR_COMPOSITE_ROM)));
    DecoderMemory memory{std::string(signalYardDecoderId), "cpu-ram", signalYardOffset, signalYardBytes, 1};
    NesDemoDecoder decoder(core, memory);
    for (unsigned i = 0; i < 80; ++i)
        REQUIRE(ok(core.stepFrame()));
    std::vector<Observation> history;
    for (unsigned frame = 0; frame < 8; ++frame) {
        REQUIRE(ok(core.setInput({.right = frame >= 4})));
        REQUIRE(ok(core.stepFrame()));
        const auto raw = nesFrame(core);
        history.push_back(observe2D(context(core), raw));
    }
    const auto begin = std::chrono::steady_clock::now();
    const auto groups = groupSprites(history);
    const auto milliseconds =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count();
    unsigned composites{}, falsePositives{};
    // These known memberships are deliberately introduced only after candidates.
    const std::vector<std::string> player{"sprite/0", "sprite/3", "sprite/4", "sprite/5"},
        enemy{"sprite/1", "sprite/6", "sprite/7", "sprite/8"};
    for (const auto &group : groups)
        if (group.members.size() > 1) {
            if (group.members == player || group.members == enemy)
                ++composites;
            else
                ++falsePositives;
            CHECK_FALSE(group.ambiguous);
        }
    CHECK(composites == 2);
    CHECK(falsePositives == 0);
    const auto decoded = decoder.decode();
    INFO(decoder.diagnostic());
    REQUIRE(decoded);
    CHECK(decoded->graphics);
    VisualTracker tracker;
    for (const auto &observation : history)
        tracker.update(observation, groupSprites(std::span(&observation, 1)));
    CHECK_FALSE(tracker.tracks().empty());
    std::cout << "NES native composites: true " << composites << "/2; false " << falsePositives << "; grouping CPU ms "
              << milliseconds << "; graphics-only fixture SHA " << core.cartridge()->sha256 << '\n';
}
TEST_CASE("The same accepted rule pack reconstructs real NES and held-out Master System layouts") {
    RulePack pack;
    pack.id = "original-stone-validation";
    pack.author = "Project";
    EnvironmentRule r;
    r.id = "stone";
    r.tiles = {1};
    r.category = TileCategory::ground;
    r.evidence.author = "Developer";
    r.evidence.notes = "Reviewed original homebrew ground tile after suggestions";
    r.evidence.status = Status::accepted;
    r.depth = 2;
    pack.rules.push_back(r);
    pack = parseRulePack(serializeRulePack(pack));
    AresAdapter core;
    REQUIRE(ok(core.initialize()));
    REQUIRE(core.selectSystem("nes-ntsc"));
    REQUIRE(ok(core.loadRom(MRR_COMPOSITE_ROM)));
    DecoderMemory nesMemory{std::string(signalYardDecoderId), "cpu-ram", signalYardOffset, signalYardBytes, 1};
    NesDemoDecoder nes(core, nesMemory);
    for (unsigned i = 0; i < 80; ++i)
        REQUIRE(ok(core.stepFrame()));
    const auto first = nes.decode();
    REQUIRE(first);
    auto observation = observe2D(context(core), nesFrame(core), &*first);
    const auto suggestions = classifyTiles(observation);
    CHECK_FALSE(suggestions.empty());
    SceneReconstructor engine;
    const auto a = engine.update(observation, pack);
    CHECK_FALSE(a.modules.empty());
    CHECK(std::ranges::all_of(a.modules, [](const auto &m) { return m.evidence.status == Status::accepted; }));
    REQUIRE(core.selectSystem("master-system"));
    REQUIRE(ok(core.loadRom(std::filesystem::path(MRR_RECONSTRUCTION_RELAY_DIR) / "relay.sms")));
    DecoderMemory memory{std::string(relayDecoderId), "cpu-ram", 0x100, 36, 1};
    RelayDecoder sms(core, memory);
    for (unsigned i = 0; i < 80; ++i)
        REQUIRE(ok(core.stepFrame()));
    const auto second = sms.decode();
    INFO(sms.diagnostic());
    REQUIRE(second);
    const auto raw = makeGraphicsExtractor("master-system")->extract(core);
    REQUIRE(raw);
    auto heldOut = observe2D(context(core), *raw, &*second);
    const auto b = engine.update(heldOut, pack);
    CHECK_FALSE(b.modules.empty());
    CHECK(b.rebuilt > 0);
    CHECK(b.unknown > 0);
    std::cout << "Reusable pack: NES " << a.modules.size() << " modules; held-out SMS " << b.modules.size()
              << " modules; unmatched cells " << b.unknown << '\n';
}
TEST_CASE("Shared reconstruction observations consume each supported real tile-console graphics adapter") {
    for (const auto &game : relayGames) {
        AresAdapter core;
        REQUIRE(ok(core.initialize()));
        REQUIRE(core.selectSystem(game.system));
        REQUIRE(ok(core.loadRom(std::filesystem::path(MRR_RECONSTRUCTION_RELAY_DIR) / game.rom)));
        RelayDecoder decoder(core, {std::string(relayDecoderId), "cpu-ram", relayOffset, relaySize, 1});
        for (unsigned i = 0; i < 80; ++i)
            REQUIRE(ok(core.stepFrame()));
        const auto decoded = decoder.decode();
        REQUIRE(decoded);
        const auto raw = makeGraphicsExtractor(game.system)->extract(core);
        REQUIRE(raw);
        const auto observation = observe2D(context(core), *raw, &*decoded);
        CHECK_FALSE(observation.maps.empty());
        CHECK_FALSE(observation.sprites.empty());
        const auto groups = groupSprites(std::span(&observation, 1));
        CHECK_FALSE(groups.empty());
        CHECK_FALSE(classifyTiles(observation).empty());
        CHECK(observationBytes(observation) < Budget{}.bytes);
        std::cout << game.system << " raw sprites " << observation.sprites.size() << " / unreviewed groups "
                  << groups.size() << " / observation bytes " << observationBytes(observation) << '\n';
    }
}
#ifdef MRR_RECONSTRUCTION_GB_ROM
TEST_CASE("SameBoy reconstruction captures real Game Boy hardware graphics without inferred gameplay IDs") {
    SameBoyAdapter core;
    REQUIRE(ok(core.initialize()));
    REQUIRE(ok(core.loadRom(MRR_RECONSTRUCTION_GB_ROM)));
    for (unsigned i = 0; i < 100; ++i)
        REQUIRE(ok(core.stepFrame()));
    const auto graphics = readGameBoyGraphics(core);
    REQUIRE(graphics);
    GraphicsFrameState raw;
    raw.number = graphics->frame;
    raw.nativeWidth = 160;
    raw.nativeHeight = 144;
    raw.patterns.push_back({0, 2, TileEncoding::pairedPlanar, {graphics->vram.begin(), graphics->vram.begin() + 4096}});
    for (unsigned i = 0; i < 40; ++i) {
        SpritePrimitive p;
        p.slot = i;
        p.x = int(std::to_integer<unsigned>(graphics->oam[i * 4 + 1])) - 8;
        p.y = int(std::to_integer<unsigned>(graphics->oam[i * 4])) - 16;
        p.width = p.height = 8;
        p.pattern = std::to_integer<unsigned>(graphics->oam[i * 4 + 2]);
        p.hidden = p.y + 8 <= 0 || p.y >= 144 || p.x + 8 <= 0 || p.x >= 160;
        raw.sprites.push_back(p);
    }
    const auto o = observe2D({"sameboy", "gameboy", core.cartridge()->sha256, "pinned", "original"}, raw);
    CHECK_FALSE(o.sprites.empty());
    CHECK_FALSE(groupSprites(std::span(&o, 1)).empty());
    CHECK(std::ranges::none_of(o.sprites, [](const auto &s) { return s.verifiedObject.has_value(); }));
}
#endif
#else
TEST_CASE("Real 3D observations retain repeated-shape and motion evidence without worldifying raw PS1 screen data") {
#ifdef MRR_RECONSTRUCTION_N64_ROM
    const std::string system = "n64";
    const std::filesystem::path path = MRR_RECONSTRUCTION_N64_ROM;
#else
    const std::string system = "ps1";
    const std::filesystem::path path = MRR_RECONSTRUCTION_PS1_ROM;
#endif
    AresAdapter core;
    REQUIRE(ok(core.initialize()));
    REQUIRE(core.selectSystem(system));
    REQUIRE(ok(core.loadRom(path)));
    std::vector<Observation> history;
    for (unsigned i = 0; i < 80; ++i)
        REQUIRE(ok(core.stepFrame()));
    for (unsigned i = 0; i < 4; ++i) {
        REQUIRE(ok(core.setInput({.right = true})));
        REQUIRE(ok(core.stepFrame()));
        Observation o;
        o.context = context(core);
        o.frame = std::get<std::uint64_t>(core.frameNumber());
#ifdef MRR_RECONSTRUCTION_N64_ROM
        o.geometry = N64GraphicsExtractor{}.extract(core);
#else
        o.geometry = Ps1GraphicsExtractor{}.extract(core);
#endif
        REQUIRE(o.geometry);
        REQUIRE(o.geometry->confidence == GraphicsConfidence::verified);
        history.push_back(o);
    }
    const auto begin = std::chrono::steady_clock::now();
    const auto clusters = clusterGeometry(history);
    const auto ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count();
    CHECK_FALSE(clusters.empty());
    const auto supported =
        std::ranges::count_if(clusters, [](const auto &c) { return c.space == CoordinateSpace::world; });
    const auto moving = std::ranges::count_if(clusters, [](const auto &c) { return c.movingObserved; });
    CHECK(supported >= 10);
    CHECK(moving >= 1);
    for (const auto &c : clusters)
        if (c.space == CoordinateSpace::screen)
            CHECK(c.evidence.status == Status::unsupported);
    std::cout << system << " native geometry components " << supported << "; moving " << moving
              << "; clustering CPU ms " << ms << '\n';
}
#endif
