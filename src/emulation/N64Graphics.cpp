#include <ModernRetro3dRenderer/N64Graphics.hpp>
#include <algorithm>
#include <bit>
#include <cmath>
#include <numbers>
#include <chrono>

namespace mrr {
namespace {
std::uint32_t word(std::span<const std::byte> data, unsigned index) {
    const auto at = index * 4;
    return (std::to_integer<unsigned>(data[at]) << 24) | (std::to_integer<unsigned>(data[at + 1]) << 16) |
        (std::to_integer<unsigned>(data[at + 2]) << 8) | std::to_integer<unsigned>(data[at + 3]);
}
float fixed(std::span<const std::byte> data, unsigned index, float scale = 256) {
    return static_cast<float>(std::bit_cast<std::int32_t>(word(data, index))) / scale;
}
Vec3 vector(std::span<const std::byte> data, unsigned index, float scale = 256) {
    return {fixed(data, index, scale), fixed(data, index + 1, scale), fixed(data, index + 2, scale)};
}
template<std::size_t N> bool read(const IEmulatorBackend& core, std::string_view region, std::array<std::byte, N>& out,
    std::uint64_t offset = 0) {
    return std::holds_alternative<std::monostate>(core.readMemory(region, offset, out));
}
float length(Vec3 v) { return std::sqrt(dot(v, v)); }
std::string signature(std::span<const std::byte> bytes) {
    std::uint64_t value = 14695981039346656037ULL;
    for (const auto b : bytes) { value = (value ^ std::to_integer<unsigned>(b)) * 1099511628211ULL; }
    return std::to_string(value);
}
float linear(float value) { return value <= .04045F ? value / 12.92F : std::pow((value + .055F) / 1.055F, 2.4F); }
class MrrMicrocode final : public IN64MicrocodeDecoder {
public:
    bool accepts(std::span<const std::byte> imem) const override {
        if (imem.size()!=4096) { return false; }
        constexpr std::array<std::uint32_t,8> expected{0x8c080010,0x8c090014,0x40884000,0x40894800,0x0000000d,0,0,0};
        for(unsigned i=0;i<1024;++i) { if(word(imem,i)!=(i<expected.size()?expected[i]:0)) { return false; } }
        return true;
    }
    std::shared_ptr<const Graphics3DFrame> decode(const IEmulatorBackend&) const override;
private:
    mutable std::string cachedTextureIdentity_;
    mutable RgbaImage cachedTexture_;
};
}
N64GraphicsExtractor::N64GraphicsExtractor(std::vector<std::shared_ptr<const IN64MicrocodeDecoder>> decoders)
    : decoders_(std::move(decoders)) { if(decoders_.empty()) { decoders_.push_back(std::make_shared<MrrMicrocode>()); } }
std::span<const Graphics3DCapability> N64GraphicsExtractor::capabilities() const noexcept {
    static constexpr std::array caps{
        Graphics3DCapability{"MRR-RSP-1 model/world geometry",GraphicsConfidence::verified,GraphicsProvenance::commandStream},
        Graphics3DCapability{"RDP screen-space triangles",GraphicsConfidence::verified,GraphicsProvenance::commandStream},
        Graphics3DCapability{"RGBA16 8x8 point-sampled texture",GraphicsConfidence::verified,GraphicsProvenance::commandStream},
        Graphics3DCapability{"F3D/F3DEX/custom microcode",GraphicsConfidence::unsupported,GraphicsProvenance::unavailable},
        Graphics3DCapability{"CI/IA/I/YUV/other texture paths",GraphicsConfidence::unsupported,GraphicsProvenance::unavailable}};
    return caps;
}
std::shared_ptr<const Graphics3DFrame> N64GraphicsExtractor::extract(const IEmulatorBackend& core) const {
    std::array<std::byte,4096> imem{};
    if(read(core,"n64-rsp-imem",imem)) {
        for(const auto& decoder:decoders_) { if(decoder && decoder->accepts(imem)) { return decoder->decode(core); } }
    }
    // Keep bounded raster diagnostics and report unsupported/unavailable world extraction.
    return MrrMicrocode{}.decode(core);
}
std::shared_ptr<const Graphics3DFrame> MrrMicrocode::decode(const IEmulatorBackend& core) const {
    auto frame = std::make_shared<Graphics3DFrame>();
    const auto number = core.frameNumber();
    if (const auto* n = std::get_if<std::uint64_t>(&number)) { frame->sourceFrame = *n; }
    std::array<std::byte, 4096> task{}, imem{};
    std::array<std::byte, 32> state{};
    frame->reason = "No completed N64 graphics packet";
    if (core.systemInformation().systemId != "n64" || !read(core, "n64-task", task) ||
        !read(core, "n64-rsp-imem", imem) || !read(core, "n64-capture-state", state)) { return frame; }
    frame->nativeWords = word(state, 1); frame->nativeTriangles = word(state, 2); frame->dropped = word(state, 3);
    if (!word(state, 0)) { frame->reason = "Graphics capture disabled; native framebuffer remains available"; return frame; }
    std::array<std::byte, 32768> commands{};
    if (frame->nativeWords > 8192 || !read(core, "n64-rdp", commands)) { frame->reason = "Native RDP capture exceeds bounds"; return frame; }
    bool textureImage{}, tile{};
    for (unsigned at = 0; at < frame->nativeWords;) {
        const auto op = word(commands, at) >> 24 & 63;
        unsigned count = op >= 8 && op <= 15 ? 8 + ((op & 4) ? 16 : 0) + ((op & 2) ? 16 : 0) + ((op & 1) ? 4 : 0) : op == 0x24 || op == 0x25 ? 4 : 2;
        if (count > frame->nativeWords - at) { frame->reason = "Truncated native RDP command"; return frame; }
        const auto first=word(commands,at),second=word(commands,at+1);
        const bool allowed=op==9||op==11||op==0x26||op==0x27||op==0x29||op==0x2d||op==0x2f||
            op==0x32||op==0x33||op==0x35||op==0x36||op==0x37||op==0x3a||op==0x3c||op==0x3d||op==0x3e||op==0x3f;
        bool supported=allowed;
        if(op==0x2f)supported=(first==0x2f300000&&second==0)||(first==0x2f000c00&&second==0x30);
        if(op==0x2d)supported=first==0x2d000000&&second==0x5003c0;
        if(op==0x3c)supported=first==0x3cffffff&&(second==0xfffdf6fb||second==0xfffcf67b);
        if(op==0x3e)supported=second==0x160000;
        if(op==0x3f)supported=first==0x3f10013f&&(second==0x100000||second==0x130000||second==0x160000);
        if(op==0x3d)supported=first==0x3d100000&&second==0x4d00;
        if(op==0x35)supported=(first==0x35100400&&second==0x8c230)||(first==0x35100000&&second==0x07000000);
        if(op==0x33)supported=first==0x33000000&&second==0x0703f400;
        if(op==0x32)supported=first==0x32000000&&second==0x1c01c;
        if(!supported)++frame->unsupportedCommands;
        if (op == 0x3d) { textureImage = word(commands, at) == 0x3d100000 && word(commands, at + 1) == 0x4d00; }
        if (op == 0x35 && (word(commands, at + 1) >> 24 & 7) == 0) { tile = word(commands, at) == 0x35100400 && word(commands, at + 1) == 0x8c230; }
        if (op >= 8 && op <= 15) {
            const auto signed14 = [](unsigned value) { return static_cast<float>(static_cast<int>(value << 18) >> 18) / 4; };
            const auto top = word(commands, at + 1), bottom = word(commands, at);
            const auto highY=signed14(top&0x3fff),lowY=signed14(bottom&0x3fff);
            const auto highX=fixed(commands,at+4,65536);
            frame->raster.push_back({CoordinateSpace::screen, GraphicsProvenance::commandStream,
                {Vec2{highX,highY},Vec2{fixed(commands,at+2,65536),signed14(top>>16&0x3fff)},
                 Vec2{highX+fixed(commands,at+5,65536)*(lowY-highY),lowY}},op,at,(op&1)!=0,(op&2)!=0,(op&4)!=0});
            if (op & 2) { ++frame->nativeTexturedTriangles; }
        }
        at += count;
    }
    constexpr std::array<std::uint32_t, 8> code{0x8c080010,0x8c090014,0x40884000,0x40894800,0x0000000d,0,0,0};
    for (unsigned i = 0; i < 1024; ++i) {
        if (word(imem, i) != (i < code.size() ? code[i] : 0)) {
            frame->confidence = GraphicsConfidence::unsupported;
            frame->reason = "Unsupported RSP microcode; captured RDP primitives have screen-space provenance";
            return frame;
        }
    }
    frame->protocol = "MRR-RSP-1";
    if (word(task, 0) != 0x4d525239 || word(task, 1) != 1 || !word(task, 2) || word(task, 3) != 10 ||
        !word(state, 5) || frame->dropped || frame->unsupportedCommands || frame->nativeWords > 8192 || !frame->nativeTriangles ||
        frame->raster.size()!=frame->nativeTriangles || word(task,27) ||
        word(task, 4) != 0x20000 || word(task, 5) != 0x20000 + frame->nativeWords * 4 || word(task, 30) != word(task, 2)) {
        frame->confidence = GraphicsConfidence::partial; frame->reason = "Task bounds, GPU availability or native submission validation failed";
        return frame;
    }
    frame->gameFrame = word(task, 2);
    CameraState camera;
    camera.eye = vector(task, 8); camera.target = vector(task, 12); camera.up = vector(task, 19, 1024);
    camera.verticalFov = 2.F * std::atan(120.F / fixed(task, 15, 1));
    camera.nearPlane = fixed(task, 25); camera.farPlane = fixed(task, 26);
    if (camera.nearPlane <= 0 || camera.farPlane <= camera.nearPlane || length(camera.eye - camera.target) < 1) {
        frame->reason = "Invalid submitted camera"; return frame;
    }
    frame->camera = camera; frame->cameraProvenance = GraphicsProvenance::commandStream;
    const auto r = vector(task, 16, 1024), u = vector(task, 19, 1024), f = vector(task, 22, 1024);
    frame->view = {r.x,u.x,-f.x,0,r.y,u.y,-f.y,0,r.z,u.z,-f.z,0,-dot(r,camera.eye),-dot(u,camera.eye),dot(f,camera.eye),1};
    auto projectionCamera = camera; projectionCamera.eye = {}; projectionCamera.target = {0,0,-1}; projectionCamera.up = {0,1,0};
    frame->projection = clipFromWorld(projectionCamera, 4.F / 3);
    frame->clip = multiply(frame->projection, frame->view);
    const auto textureBegin=std::chrono::steady_clock::now();
    frame->texture = {8, 8, std::vector<std::uint8_t>(8 * 8 * 4)};
    // A valid upload/tile remains observable when frustum culling submits no
    // textured triangles. Triangle visibility is not a texture-validity test.
    if (word(task, 6) != 0 || word(task, 7) != 0x00080008 || !textureImage || !tile) {
        ++frame->unsupportedTextures; frame->texture = {};
    } else {
        frame->textureIdentity = "n64-rgba16-8x8/" + signature(std::span(task).subspan(832 * 4, 128));
        if(cachedTextureIdentity_==frame->textureIdentity) { frame->texture=cachedTexture_; }
        else { for (unsigned i = 0; i < 64; ++i) {
            const unsigned at = 832 * 4 + i * 2;
            const auto value = (std::to_integer<unsigned>(task[at]) << 8) | std::to_integer<unsigned>(task[at + 1]);
            frame->texture.rgba[i * 4] = static_cast<std::uint8_t>(((value >> 11) & 31) * 255 / 31);
            frame->texture.rgba[i * 4 + 1] = static_cast<std::uint8_t>(((value >> 6) & 31) * 255 / 31);
            frame->texture.rgba[i * 4 + 2] = static_cast<std::uint8_t>(((value >> 1) & 31) * 255 / 31);
            frame->texture.rgba[i * 4 + 3] = (value & 1) ? 255 : 0;
        }
        cachedTextureIdentity_=frame->textureIdentity;cachedTexture_=frame->texture; }
    }
    frame->textureMilliseconds=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-textureBegin).count();
    if(frame->unsupportedTextures) {
        frame->confidence=GraphicsConfidence::partial;
        frame->reason="Required texture upload, format or tile descriptor is unsupported";
        return frame;
    }
    for (unsigned i = 0; i < 10; ++i) {
        const auto at = 32 + i * 64;
        GeometryDraw draw;
        draw.source = word(task, at);
        draw.geometry = "MRR-RSP-1/" + signature(std::span(task).subspan(900 * 4, 24 * 4)) + "/" + signature(std::span(task).subspan(800 * 4, 36));
        if (i == 9 && frame->texture.width) { draw.texture = frame->textureIdentity; draw.geometry += "/texture"; }
        draw.visible = word(task, at + 10) != 0;
        draw.model.position = vector(task, at + 2); draw.model.scale = vector(task, at + 5);
        const auto a = vector(task, at + 16), b = vector(task, at + 19);
        const auto basisX = b - a;
        draw.model.rotation.y = std::atan2(-basisX.z, basisX.x);
        const auto sx = length(basisX);
        if (draw.source != i + 1 || sx < .01F || draw.model.scale.y <= 0 || draw.model.scale.z <= 0) {
            frame->reason = "Invalid submitted object or model transform"; return frame;
        }
        const auto sn = std::sin(draw.model.rotation.y), cs = std::cos(draw.model.rotation.y);
        draw.model.scale.x = sx;
        draw.model.scale.z = length(vector(task, at + 28) - a);
        const auto color = word(task, at + 9);
        draw.material.color = {static_cast<float>(color >> 24) / 255, static_cast<float>((color >> 16) & 255) / 255,
            static_cast<float>((color >> 8) & 255) / 255};
        draw.material.color = {linear(draw.material.color.x),linear(draw.material.color.y),linear(draw.material.color.z)};
        if (!draw.texture.empty()) { draw.material.color = {1,1,1}; }
        draw.material.lighting = 0;
        draw.bounds = {a, a};
        for (unsigned j = 0; j < 8; ++j) {
            const auto local = vector(task, 900 + j * 3);
            const auto world = vector(task, at + 16 + j * 3);
            const auto x = local.x * draw.model.scale.x, z = local.z * draw.model.scale.z;
            const auto reconstructed = draw.model.position + Vec3{x * cs + z * sn, local.y * draw.model.scale.y, -x * sn + z * cs};
            frame->worldError = std::max(frame->worldError, length(world - reconstructed));
            draw.bounds.min = {std::min(draw.bounds.min.x, world.x), std::min(draw.bounds.min.y, world.y), std::min(draw.bounds.min.z, world.z)};
            draw.bounds.max = {std::max(draw.bounds.max.x, world.x), std::max(draw.bounds.max.y, world.y), std::max(draw.bounds.max.z, world.z)};
        }
        for (unsigned face = 0; face < 12; ++face) {
            std::array<Vec3, 3> positions;
            for (unsigned j = 0; j < 3; ++j) {
                const auto index = std::to_integer<unsigned>(task[800 * 4 + face * 3 + j]);
                if (index >= 8) { frame->reason = "Out-of-range submitted vertex index"; return frame; }
                positions[j] = vector(task, 900 + index * 3);
            }
            const auto normal = normalized(cross(positions[1] - positions[0], positions[2] - positions[0]), {0,1,0});
            const float light = !draw.texture.empty() ? 1.F : std::pow(face < 4 ? 180.F / 255 : face < 8 ? 1.F : 215.F / 255, 2.2F);
            for (unsigned j = 0; j < 3; ++j) {
                draw.mesh.indices.push_back(static_cast<std::uint16_t>(draw.mesh.vertices.size()));
                draw.mesh.vertices.push_back({positions[j], normal, {j == 1 ? .875F : 0.F, j == 2 ? .875F : 0.F}, {light,light,light}});
            }
        }
        frame->draws.push_back(std::move(draw));
    }
    if (frame->worldError > .04F) { frame->reason = "Submitted world vertices disagree with reconstructed model transforms"; return frame; }
    frame->confidence = GraphicsConfidence::verified;
    frame->reason = "Verified original RSP protocol, bounded DMA task, native RDP triangles and camera";
    return frame;
}
N64DemoDecoder::N64DemoDecoder(const ICartridgeBackend& backend, const DecoderMemory& memory) : backend_(backend) {
    compatible_ = backend.cartridge() && (backend.cartridge()->sha256 == n64DemoDigest || backend.cartridge()->sha256 == n64CinematicDigest) &&
        (memory.graphicsDecoder.empty()||memory.graphicsDecoder=="mrr-rsp-1")&&
        (memory.microcodeHash.empty()||memory.microcodeHash==n64MicrocodeDigest)&&
        backend.systemInformation().systemId == "n64" && memory.id == n64DecoderId && memory.region == "rdram" &&
        memory.offset == 0x1000 && memory.size == 1024 && memory.version == 1;
    reset();
}
void N64DemoDecoder::reset() noexcept {
    graphicsMs_=0;
    status_ = compatible_ ? DecodeStatus::waiting : DecodeStatus::incompatible;
    reason_ = compatible_ ? "Waiting for a committed N64 frame" : "N64 ROM hash or telemetry contract differs";
}
std::optional<FrameState> N64DemoDecoder::decode() const {
    if (!compatible_ || !backend_.cartridge() || (backend_.cartridge()->sha256 != n64DemoDigest && backend_.cartridge()->sha256 != n64CinematicDigest)) { return {}; }
    std::array<std::byte, 1024> state{};
    if (!read(backend_, "rdram", state, 0x1000) || word(state, 0) != 0x4d525239 || word(state, 1) != 1 ||
        !word(state, 2) || word(state, 2) != word(state, 10)) { return {}; }
    const auto start=std::chrono::steady_clock::now();
    const auto graphics = graphics_.extract(backend_);
    graphicsMs_=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    if (graphics->confidence != GraphicsConfidence::verified || graphics->gameFrame != word(state, 2)) {
        status_ = DecodeStatus::invalid; reason_ = "N64 telemetry and completed graphics packet disagree"; return {};
    }
    if (word(state,11)!=1 || word(state,12)!=10 || length(vector(state,16)-graphics->camera->eye)>.001F ||
        length(vector(state,19)-graphics->camera->target)>.001F || word(state,22)!=240 ||
        fixed(state,23)!=graphics->camera->nearPlane || fixed(state,24)!=graphics->camera->farPlane) {
        status_=DecodeStatus::invalid; reason_="N64 submitted camera and independent ROM camera telemetry disagree"; return {};
    }
    FrameState frame;
    frame.number = graphics->gameFrame; frame.sourceFrame = graphics->sourceFrame;
    const auto system=backend_.systemInformation();
    frame.simulationSeconds = static_cast<double>(graphics->sourceFrame)*system.frameRateDenominator/system.frameRateNumerator;
    frame.sceneId = "n64-demo"; frame.camera = graphics->camera; frame.geometry = graphics;
    for (unsigned i = 0; i < graphics->draws.size(); ++i) {
        const auto& draw = graphics->draws[i]; const auto at = 32 + i * 16;
        if (word(state, at) != draw.source || length(vector(state, at + 1) - draw.model.position) > .001F) {
            status_ = DecodeStatus::invalid; reason_ = "N64 semantic telemetry and submitted object transforms disagree"; return {};
        }
        const auto type = i == 5 ? ObjectType::player : i == 6 || i == 7 ? ObjectType::enemy : i == 8 ? ObjectType::collectible : i < 5 ? ObjectType::platform : ObjectType::other;
        ObjectState object{draw.source, type, draw.model, {}, {}, draw.visible, {}, {}};
        object.mesh = MeshState{draw.geometry,draw.texture.empty()?std::nullopt:std::optional(draw.texture)};
        if (i >= 5 && i <= 7) {
            const auto grounded = i == 5 ? word(state, 7) != 0 : true;
            constexpr std::array actions{ActorAction::idle,ActorAction::walk,ActorAction::jump,ActorAction::fall,ActorAction::attack,ActorAction::hurt,ActorAction::death};
            constexpr std::array clips{"idle","walk","jump","fall","attack","hurt","death"};
            const auto action=i==5?std::min(word(state,15),6U):word(state,at+5)?1U:6U;
            object.actor = ActorState{i == 5 ? ActorKind::player : ActorKind::patrol,actions[action],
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
    status_ = DecodeStatus::ready; reason_ = "N64 gameplay and submitted geometry agree at the native video boundary";
    return frame;
}
} // namespace mrr
