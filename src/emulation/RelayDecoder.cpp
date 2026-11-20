#include <ModernRetro3dRenderer/RelayDecoder.hpp>

#include <algorithm>
#include <bit>
#include <chrono>
#include <numbers>

namespace mrr {
namespace {
Vec3 world(int x, int y, float depth = 0) {
    return {static_cast<float>(x) / 16, static_cast<float>(144 - y) / 16, depth};
}
constexpr std::array actions{ActorAction::idle, ActorAction::walk, ActorAction::jump, ActorAction::fall,
    ActorAction::land, ActorAction::hurt, ActorAction::death};
constexpr std::array clips{"idle", "walk", "jump", "fall", "land", "hurt", "death"};
}
const RelayGame* relayGame(std::string_view system) noexcept {
    const auto it = std::ranges::find(relayGames, system, &RelayGame::system);
    return it == relayGames.end() ? nullptr : &*it;
}

RelayDecoder::RelayDecoder(const ICartridgeBackend& backend, const DecoderMemory& memory) : backend_(backend) {
    const auto system = backend.systemInformation();
    const auto* game = relayGame(system.systemId);
    if (game && backend.cartridge() && backend.cartridge()->sha256 == game->digest &&
        memory.id == relayDecoderId && memory.region == "cpu-ram" && memory.offset == relayOffset &&
        memory.size == relaySize && memory.version == 1 &&
        supports(system.capabilities, Capability::workRam | Capability::videoRam | Capability::spriteMemory |
            Capability::paletteMemory | Capability::ioRegisters)) {
        graphics_ = makeGraphicsExtractor(game->system);
        if (graphics_) { game_ = game; }
    }
    reset();
}
void RelayDecoder::reset() noexcept {
    frame_.reset();
    cached_.reset();
    sequence_ = 0;
    eventId_ = 0;
    graphicsMilliseconds_ = 0;
    status_ = game_ ? DecodeStatus::waiting : DecodeStatus::incompatible;
    reason_ = game_ ? "Waiting for a committed Signal Relay frame" : "Cartridge identity, graphics, or decoder contract differs";
}
std::optional<FrameState> RelayDecoder::decode() const {
    if (!game_ || !backend_.cartridge() || backend_.cartridge()->sha256 != game_->digest) { return {}; }
    const auto number = backend_.frameNumber();
    const auto* frame = std::get_if<std::uint64_t>(&number);
    if (!frame || !*frame) { return {}; }
    if (frame_ == *frame) { return cached_; }
    frame_ = *frame;
    cached_.reset();
    const auto fail = [&](DecodeStatus status, std::string_view reason) -> std::optional<FrameState> {
        status_ = status;
        reason_ = reason;
        return {};
    };
    std::array<std::byte, relaySize> state{};
    if (!std::holds_alternative<std::monostate>(backend_.readMemory("cpu-ram", relayOffset, state))) {
        return fail(DecodeStatus::invalid, "Signal Relay RAM window missing");
    }
    const auto b = [&](unsigned i) { return graphicsByte(state, i); };
    const auto s = [&](unsigned i) { return std::bit_cast<std::int8_t>(static_cast<std::uint8_t>(b(i))); };
    const auto tick = graphicsLe(state, 8);
    if (b(0) != 'M' || b(1) != 'R' || b(2) != 'R' || b(3) != '7' || (!tick && status_ == DecodeStatus::waiting)) {
        return fail(DecodeStatus::waiting, "Waiting for a committed Signal Relay frame");
    }
    if (b(4) != 1 || b(5) != relaySize || b(6) != game_->systemCode || b(7) != 1 || tick != graphicsLe(state, 34) ||
        b(10) != 1 || b(11) < 12 || b(11) > 244 || b(12) < 90 || b(12) > 144 || std::abs(s(13)) > 2 ||
        std::abs(s(14)) > 10 || b(15) > 1 || b(16) >= actions.size() || b(17) < 1 || b(17) > 3 || b(18) > 1 ||
        b(19) != 1 || b(20) != 2 || b(21) < 152 || b(21) > 216 || b(22) != 144 || std::abs(s(23)) > 1 ||
        b(24) > 1 || b(25) >= actions.size() || b(26) != (b(11) > 96 ? b(11) - 96 : 0) || b(27) ||
        b(28) != 3 || b(29) > 1 || b(30) != 114 || b(31) != 109 || b(32) > 3) {
        return fail(DecodeStatus::invalid, "Signal Relay telemetry failed version, range, or commit validation");
    }
    const auto start = std::chrono::steady_clock::now();
    const auto graphics = graphics_->extract(backend_);
    graphicsMilliseconds_ = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    if (!graphics || graphics->number != *frame || graphics->layers.empty() || !graphics->layers[0].visible ||
        graphics->layers[0].scroll.x != static_cast<int>(b(26)) ||
        graphics->layers[0].scroll.y != static_cast<int>(b(27))) {
        return fail(DecodeStatus::invalid, "Signal Relay camera and hardware scroll disagree");
    }
    const auto getSprite = [&](unsigned slot) -> const SpritePrimitive* {
        const auto it = std::ranges::find(graphics->sprites, slot, &SpritePrimitive::slot);
        return it == graphics->sprites.end() ? nullptr : &*it;
    };
    const auto* pilot = getSprite(0);
    const auto* drone = getSprite(1);
    const auto* crystal = getSprite(2);
    const auto aligned = [&](const SpritePrimitive* sprite, unsigned x, unsigned y) {
        return sprite && !sprite->hidden && sprite->x + 4 + int(b(26)) == int(x) && sprite->y + 8 == int(y);
    };
    if (!aligned(pilot, b(11), b(12)) || (b(24) && b(21) >= b(26) + 4 && !aligned(drone, b(21), b(22))) ||
        (b(29) && b(30) >= b(26) + 4 && !aligned(crystal, b(30), b(31)))) {
        return fail(DecodeStatus::invalid, "Hardware sprite anchors and committed gameplay disagree");
    }
    FrameState out;
    const auto info = backend_.systemInformation();
    const double rate = static_cast<double>(info.frameRateNumerator) / info.frameRateDenominator;
    out.number = *frame;
    out.sourceFrame = tick;
    out.sceneId = game_->profile;
    out.simulationSeconds = static_cast<double>(*frame) / rate;
    const auto scale = static_cast<float>(rate) / 16;
    const auto actor = [&](unsigned field, unsigned velocity, int vy, unsigned action, unsigned health, bool left, bool grounded,
                           ObjectType type, ActorKind kind, const SpritePrimitive* sprite) {
        const auto feet = world(b(field + 1), b(field + 2));
        ObjectState object{b(field), type, {feet, {0, (left ? -1.F : 1.F) * std::numbers::pi_v<float> / 2, 0}},
            Vec3{s(velocity) * scale, -vy * scale, 0}, AnimationState{clips[action], out.simulationSeconds}, health > 0,
            sprite ? std::optional(SpriteState{"hardware-sprite", sprite->pattern}) : std::nullopt, {}};
        object.actor = ActorState{kind, actions[action], health ? AiState::patrol : AiState::dead, health,
            type == ObjectType::player ? 3U : 1U, grounded, {}, {feet - Vec3{.25F, 0, .25F}, feet + Vec3{.25F, .5F, .25F}}};
        return object;
    };
    out.objects.push_back(actor(10, 13, s(14), b(16), b(17), b(15) != 0, b(18) != 0, ObjectType::player, ActorKind::player, pilot));
    out.objects.push_back(actor(20, 23, 0, b(25), b(24), s(23) < 0, true, ObjectType::enemy, ActorKind::patrol, drone));
    out.objects.push_back({b(28), ObjectType::collectible, {world(b(30), b(31))}, {}, {}, b(29) != 0,
        SpriteState{"hardware-sprite", crystal ? crystal->pattern : 9U}, {}});
    out.player = PlayerState{b(10), b(18) != 0, 1U - b(29)};
    const auto center = world(b(26) + graphics->nativeWidth / 2, graphics->nativeHeight / 2);
    out.camera = CameraState{center + Vec3{0, 0, 18}, center, Projection::orthographic, .68F, graphics->nativeHeight / 16.F};
    out.graphics.emplace();
    for (std::size_t index = 0; index < graphics->layers.size(); ++index) {
        const auto& layer = graphics->layers[index];
        if (!layer.visible || layer.affine || layer.cells.size() != static_cast<size_t>(layer.rows) * layer.columns) { continue; }
        const unsigned columns = layer.columns < 64 ? layer.columns * 2 : layer.columns;
        const int backShift = index ? static_cast<int>(b(26)) - layer.scroll.x : 0;
        TilemapState map{world(4, layer.rows * 8 - 4, index ? -3.F : 0.F),
            {.5F, .5F, .5F}, columns, layer.rows, {}, {backShift / 16.F, layer.scroll.y / 16.F, 0}};
        map.tiles.reserve(columns * layer.rows);
        for (unsigned y = layer.rows; y > 0; --y) {
            for (unsigned x = 0; x < columns; ++x) {
                map.tiles.push_back(layer.cells[(y - 1) * layer.columns + x % layer.columns].pattern);
            }
        }
        out.graphics->tilemaps.push_back(std::move(map));
    }
    if (b(33) != sequence_ && b(32)) {
        eventId_ += (b(33) - sequence_) & 255;
        sequence_ = b(33);
        const auto kinds = std::array{GameplayEventType::collectiblePickedUp, GameplayEventType::death, GameplayEventType::damage};
        const auto& object = out.objects[b(32) == 1 ? 2 : b(32) == 2 ? 1 : 0];
        out.events.push_back({kinds[b(32) - 1], object.id, eventId_, b(10), object.transform.position});
    }
    status_ = DecodeStatus::ready;
    reason_ = "Signal Relay telemetry v1 and hardware agree";
    cached_ = std::move(out);
    return cached_;
}
} // namespace mrr
