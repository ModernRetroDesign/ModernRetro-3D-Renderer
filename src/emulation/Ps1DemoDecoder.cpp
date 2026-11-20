#include <ModernRetro3dRenderer/Ps1Graphics.hpp>
#include <algorithm>
#include <bit>
#include <chrono>
#include <cmath>
namespace mrr {
namespace {
std::uint32_t word(std::span<const std::byte> b,unsigned i){unsigned a=i*4;return std::to_integer<unsigned>(b[a])|std::to_integer<unsigned>(b[a+1])<<8|std::to_integer<unsigned>(b[a+2])<<16|std::to_integer<unsigned>(b[a+3])<<24;}
float fixed(std::span<const std::byte> b,unsigned i,float scale=256){return float(std::bit_cast<std::int32_t>(word(b,i)))/scale;}
Vec3 vector(std::span<const std::byte> b,unsigned i){return {fixed(b,i),fixed(b,i+1),fixed(b,i+2)};}
float length(Vec3 v){return std::sqrt(dot(v,v));}
bool read(const IEmulatorBackend& core,std::string_view region,std::span<std::byte> out,unsigned offset){return std::holds_alternative<std::monostate>(core.readMemory(region,offset,out));}
}
Ps1DemoDecoder::Ps1DemoDecoder(const ICartridgeBackend& backend, const DecoderMemory& memory) : backend_(backend) {
    compatible_ = backend.cartridge() && backend.cartridge()->sha256 == ps1DemoDigest &&
        backend.systemInformation().systemId == "ps1" && memory.id == ps1DecoderId && memory.region == "cpu-ram" &&
        memory.offset == 0x1000 && memory.size == 1024 && memory.version == 1;
    reset();
}
void Ps1DemoDecoder::reset() noexcept {
    graphicsMs_=0;
    status_ = compatible_ ? DecodeStatus::waiting : DecodeStatus::incompatible;
    reason_ = compatible_ ? "Waiting for a committed PS1 frame" : "PS1 ROM hash or telemetry contract differs";
}
std::optional<FrameState> Ps1DemoDecoder::decode() const {
    if (!compatible_ || !backend_.cartridge() || backend_.cartridge()->sha256 != ps1DemoDigest) { return {}; }
    std::array<std::byte, 1024> state{};
    if (!read(backend_, "cpu-ram", state, 0x1000) || word(state, 0) != 0x3153524d || word(state, 1) != 1 ||
        !word(state, 2) || word(state, 2) != word(state, 10)) { return {}; }
    const auto start=std::chrono::steady_clock::now();
    const auto graphics = graphics_.extract(backend_);
    graphicsMs_=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    if (graphics->confidence != GraphicsConfidence::verified || graphics->gameFrame != word(state, 2)) {
        status_ = DecodeStatus::invalid; reason_ = "PS1 telemetry and completed graphics packet disagree"; return {};
    }
    if (word(state,11)!=1 || word(state,12)!=10 || length(vector(state,16)-graphics->camera->eye)>.07F ||
        length(normalized(vector(state,19)-vector(state,16),{0,0,1})-normalized(graphics->camera->target-graphics->camera->eye,{0,0,1}))>.01F || word(state,22)!=240 ||
        fixed(state,23)!=graphics->camera->nearPlane || fixed(state,24)!=graphics->camera->farPlane) {
        status_=DecodeStatus::invalid; reason_="PS1 submitted camera and independent ROM camera telemetry disagree"; return {};
    }
    FrameState frame;
    frame.number = graphics->gameFrame; frame.sourceFrame = graphics->sourceFrame;
    const auto system=backend_.systemInformation();
    frame.simulationSeconds = static_cast<double>(graphics->sourceFrame)*system.frameRateDenominator/system.frameRateNumerator;
    frame.sceneId = "ps1-demo"; frame.camera = graphics->camera; frame.geometry = graphics;
    for (unsigned i = 0; i < graphics->draws.size(); ++i) {
        const auto& draw = graphics->draws[i]; const auto at = 32 + i * 16;
        if (word(state, at) != draw.source || length(vector(state, at + 1) - draw.model.position) > .001F) {
            status_ = DecodeStatus::invalid; reason_ = "PS1 semantic telemetry and submitted object transforms disagree"; return {};
        }
        const auto type = i == 5 ? ObjectType::player : i == 6 || i == 7 ? ObjectType::enemy : i == 8 ? ObjectType::collectible : i < 5 ? ObjectType::platform : ObjectType::other;
        ObjectState object{draw.source, type, draw.model, {}, {}, word(state,at+6)!=0, {}, {}};
        object.mesh = MeshState{draw.geometry,draw.texture.empty()?std::nullopt:std::optional(draw.texture)};
        if (i >= 5 && i <= 7) {
            const auto grounded = i == 5 ? word(state, 7) != 0 : true;
            constexpr std::array actions{ActorAction::idle,ActorAction::walk,ActorAction::jump,ActorAction::fall,ActorAction::attack,ActorAction::hurt,ActorAction::death};
            constexpr std::array clips{"idle","walk","jump","fall","attack","hurt","death"};
            const auto action=i==5?std::min(word(state,15),6U):word(state,at+5)?1U:6U;
            object.actor = ActorState{i == 5 ? ActorKind::player : i==7?ActorKind::ranged:ActorKind::patrol,actions[action],
                word(state,at+5)?AiState::patrol:AiState::dead, word(state, at + 5), i == 5 ? 5U : 3U, grounded,
                i==5?fixed(state,13):0.F,draw.bounds};
            object.animation = AnimationState{clips[action],frame.simulationSeconds};
        }
        frame.objects.push_back(std::move(object));
    }
    frame.player = PlayerState{6, word(state, 7) != 0, word(state, 3)};
    auto terrain=std::make_shared<std::vector<TerrainSolid>>();
    for(unsigned i=0;i<5;++i)terrain->push_back({graphics->draws[i].bounds,i==0?TerrainKind::floor:i==4?TerrainKind::platform:TerrainKind::wall});
    frame.world=WorldState{terrain};
    if (word(state, 8) >= 2 && word(state, 8) <= 4) {
        const auto kind = word(state, 8) == 2 ? GameplayEventType::collectiblePickedUp : word(state, 8) == 3 ? GameplayEventType::melee : GameplayEventType::damage;
        frame.events.push_back({kind, 6, word(state, 9), {}, frame.objects[5].transform.position});
    }
    status_ = DecodeStatus::ready; reason_ = "PS1 gameplay and submitted geometry agree at the native video boundary";
    return frame;
}
} // namespace mrr
