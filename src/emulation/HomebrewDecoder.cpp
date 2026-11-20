#include "HomebrewDecoder.hpp"
#include "SameBoyAdapter.hpp"

#include <bit>
#include <cmath>
#include <numbers>

namespace mrr {
namespace {
constexpr std::size_t telemetryOffset = 0x100, telemetryBytes = 36;
constexpr float pixel = 1.F / 16, originY = 128;
constexpr unsigned mapSide = 32;

bool ok(const EmulatorResult<>& result) { return std::holds_alternative<std::monostate>(result); }
unsigned byte(std::span<const std::byte> bytes, std::size_t offset) { return std::to_integer<unsigned>(bytes[offset]); }
int signedByte(std::span<const std::byte> bytes, std::size_t offset) {
    return std::bit_cast<std::int8_t>(static_cast<std::uint8_t>(byte(bytes, offset)));
}
unsigned word(std::span<const std::byte> bytes, std::size_t offset) {
    return byte(bytes, offset) | (byte(bytes, offset + 1) << 8);
}
constexpr std::array actions{ActorAction::idle, ActorAction::walk, ActorAction::jump, ActorAction::fall,
    ActorAction::land, ActorAction::hurt, ActorAction::death};
constexpr std::array clips{"idle", "walk", "jump", "fall", "land", "hurt", "death"};
} // namespace

std::span<const std::byte> GameBoyGraphics::backgroundMap() const noexcept {
    const auto offset = reg(0x40) & 8 ? 0x1c00 : 0x1800;
    return vramBytes >= 0x2000 ? std::span(vram).subspan(offset, 0x400) : std::span<const std::byte>{};
}
std::span<const std::byte> GameBoyGraphics::windowMap() const noexcept {
    const auto offset = reg(0x40) & 0x40 ? 0x1c00 : 0x1800;
    return vramBytes >= 0x2000 ? std::span(vram).subspan(offset, 0x400) : std::span<const std::byte>{};
}
std::optional<GameBoyGraphics> readGameBoyGraphics(const IEmulatorBackend& backend) {
    const auto timestamp = backend.frameNumber();
    const auto descriptors = backend.memoryRegions();
    const auto* regions = std::get_if<std::span<const MemoryRegion>>(&descriptors);
    const auto* frame = std::get_if<std::uint64_t>(&timestamp);
    if (!frame || !regions) { return {}; }
    GameBoyGraphics out;
    out.frame = *frame;
    for (const auto& region : *regions) {
        if (region.id != "vram") { continue; }
        out.vramBytes = region.size;
        out.vramBank = region.selectedBank;
        break;
    }
    if (out.vramBytes < 0x2000 || out.vramBytes > out.vram.size() ||
        !ok(backend.readMemory("vram", 0, std::span(out.vram).first(out.vramBytes))) ||
        !ok(backend.readMemory("oam", 0, out.oam)) || !ok(backend.readMemory("io", 0, out.io))) { return {}; }
    out.colorPalettes = ok(backend.readMemory("bg-palette", 0, out.bgPalette)) &&
        ok(backend.readMemory("obj-palette", 0, out.objectPalette));
    std::array<std::byte,1> mode{};
    if (ok(backend.readMemory("graphics-mode",0,mode)) && std::to_integer<unsigned>(mode[0]) <= 1)
        out.colorMode = mode[0] == std::byte{1};
    return out;
}

std::optional<GraphicsFrameState> gameBoyGraphicsFrame(const GameBoyGraphics& source) {
    if (!source.colorMode || (source.vramBytes != 0x2000 && source.vramBytes != 0x4000) ||
        (*source.colorMode && source.vramBytes != 0x4000)) return {};
    GraphicsFrameState frame;
    frame.number = source.frame;
    frame.nativeWidth = 160;
    frame.nativeHeight = 144;
    const unsigned banks = *source.colorMode ? 2 : 1;
    for (unsigned bank=0;bank<banks;++bank) {
        const auto begin=source.vram.begin()+bank*0x2000;
        frame.patterns.push_back({bank,2,TileEncoding::pairedPlanar,{begin,begin+0x1000}});
    }
    for (unsigned slot=0;slot<40;++slot) {
        SpritePrimitive p;
        p.slot=slot;
        p.x=int(byte(source.oam,slot*4+1))-8;
        p.y=int(byte(source.oam,slot*4))-16;
        p.width=8;
        p.height=(source.reg(0x40)&4) ? 16 : 8;
        p.pattern=byte(source.oam,slot*4+2) & (p.height==16 ? 0xfeU : 0xffU);
        p.patternRowStride=1;
        const auto attributes=byte(source.oam,slot*4+3);
        p.patternBank=*source.colorMode ? ((attributes>>3)&1) : 0;
        p.palette=*source.colorMode ? (attributes&7) : ((attributes>>4)&1);
        p.priority=attributes>>7;
        p.flipX=(attributes&32)!=0;
        p.flipY=(attributes&64)!=0;
        p.hidden=!(source.reg(0x40)&2) || p.y>=144 || p.y+int(p.height)<=0 || p.x>=160 || p.x+8<=0;
        frame.sprites.push_back(p);
    }
    return frame;
}

Vec3 skyDockWorld(float x, float y) { return {x * pixel, (originY - y) * pixel, 0}; }

HomebrewDecoder::HomebrewDecoder(const IEmulatorBackend& backend, std::string_view romHash, const DecoderMemory& memory)
    : backend_(backend), compatible_(romHash == skyDockSha256 && memory.id == skyDockDecoderId &&
        memory.region == "wram" && memory.offset == telemetryOffset && memory.size == telemetryBytes && memory.version == 1 &&
        supports(backend.systemInformation().capabilities, Capability::workRam | Capability::videoRam | Capability::spriteMemory)) {
    reset();
}

void HomebrewDecoder::reset() noexcept {
    lastFrame_.reset();
    cached_.reset();
    sourceEvent_ = 0;
    eventId_ = 0;
    poseRevision_ = 0;
    status_ = compatible_ ? DecodeStatus::waiting : DecodeStatus::incompatible;
    diagnostic_ = compatible_ ? "Waiting for ROM telemetry" : "ROM revision, capabilities, or decoder memory contract do not match";
}

std::optional<FrameState> HomebrewDecoder::decode() const {
    if (!compatible_) { return {}; }
    const auto index = backend_.frameNumber();
    const auto* frame = std::get_if<std::uint64_t>(&index);
    if (!frame) { return {}; }
    if (lastFrame_ == *frame) { return cached_; }
    const auto priorPlayer = cached_ && !cached_->objects.empty() ? std::optional(cached_->objects.front().transform.position) : std::nullopt;
    lastFrame_ = *frame;
    cached_.reset();
    const auto miss = [&](DecodeStatus status, std::string_view reason) -> std::optional<FrameState> {
        status_ = status;
        diagnostic_ = reason;
        return {};
    };
    std::array<std::byte, telemetryBytes> state{};
    if (!ok(backend_.readMemory("wram", telemetryOffset, state))) {
        return miss(DecodeStatus::invalid, "WRAM telemetry window is unavailable");
    }
    const auto field = [&](std::size_t i) { return byte(state, i); };
    if (field(0) != 'M' || field(1) != 'R' || field(2) != 'R' || field(3) != '5') {
        return miss(DecodeStatus::waiting, "Waiting for ROM telemetry signature");
    }
    if (field(4) != 1 || field(5) != state.size()) {
        return miss(DecodeStatus::invalid, "Unsupported telemetry version or length");
    }
    if (word(state, 6) != word(state, 30)) {
        return miss(DecodeStatus::invalid, "ROM write in progress");
    }
    if (!field(8) || field(9) < 12 || field(9) > 244 || field(10) > 128 || std::abs(signedByte(state, 11)) > 2 ||
        std::abs(signedByte(state, 12)) > 10 || field(13) > 1 || field(14) >= actions.size() || field(15) < 1 ||
        field(15) > 3 || field(16) > 1 || field(17) != 1 || !field(18) || field(18) == field(8) ||
        field(19) < 112 || field(19) > 158 || field(20) != 128 || std::abs(signedByte(state, 21)) > 1 ||
        field(22) > 1 || field(23) >= actions.size() || field(24) > 96 || field(25) > 1 || field(26) != 1 ||
        field(27) > 3 || field(32) == 0 || field(32) == field(8) || field(32) == field(18) || field(35) != 0) {
        return miss(DecodeStatus::invalid, "Telemetry contains an out-of-range field");
    }
    const auto graphics = readGameBoyGraphics(backend_);
    if (!graphics || graphics->frame != *frame || graphics->reg(0x43) != field(24)) {
        return miss(DecodeStatus::invalid, "Frame-boundary graphics and scroll snapshots disagree");
    }

    FrameState out;
    out.number = *frame;
    out.sourceFrame = word(state, 6);
    out.sceneId = "sky-dock";
    out.simulationSeconds = static_cast<double>(*frame) * gbRateDenominator / gbRateNumerator;
    const auto actor = [&](unsigned identity, ObjectType type, ActorKind kind, unsigned x, unsigned y,
                           int vx, int vy, bool facingLeft, unsigned action, unsigned health, bool grounded, bool visible) {
        const auto feet = skyDockWorld(static_cast<float>(x), static_cast<float>(y));
        const float yaw = (facingLeft ? -1.F : 1.F) * std::numbers::pi_v<float> / 2;
        constexpr float velocityUnits = pixel * static_cast<float>(gbRateNumerator) / gbRateDenominator;
        ObjectState object{identity, type, {feet, {0, yaw, 0}}, Vec3{static_cast<float>(vx) * velocityUnits, -static_cast<float>(vy) * velocityUnits, 0},
            AnimationState{clips[action], out.simulationSeconds}, visible,
            SpriteState{"gameboy-oam", byte(graphics->oam, type == ObjectType::player ? 2U : 6U)}, {}};
        object.actor = ActorState{kind, actions[action], visible ? AiState::patrol : AiState::dead, health,
            type == ObjectType::player ? 3U : 1U, grounded, 0.F, {feet - Vec3{.25F, 0, .25F}, feet + Vec3{.25F, .5F, .25F}}};
        return object;
    };
    auto pilot = actor(field(8), ObjectType::player, ActorKind::player, field(9), field(10), signedByte(state, 11),
        signedByte(state, 12), field(13) != 0, field(14), field(15), field(16) != 0, true);
    if (priorPlayer && std::abs(priorPlayer->x - pilot.transform.position.x) > 1.F) { ++poseRevision_; }
    pilot.poseRevision = poseRevision_;
    out.objects.push_back(std::move(pilot));
    out.objects.push_back(actor(field(18), ObjectType::enemy, ActorKind::patrol, field(19), field(20), signedByte(state, 21),
        0, signedByte(state, 21) < 0, field(23), field(22), true, field(22) != 0));
    out.objects.push_back({field(32), ObjectType::collectible, {skyDockWorld(static_cast<float>(field(33)),
        static_cast<float>(field(34)))}, {}, {}, field(25) != 0, SpriteState{"gameboy-oam", byte(graphics->oam, 10)}, {}});
    out.player = PlayerState{field(8), field(16) != 0, 1U - field(25)};

    const auto center = skyDockWorld(static_cast<float>(field(24) + 80), 72);
    out.camera = CameraState{center + Vec3{0, 0, 12}, center, Projection::orthographic, .70F, 9.F};
    out.graphics.emplace();
    TilemapState tiles{skyDockWorld(4, 252), {.5F, .5F, .5F}, mapSide, mapSide, {}};
    const auto map = graphics->backgroundMap();
    tiles.tiles.reserve(map.size());
    for (unsigned y = 0; y < mapSide; ++y) {
        for (unsigned x = 0; x < mapSide; ++x) {
            tiles.tiles.push_back(byte(map, (mapSide - 1 - y) * mapSide + x));
        }
    }
    out.graphics->tilemaps.push_back(std::move(tiles));
    const auto sequence = word(state, 28);
    if (sequence != sourceEvent_ && field(27)) {
        eventId_ += (sequence - sourceEvent_) & 0xffff;
        sourceEvent_ = sequence;
        const auto kind = std::array{GameplayEventType::collectiblePickedUp, GameplayEventType::death, GameplayEventType::damage}
            [field(27) - 1];
        const std::size_t object = field(27) == 1 ? 2 : field(27) == 2 ? 1 : 0;
        const auto& target = out.objects[object];
        out.events.push_back({kind, target.id, eventId_, field(8), target.transform.position});
    }
    status_ = DecodeStatus::ready;
    diagnostic_ = "Sky Dock telemetry v1";
    cached_ = std::move(out);
    return cached_;
}
} // namespace mrr
