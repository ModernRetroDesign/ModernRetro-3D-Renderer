#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>
#include "AresAdapter.hpp"
#include <ModernRetro3dRenderer/N64Graphics.hpp>
#include <ModernRetro3dRenderer/CartridgeSession.hpp>
#include <chrono>
#include <cmath>
#include <algorithm>
#include <iostream>
#include <fstream>
#include <filesystem>

using namespace mrr;
TEST_CASE("retail N64 byte orders are detected and missing firmware preserves the active demo"){
    for(const auto signature:{std::array<std::uint8_t,4>{0x80,0x37,0x12,0x40},{0x37,0x80,0x40,0x12},{0x40,0x12,0x37,0x80}}){
        const auto detected=classifyCartridge(signature,8*1024*1024,CartridgeFormat::n64);REQUIRE(std::holds_alternative<CartridgeFormat>(detected));CHECK(std::get<CartridgeFormat>(detected)==CartridgeFormat::n64);CHECK(std::holds_alternative<EmulatorError>(classifyCartridge(signature,65*1024*1024,CartridgeFormat::n64)));}
    AresAdapter core;REQUIRE(core.initialize()==EmulatorResult<>{});REQUIRE(core.loadRom(MRR_N64_ROM)==EmulatorResult<>{});
    const auto original=core.cartridge()->sha256;const auto frame=core.frameNumber();
    const auto file=std::filesystem::temp_directory_path()/("mrr-n64-loader-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())+".z64");
    struct Cleanup{std::filesystem::path file;~Cleanup(){std::error_code ec;std::filesystem::remove(file,ec);}}cleanup{file};
    std::vector<char> bytes(4096);bytes[0]=char(0x80);bytes[1]=0x37;bytes[2]=0x12;bytes[3]=0x40;bytes[0x3e]='E';{std::ofstream out(file,std::ios::binary);out.write(bytes.data(),bytes.size());REQUIRE(out.good());}
    CHECK(core.loadRom(file)==EmulatorResult<>{EmulatorError::unsupported});CHECK(core.loadDiagnostic().find("INTEGRATION_LIMITATION")!=std::string::npos);CHECK(core.loadDiagnostic().find("pif.ntsc.rom")!=std::string::npos);CHECK(core.cartridge()->sha256==original);CHECK(core.frameNumber()==frame);
}
namespace {
bool ok(const EmulatorResult<>& result) { return std::holds_alternative<std::monostate>(result); }
std::optional<FrameState> boot(AresAdapter& core, N64DemoDecoder& decoder) {
    for (unsigned i = 0; i < 48; ++i) {
        REQUIRE(ok(core.stepFrame()));
        if (auto frame = decoder.decode()) { return frame; }
    }
    const auto graphics = N64GraphicsExtractor{}.extract(core);
    INFO(graphics->reason << "; words=" << graphics->nativeWords << "; triangles=" << graphics->nativeTriangles << "; error=" << graphics->worldError);
    CHECK(decoder.status() == DecodeStatus::ready);
    return {};
}
FrameState advance(AresAdapter& core,N64DemoDecoder& decoder,const FrameState& previous,InputState input){
    REQUIRE(ok(core.setInput(input)));
    for(unsigned i=0;i<8;++i){REQUIRE(ok(core.stepFrame()));if(auto next=decoder.decode();next&&next->number!=previous.number)return *next;}
    FAIL("N64 game did not commit a new frame");return {};
}
std::uint64_t digest(std::span<const std::byte> bytes) {
    std::uint64_t value = 14695981039346656037ULL;
    for (const auto b : bytes) { value = (value ^ std::to_integer<unsigned>(b)) * 1099511628211ULL; }
    return value;
}
class FaultView final : public IEmulatorBackend {
public:
    explicit FaultView(AresAdapter& core):core_(core){}
    std::string region; std::uint64_t offset{}; std::byte value{0xff};
    EmulatorResult<> initialize() override{return EmulatorError::unsupported;}
    void shutdown() noexcept override{}
    EmulatorResult<> loadGame(std::string_view) override{return EmulatorError::unsupported;}
    EmulatorResult<> unloadGame() override{return EmulatorError::unsupported;}
    EmulatorResult<> reset() override{return EmulatorError::unsupported;}
    EmulatorResult<> stepFrame(StepMode) override{return EmulatorError::unsupported;}
    EmulatorResult<> setInput(InputState) override{return EmulatorError::unsupported;}
    SystemInformation systemInformation() const noexcept override{return core_.systemInformation();}
    EmulatorResult<std::uint64_t> frameNumber() const noexcept override{return core_.frameNumber();}
    EmulatorResult<> readMemory(std::string_view id,std::uint64_t at,std::span<std::byte> out) const override{
        const auto result=core_.readMemory(id,at,out);
        if(ok(result)&&id==region&&offset>=at&&offset-at<out.size())out[static_cast<std::size_t>(offset-at)]=value;
        return result;
    }
private:AresAdapter& core_;
};
}
TEST_CASE("N64 game, RSP task, RDP geometry and native video share a committed frame") {
    AresAdapter core;
    REQUIRE(ok(core.initialize())); REQUIRE(core.selectSystem("n64")); REQUIRE(ok(core.loadRom(MRR_N64_ROM)));
    REQUIRE(core.cartridge()->sha256 == n64DemoDigest);
    N64DemoDecoder decoder(core, {std::string(n64DecoderId), "rdram", 4096, 1024, 1});
    auto initial = boot(core, decoder); REQUIRE(initial);
    REQUIRE(initial->geometry); CHECK(initial->geometry->draws.size() == 10);
    CHECK(initial->geometry->nativeTriangles > 20); CHECK(initial->geometry->worldError < .04F);
    CHECK(initial->geometry->texture.width == 8);
    CHECK(initial->geometry->nativeTexturedTriangles>0);CHECK(initial->geometry->unsupportedCommands==0);
    std::vector<Vec2> projected;
    for(const auto& draw:initial->geometry->draws)for(const auto& vertex:draw.mesh.vertices){
        auto p=vertex.position;const auto sn=std::sin(draw.model.rotation.y),cs=std::cos(draw.model.rotation.y);
        p={p.x*draw.model.scale.x,p.y*draw.model.scale.y,p.z*draw.model.scale.z};
        p=draw.model.position+Vec3{p.x*cs+p.z*sn,p.y,-p.x*sn+p.z*cs};
        if(const auto ndc=projectToNdc(initial->geometry->clip,p))projected.push_back({160*(ndc->x+1),120*(ndc->y+1)});
    }
    float maxPixelError{};
    unsigned interiorVertices{};
    for(const auto& triangle:initial->geometry->raster)for(const auto p:triangle.edgeAnchors){
        if(p.x<=2||p.x>=318||p.y<=2||p.y>=238)continue; // Frustum intersections are newly generated vertices.
        ++interiorVertices;
        float closest=1000000;
        for(const auto q:projected)closest=std::min(closest,std::hypot(p.x-q.x,p.y-q.y));
        maxPixelError=std::max(maxPixelError,closest);
    }
    INFO("Maximum submitted screen-vertex error "<<maxPixelError);
    CHECK(interiorVertices>30);
    CHECK(maxPixelError<2.F);
    std::cout<<"N64 native triangle/source projection maximum error "<<maxPixelError<<" pixels\n";
    const auto video = std::get<VideoFrame>(core.videoFrame());
    CHECK(video.width == 320); CHECK(video.height == 240); CHECK(video.frame == initial->sourceFrame);
    const auto first = initial->objects[5].transform.position;
    REQUIRE(ok(core.setInput({.analogX=.65F, .analogY=.35F})));
    for (unsigned i = 0; i < 12; ++i) { REQUIRE(ok(core.stepFrame())); }
    auto moving = decoder.decode(); REQUIRE(moving);
    CHECK(moving->objects[5].transform.position.x > first.x);
    CHECK(moving->objects[5].transform.position.z < first.z);
    REQUIRE(ok(core.setInput({.primary=true, .cameraRight=true})));
    auto jumping = decoder.decode();
    for(unsigned i=0;i<4 && (!jumping || jumping->number==moving->number);++i){REQUIRE(ok(core.stepFrame()));jumping=decoder.decode();}
    REQUIRE(jumping);
    CHECK(jumping->objects[5].transform.position.y > moving->objects[5].transform.position.y);
    CHECK(jumping->camera->eye != moving->camera->eye);
    REQUIRE(ok(core.pause())); CHECK(core.stepFrame() == EmulatorResult<>(EmulatorError::wrongState));
    REQUIRE(ok(core.stepFrame(StepMode::singleFrame))); REQUIRE(ok(core.resume()));
    std::array<std::byte,8> bytes{};
    CHECK(core.readMemory("rdram",4194304-4,bytes) == EmulatorResult<>(EmulatorError::invalidAddress));
    const auto held = *moving->geometry;
    REQUIRE(ok(core.reset())); decoder.reset(); auto restarted = boot(core, decoder); REQUIRE(restarted);
    CHECK(restarted->objects[5].transform.position == first);
    CHECK(held.draws[5].model.position != restarted->objects[5].transform.position);
}
TEST_CASE("N64 capture preserves ROM state, pixels, input and frame timing") {
    struct Result { std::vector<std::uint64_t> state, video; double ms{}; };
    const auto run = [](bool capture) {
        AresAdapter core; Result result;
        REQUIRE(ok(core.initialize())); REQUIRE(ok(core.loadRom(MRR_N64_ROM))); REQUIRE(core.graphicsCapture(capture));
        const auto begin = std::chrono::steady_clock::now();
        for (unsigned i=0;i<64;++i) {
            REQUIRE(ok(core.setInput({.primary=i==30,.analogX=i>20?.6F:0,.cameraLeft=i>35&&i<45})));
            REQUIRE(ok(core.stepFrame()));
            std::array<std::byte,1024> state{};
            if (ok(core.readMemory("rdram",4096,state))) {
                result.state.push_back(digest(state));
                result.video.push_back(digest(std::get<VideoFrame>(core.videoFrame()).rgba8));
            }
        }
        result.ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();
        if (!capture) { CHECK(N64GraphicsExtractor{}.extract(core)->confidence == GraphicsConfidence::unavailable); }
        return result;
    };
    const auto on=run(true),off=run(false);
    REQUIRE(on.state.size()>30); CHECK(on.state==off.state); CHECK(on.video==off.video);
    std::cout << "N64 capture-on total ms " << on.ms << ", off " << off.ms << ", observed frames " << on.state.size() << '\n';
}
TEST_CASE("Malformed captures reject reconstruction while native emulation remains readable") {
    AresAdapter core;REQUIRE(ok(core.initialize()));REQUIRE(ok(core.loadRom(MRR_N64_ROM)));
    N64DemoDecoder decoder(core,{std::string(n64DecoderId),"rdram",4096,1024,1});REQUIRE(boot(core,decoder));
    const auto pixels=digest(std::get<VideoFrame>(core.videoFrame()).rgba8);
    FaultView fault(core);
    for(const auto& [region,offset]:std::array<std::pair<std::string_view,unsigned>,5>{{
        {"n64-rsp-imem",0},{"n64-capture-state",4},{"n64-task",15},{"n64-task",24},{"n64-rdp",0}}}){
        fault.region=region;fault.offset=offset;
        const auto frame=N64GraphicsExtractor{}.extract(fault);
        CHECK(frame->confidence!=GraphicsConfidence::verified);CHECK(frame->draws.empty());
        CHECK(digest(std::get<VideoFrame>(core.videoFrame()).rgba8)==pixels);
    }
}
TEST_CASE("Unrecognized executable RSP image preserves native pixels and rejects semantic replacements") {
    std::ifstream file(MRR_N64_ROM,std::ios::binary);
    std::vector<std::uint8_t> rom((std::istreambuf_iterator<char>(file)),{});
    const std::array<std::uint8_t,8> prefix{0x8c,0x08,0,0x10,0x8c,0x09,0,0x14};
    const auto found=std::search(rom.begin(),rom.end(),prefix.begin(),prefix.end());REQUIRE(found!=rom.end());
    const auto address=static_cast<std::size_t>(found-rom.begin());
    REQUIRE(address+32<=rom.size());rom[address+31]=1; // Unexecuted padding after BREAK, still part of the uploaded image.
    const auto path=std::filesystem::current_path()/"n64-unsupported-microcode-fixture.z64";
    struct Cleanup{std::filesystem::path path;~Cleanup(){std::error_code ec;std::filesystem::remove(path,ec);}} cleanup{path};
    {std::ofstream output(path,std::ios::binary);output.write(reinterpret_cast<const char*>(rom.data()),static_cast<std::streamsize>(rom.size()));REQUIRE(output.good());}
    const auto run=[&](const std::filesystem::path& image,bool unknown){
        AresAdapter core;REQUIRE(ok(core.initialize()));REQUIRE(ok(core.loadRom(image)));
        for(unsigned i=0;i<48;++i)REQUIRE(ok(core.stepFrame()));
        const auto graphics=N64GraphicsExtractor{}.extract(core);
        if(unknown){CHECK(graphics->confidence==GraphicsConfidence::unsupported);CHECK(graphics->draws.empty());CHECK_FALSE(graphics->camera);CHECK_FALSE(graphics->raster.empty());}
        else CHECK(graphics->confidence==GraphicsConfidence::verified);
        if(unknown){N64DemoDecoder decoder(core,{std::string(n64DecoderId),"rdram",4096,1024,1});CHECK(decoder.status()==DecodeStatus::incompatible);CHECK_FALSE(decoder.decode());}
        return digest(std::get<VideoFrame>(core.videoFrame()).rgba8);
    };
    CHECK(run(path,true)==run(MRR_N64_ROM,false));
}
TEST_CASE("N64 ROM owns platform collision, jumping, pickup and enemy combat") {
    AresAdapter core;REQUIRE(ok(core.initialize()));REQUIRE(ok(core.loadRom(MRR_N64_ROM)));
    N64DemoDecoder decoder(core,{std::string(n64DecoderId),"rdram",4096,1024,1});auto ready=boot(core,decoder);REQUIRE(ready);
    auto frame=*ready;
    frame=advance(core,decoder,frame,{.right=true,.down=true,.primary=true});
    for(unsigned i=0;i<40&&!frame.player->collectibles;++i){
        const auto p=frame.objects[5].transform.position;
        frame=advance(core,decoder,frame,{.right=p.x<2.6F,.down=p.z<1.7F});
    }
    CHECK(frame.player->collectibles==1);CHECK_FALSE(frame.objects[8].visible);
    for(unsigned i=0;i<30;++i)frame=advance(core,decoder,frame,{});
    CHECK(frame.player->grounded);CHECK(frame.objects[5].transform.position.y==doctest::Approx(3));
    REQUIRE(ok(core.reset()));decoder.reset();ready=boot(core,decoder);REQUIRE(ready);frame=*ready;
    const auto enemyStart=frame.objects[6].transform.position;
    for(unsigned i=0;i<100&&frame.objects[6].visible;++i){
        const auto p=frame.objects[5].transform.position,e=frame.objects[6].transform.position;
        frame=advance(core,decoder,frame,{.left=p.x>e.x+.5F,.right=p.x<e.x-.5F,.up=p.z>e.z+.5F,.down=p.z<e.z-.5F,.triggerZ=i%2==0});
    }
    CHECK(frame.objects[6].transform.position!=enemyStart);CHECK_FALSE(frame.objects[6].visible);
    CHECK(frame.objects[6].actor->health==0);CHECK(frame.objects[5].actor->health>0);
}
TEST_CASE("A validated N64 upload remains valid when its textured prop leaves the submitted frustum") {
    AresAdapter core;REQUIRE(ok(core.initialize()));REQUIRE(ok(core.loadRom(MRR_N64_ROM)));
    for(unsigned i=0;i<80;++i)REQUIRE(ok(core.stepFrame()));
    unsigned culled{};
    for(unsigned i=0;i<56;++i){
        InputState input;if(i<16){input.right=true;input.up=true;input.analogX=.65F;input.analogY=.35F;input.primary=i>=1&&i<6;}else input.cameraRight=true;
        REQUIRE(ok(core.setInput(input)));REQUIRE(ok(core.stepFrame()));
        const auto graphics=N64GraphicsExtractor{}.extract(core);REQUIRE(graphics);
        REQUIRE(graphics->confidence==GraphicsConfidence::verified);
        if(!graphics->nativeTexturedTriangles){++culled;CHECK(graphics->texture.width==8);CHECK(graphics->texture.height==8);CHECK(graphics->unsupportedCommands==0);CHECK_FALSE(graphics->draws.empty());}
    }
    CHECK(culled>0);
    FaultView invalid(core);invalid.region="n64-task";invalid.offset=24;
    CHECK(N64GraphicsExtractor{}.extract(invalid)->confidence!=GraphicsConfidence::verified);
}
