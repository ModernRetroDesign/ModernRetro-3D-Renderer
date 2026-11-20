#include <ModernRetro3dRenderer/NesDemoDecoder.hpp>
#include <ModernRetro3dRenderer/NesGraphics.hpp>

#include <bit>
#include <cmath>
#include <numbers>

namespace mrr {
namespace {
constexpr float pixel = 1.F / 16;
Vec3 world(float x, float y) { return {x * pixel, (200 - y) * pixel, 0}; }
constexpr std::array actions{ActorAction::idle, ActorAction::walk, ActorAction::jump, ActorAction::fall,
    ActorAction::land, ActorAction::hurt, ActorAction::death};
constexpr std::array clips{"idle", "walk", "jump", "fall", "land", "hurt", "death"};
}

NesDemoDecoder::NesDemoDecoder(const ICartridgeBackend& backend, const DecoderMemory& memory)
    : backend_(backend), compatible_(backend.cartridge() && (backend.cartridge()->sha256 == signalYardSha256 || backend.cartridge()->sha256 == signalYardCompositeSha256) &&
        memory.id == signalYardDecoderId && memory.region == "cpu-ram" && memory.offset == signalYardOffset &&
        memory.size == signalYardBytes && memory.version == 1 &&
        supports(backend.systemInformation().capabilities, Capability::workRam | Capability::videoRam | Capability::spriteMemory)) {
    reset();
}
void NesDemoDecoder::reset() noexcept {
    lastFrame_.reset();
    cached_.reset();
    sourceEvent_ = poseRevision_ = 0;
    eventId_ = 0;
    status_ = compatible_ ? DecodeStatus::waiting : DecodeStatus::incompatible;
    diagnostic_ = compatible_ ? "Waiting for Signal Yard telemetry" : "ROM identity or decoder memory contract differs";
}
std::optional<FrameState> NesDemoDecoder::decode() const {
    if (!compatible_ || !backend_.cartridge() || (backend_.cartridge()->sha256 != signalYardSha256 && backend_.cartridge()->sha256 != signalYardCompositeSha256)) { return {}; }
    const auto index = backend_.frameNumber();
    const auto* frame = std::get_if<std::uint64_t>(&index);
    if (!frame || !*frame) { return {}; }
    if (lastFrame_ == *frame) { return cached_; }
    const auto priorPlayer = cached_ ? std::optional(cached_->objects.front().transform.position) : std::nullopt;
    lastFrame_ = *frame;
    cached_.reset();
    const auto fail = [&](DecodeStatus status, std::string_view diagnostic) -> std::optional<FrameState> {
        status_ = status;
        diagnostic_ = diagnostic;
        return {};
    };
    std::array<std::byte, signalYardBytes> ram{};
    if (!std::holds_alternative<std::monostate>(backend_.readMemory("cpu-ram", signalYardOffset, ram))) {
        return fail(DecodeStatus::invalid, "CPU RAM snapshot unavailable");
    }
    const auto b = [&](std::size_t i) { return std::to_integer<unsigned>(ram[i]); };
    const auto s = [&](std::size_t i) { return std::bit_cast<std::int8_t>(static_cast<std::uint8_t>(b(i))); };
    const auto u16 = [&](std::size_t i) { return b(i) | (b(i + 1) << 8); };
    const auto graphics = readNesGraphics(backend_);
    if (b(0) != 'M' || b(1) != 'R' || b(2) != 'R' || b(3) != '6' ||
        (status_ == DecodeStatus::waiting && !u16(6)) || (graphics && graphics->reg(6) != 3)) {
        return fail(DecodeStatus::waiting, "Waiting for a rendered Signal Yard frame");
    }
    if (b(4) != 1 || b(5) != ram.size() || u16(6) != u16(30)) {
        return fail(DecodeStatus::invalid, "Telemetry version, size, or commit counter differs");
    }
    if (b(8) != 1 || b(9) < 12 || b(9) > 244 || b(10) < 140 || b(10) > 200 ||
        std::abs(s(11)) > 2 || std::abs(s(12)) > 10 || b(13) > 1 || b(14) >= actions.size() ||
        b(15) < 1 || b(15) > 3 || b(16) > 1 || b(17) != 1 || b(18) != 2 || b(19) < 151 || b(19) > 215 ||
        b(20) != 200 || std::abs(s(21)) > 1 || b(22) > 1 || b(23) >= actions.size() ||
        b(24) != (b(9) > 120 ? b(9) - 120 : 0) || b(25) > 1 || b(26) != 1 || b(27) > 3 ||
        b(32) != 3 || b(33) != 114 || b(34) != 165 || b(35) != 0) {
        return fail(DecodeStatus::invalid, "Signal Yard telemetry field is out of range");
    }
    if (!graphics || graphics->frame != *frame || !graphics->verticalMirroring) {
        return fail(DecodeStatus::invalid, "Matching vertical-mirrored PPU snapshot unavailable");
    }
    const auto pilot = *graphics->sprite(0), patrol = *graphics->sprite(1), pickup = *graphics->sprite(2);
    const bool pickupOnScreen = b(25) && b(24) <= b(33) - 4;
    const unsigned latchedX = (graphics->reg(0) & 31) * 8 + graphics->reg(2);
    if (latchedX != b(24) || pilot.x + b(24) + 4 != b(9) || pilot.y + 8 != b(10) || pilot.flipX != (b(13) != 0) ||
        patrol.hidden == (b(22) != 0) || (!patrol.hidden &&
            (patrol.x + b(24) + 4 != b(19) || patrol.y + 8 != b(20) || patrol.flipX != (s(21) < 0))) ||
        pickup.hidden == pickupOnScreen || (pickupOnScreen && (pickup.x + b(24) + 4 != b(33) || pickup.y + 8 != b(34)))) {
        return fail(DecodeStatus::invalid, "Rendered OAM and committed telemetry disagree");
    }

    FrameState out;
    const auto system = backend_.systemInformation();
    const double rate = static_cast<double>(system.frameRateNumerator) / system.frameRateDenominator;
    const float speed = pixel * static_cast<float>(rate);
    out.number = *frame;
    out.sourceFrame = u16(6);
    out.sceneId = "signal-yard";
    out.simulationSeconds = static_cast<double>(*frame) / rate;
    const auto actor = [&](ObjectId id, unsigned slot, ActorKind kind, ObjectType type, Vec3 feet,
                           int vx, int vy, bool left, unsigned action, unsigned health, bool grounded) {
        ObjectState result{id, type, {feet, {0, (left ? -1.F : 1.F) * std::numbers::pi_v<float> / 2, 0}},
            Vec3{static_cast<float>(vx) * speed, -static_cast<float>(vy) * speed, 0},
            AnimationState{clips[action], out.simulationSeconds}, health > 0, SpriteState{"nes-oam", slot}, {}};
        result.actor = ActorState{kind, actions[action], health ? AiState::patrol : AiState::dead, health,
            type == ObjectType::player ? 3U : 1U, grounded, {}, {feet - Vec3{.25F, 0, .25F}, feet + Vec3{.25F, .5F, .25F}}};
        return result;
    };
    const auto at = [&](std::size_t field) { return world(static_cast<float>(b(field)), static_cast<float>(b(field + 1))); };
    auto player = actor(b(8), pilot.tile, ActorKind::player, ObjectType::player, at(9),
        s(11), s(12), b(13) != 0, b(14), b(15), b(16) != 0);
    if (priorPlayer && std::abs(priorPlayer->x - player.transform.position.x) > 1.F) { ++poseRevision_; }
    player.poseRevision = poseRevision_;
    out.objects.push_back(std::move(player));
    out.objects.push_back(actor(b(18), patrol.tile, ActorKind::patrol, ObjectType::enemy, at(19),
        s(21), 0, s(21) < 0, b(23), b(22), true));
    out.objects.push_back({b(32), ObjectType::collectible, {at(33)}, {}, {}, b(25) != 0, SpriteState{"nes-oam", 9}, {}});
    out.player = PlayerState{b(8), b(16) != 0, 1U - b(25)};

    const auto center = world(static_cast<float>(b(24) + nesWidth / 2), static_cast<float>(b(35) + nesHeight / 2));
    out.camera = CameraState{center + Vec3{0, 0, 21}, center, Projection::orthographic, .68F, 15.F};
    TilemapState map{world(4, 236), {.5F, .5F, .5F}, 64, 30, {}};
    map.tiles.reserve(map.columns * map.rows);
    const auto left = graphics->nametable(0), right = graphics->nametable(1);
    for (unsigned row = map.rows; row > 0; --row) {
        for (const auto table : {left, right}) {
            for (auto cell : table.subspan((row - 1) * 32, 32)) { map.tiles.push_back(std::to_integer<unsigned>(cell)); }
        }
    }
    out.graphics.emplace().tilemaps.push_back(std::move(map));
    const unsigned sequence = u16(28);
    if (sequence != sourceEvent_ && b(27)) {
        eventId_ += (sequence - sourceEvent_) & 0xffff;
        sourceEvent_ = sequence;
        const auto kind = std::array{GameplayEventType::collectiblePickedUp, GameplayEventType::death, GameplayEventType::damage}[b(27) - 1];
        const auto& object = out.objects[b(27) == 1 ? 2 : b(27) == 2 ? 1 : 0];
        out.events.push_back({kind, object.id, eventId_, b(8), object.transform.position});
    }
    status_ = DecodeStatus::ready;
    diagnostic_ = "Signal Yard telemetry v1";
    cached_ = std::move(out);
    return cached_;
}
} // namespace mrr
