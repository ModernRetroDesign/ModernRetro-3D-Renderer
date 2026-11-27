#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>
#include "AresBridge.h"
#include "AresAdapter.hpp"
#include <ModernRetro3dRenderer/Ps1Graphics.hpp>
#include <ModernRetro3dRenderer/CartridgeSession.hpp>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <chrono>
#include <fstream>
#include <cstring>

using namespace mrr;
namespace {
Ps1GteObservation projectionFixture(unsigned index=0,int depth=1000,int spread=100) {
    Ps1GteObservation g;g.instruction=(1U<<19)|48;g.sequence=index;
    g.controlBefore[0]=4096;g.controlBefore[2]=4096;g.controlBefore[4]=4096;
    g.controlBefore[7]=unsigned(depth);g.controlBefore[24]=160U<<16;
    g.controlBefore[25]=120U<<16;g.controlBefore[26]=100;
    g.controlAfter=g.controlBefore;
    g.dataBefore[2]=unsigned(spread);g.dataBefore[4]=unsigned(spread)<<16;
    g.dataAfter[12]=160U|(120U<<16);g.dataAfter[13]=170U|(120U<<16);g.dataAfter[14]=160U|(130U<<16);
    return g;
}
SourcePrimitive projectionTriangle() {
    SourcePrimitive p;p.kind=SourcePrimitiveKind::triangle;p.vertexCount=3;
    p.positions[0]={160,120};p.positions[1]={170,120};p.positions[2]={160,130};return p;
}
}
TEST_CASE("M16 PS1 projection association preserves causal old intervals without inventing world bindings") {
    Ps1ProjectionAssociator association;
    Ps1Capture first;first.serial=1;first.transforms={projectionFixture()};
    auto evidence=association.observe(10,"original-test-A",first);
    REQUIRE(evidence);CHECK(evidence->candidates.empty());
    Ps1Capture second;second.serial=2;second.primitives={projectionTriangle()};
    second.transforms={projectionFixture()}; // Future relative to this draw (transformCount=0).
    evidence=association.observe(11,"original-test-A",second);
    REQUIRE(evidence->ages.size()==2);REQUIRE(evidence->candidates.size()==1);
    CHECK(evidence->ages.back().matchedVertices==0);
    const auto& candidate=evidence->candidates.front();
    CHECK(candidate.observationFrame==10);CHECK(candidate.age==1);
    CHECK(candidate.transformed[1]==Vec3{100,0,1000});CHECK(candidate.maximumError==0);
    CHECK(association.observe(11,"original-test-A",second)==evidence);
    second.serial=3;CHECK_THROWS(association.observe(11,"original-test-A",second));
    // A blank intervening interval is retained as blank, not a fabricated GTE packet.
    association.clear();first.serial=1;association.observe(10,"original-test-A",first);
    Ps1Capture blank;blank.serial=2;association.observe(11,"original-test-A",blank);
    second.serial=3;second.transforms.clear();evidence=association.observe(12,"original-test-A",second);
    REQUIRE(evidence->candidates.size()==1);CHECK(evidence->candidates.front().age==2);
    CHECK(evidence->ages[1].matchedVertices==0);
    evidence=association.observe(13,"original-test-B",second);CHECK(evidence->candidates.empty());
    evidence=association.observe(1,"original-test-A",second);CHECK(evidence->candidates.empty());
    first.serial=4;association.observe(2,"original-test-A",first);
    second.serial=5;evidence=association.observe(100,"original-test-A",second);
    CHECK(evidence->candidates.empty());CHECK(evidence->ages.size()==1);
    first.serial=6;association.observe(101,"original-test-A",first);
    second.serial=6;evidence=association.observe(102,"original-test-A",second);
    CHECK(evidence->ages.empty());CHECK(evidence->candidates.empty());
    evidence=association.observe(103,"original-test-A",second);
    CHECK(evidence->ages.empty()); // Repeated native seal is never retimestamped.
}
TEST_CASE("M16 PS1 projection association rejects ambiguity, saturation and unsupported source projections") {
    const auto evaluate=[](Ps1Capture capture) {
        Ps1ProjectionAssociator a;capture.serial=1;return a.observe(1,"original-test",capture);
    };
    Ps1Capture capture;capture.primitives={projectionTriangle()};capture.primitives[0].transformCount=1;
    capture.transforms={projectionFixture()};
    auto evidence=evaluate(capture);REQUIRE(evidence->candidates.size()==1);
    capture.transforms[0].controlAfter[31]=1U<<12; // Independent depth cue; projected XY/Z remain usable.
    CHECK(evaluate(capture)->candidates.size()==1);
    capture.transforms[0].controlAfter[31]=0;
    capture.transforms.push_back(projectionFixture(1,2000,200));capture.primitives[0].transformCount=2;
    evidence=evaluate(capture);CHECK(evidence->candidates.empty());CHECK(evidence->ages[0].ambiguousVertices==3);
    capture.transforms[1]=projectionFixture(1); // Repeated identical coordinates are not conflicting geometry.
    evidence=evaluate(capture);CHECK(evidence->candidates.size()==1);CHECK(evidence->ages[0].ambiguousVertices==0);
    capture.transforms.resize(1);capture.primitives[0].transformCount=1;
    for(const auto fault:{0,1,2,3}) {
        auto invalid=capture;
        if(fault==0)invalid.transforms[0].controlAfter[31]=1;
        if(fault==1)invalid.transforms[0].instruction&=~(1U<<19);
        if(fault==2)invalid.transforms[0].controlBefore[26]=0;
        if(fault==3)invalid.transforms[0].controlBefore[7]=0;
        CHECK(evaluate(invalid)->candidates.empty());
    }
    capture.transforms[0].submittedPrimitives=1;
    CHECK(evaluate(capture)->candidates.empty()); // Operation occurred after draw0.
    capture.transforms[0].submittedPrimitives=0;capture.dropped=10;
    evidence=evaluate(capture);CHECK(evidence->incompleteCaptures==1);
    capture.transforms.resize(MRR_PS1_GTE_LIMIT+1);CHECK_THROWS(evaluate(capture));
}
namespace {
bool ok(const EmulatorResult<>& result){return std::holds_alternative<std::monostate>(result);}
std::optional<FrameState> boot(AresAdapter& core,Ps1DemoDecoder& decoder){
    for(unsigned i=0;i<8;++i){REQUIRE(ok(core.stepFrame()));if(auto frame=decoder.decode())return frame;}
    const auto graphics=Ps1GraphicsExtractor{}.extract(core);
    INFO(graphics->reason<<"; triangles="<<graphics->nativeTriangles<<" error="<<graphics->worldError);
    CHECK(decoder.status()==DecodeStatus::ready);return {};
}
class FaultView final : public ICartridgeBackend {
public:
    explicit FaultView(AresAdapter& core):core_(core){}
    std::string region;unsigned offset{};std::byte value{0xff};
    EmulatorResult<> initialize() override{return EmulatorError::unsupported;}
    void shutdown() noexcept override{}
    EmulatorResult<> loadGame(std::string_view) override{return EmulatorError::unsupported;}
    EmulatorResult<> loadRom(const std::filesystem::path&) override{return EmulatorError::unsupported;}
    EmulatorResult<> unloadGame() override{return EmulatorError::unsupported;}
    EmulatorResult<> reset() override{return EmulatorError::unsupported;}
    EmulatorResult<> stepFrame(StepMode) override{return EmulatorError::unsupported;}
    EmulatorResult<> setInput(InputState) override{return EmulatorError::unsupported;}
    SystemInformation systemInformation() const noexcept override{return core_.systemInformation();}
    EmulatorResult<std::uint64_t> frameNumber() const noexcept override{return core_.frameNumber();}
    const CartridgeInfo* cartridge() const noexcept override{return core_.cartridge();}
    bool paused() const noexcept override{return core_.paused();}
    bool selectSystem(std::string_view) noexcept override{return false;}
    EmulatorResult<> readMemory(std::string_view id,std::uint64_t at,std::span<std::byte> out) const override{
        const auto result=core_.readMemory(id,at,out);
        if(ok(result)&&id==region&&offset>=at&&offset-at<out.size())out[static_cast<std::size_t>(offset-at)]=value;
        return result;
    }
private:AresAdapter& core_;
};
TEST_CASE("PS1 capture on/off preserves native memory, framebuffer, audio and input timeline"){
    struct Snapshot {std::uint64_t ram{},video{},audio{};bool operator==(const Snapshot&) const=default;};
    struct Publication {unsigned width{},height{},boundary{};std::size_t bytes{};};
    std::array<Publication,84> onPublication{},offPublication{};
    const auto hash=[](std::span<const std::byte> bytes){std::uint64_t value=14695981039346656037ULL;for(auto b:bytes)value=(value^std::to_integer<unsigned>(b))*1099511628211ULL;return value;};
    const auto run=[&](bool capture,std::array<Publication,84>& publication){
        AresAdapter core;REQUIRE(ok(core.initialize()));REQUIRE(core.selectSystem("ps1"));REQUIRE(ok(core.loadRom(MRR_PS1_ROM)));
        REQUIRE(core.graphicsCapture(capture));std::vector<Snapshot> snapshots;std::vector<std::byte> ram(2097152);
        double stepMs{};
        for(unsigned i=0;i<84;++i){
            REQUIRE(ok(core.setInput({.right=i<12,.up=i>=12&&i<20,.primary=i==4,.secondary=i%13==9,.shoulderL=i>=35&&i<42,.triggerL2=i==23})));
            const auto start=std::chrono::steady_clock::now();REQUIRE(ok(core.stepFrame()));stepMs+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
            REQUIRE(ok(core.readMemory("cpu-ram",0,ram)));const auto video=core.videoFrame();REQUIRE(std::holds_alternative<VideoFrame>(video));
            const auto audio=core.audioSamples();REQUIRE(std::holds_alternative<AudioSamples>(audio));
            snapshots.push_back({hash(ram),hash(std::get<VideoFrame>(video).rgba8),hash(std::as_bytes(std::get<AudioSamples>(audio).interleaved))});
            const auto& published=std::get<VideoFrame>(video);
            publication[i]={published.width,published.height,unsigned(published.boundary),published.rgba8.size()};
            if(i>2&&capture){const auto observed=readPs1Capture(core);REQUIRE(observed);CHECK(observed->dropped==0);CHECK(observed->transforms.size()==81);}
        }
        if(!capture)CHECK_FALSE(readPs1Capture(core));
        std::cout<<"PS1 capture "<<(capture?"on":"off")<<" 84 native steps ms "<<stepMs<<'\n';return snapshots;
    };
    const auto on=run(true,onPublication),off=run(false,offPublication);REQUIRE(on.size()==off.size());
    for(unsigned i=0;i<on.size();++i){
        INFO("Native frame "<<i<<"; RAM on/off "<<on[i].ram<<"/"<<off[i].ram
             <<"; video on/off "<<on[i].video<<"/"<<off[i].video
             <<"; audio on/off "<<on[i].audio<<"/"<<off[i].audio
             <<"; extent on/off "<<onPublication[i].width<<"x"<<onPublication[i].height<<"/"<<offPublication[i].width<<"x"<<offPublication[i].height
             <<"; boundary on/off "<<onPublication[i].boundary<<"/"<<offPublication[i].boundary
             <<"; bytes on/off "<<onPublication[i].bytes<<"/"<<offPublication[i].bytes);
        CHECK(on[i]==off[i]);
    }
}
TEST_CASE("Unknown PS1 executable hash keeps native video and raw screen diagnostics"){
    const auto path=std::filesystem::path(MRR_PS1_ROM).parent_path()/"unrecognized-test.exe";
    struct Cleanup {std::filesystem::path path;~Cleanup(){std::error_code ec;std::filesystem::remove(path,ec);}} cleanup{path};
    std::ifstream input(MRR_PS1_ROM,std::ios::binary);std::vector<char> bytes((std::istreambuf_iterator<char>(input)),{});REQUIRE(bytes.size()>4096);
    bytes.back()^=1;{std::ofstream out(path,std::ios::binary);out.write(bytes.data(),bytes.size());}
    AresAdapter core;REQUIRE(ok(core.initialize()));REQUIRE(core.selectSystem("ps1"));REQUIRE(ok(core.loadRom(path)));
    for(unsigned i=0;i<4;++i)REQUIRE(ok(core.stepFrame()));
    const auto graphics=Ps1GraphicsExtractor{}.extract(core);CHECK(graphics->confidence==GraphicsConfidence::partial);
    CHECK_FALSE(graphics->primitives.empty());CHECK(graphics->draws.empty());CHECK_FALSE(graphics->camera);
    const auto video=core.videoFrame();REQUIRE(std::holds_alternative<VideoFrame>(video));CHECK(std::get<VideoFrame>(video).width==320);
    Ps1DemoDecoder decoder(core,{std::string(ps1DecoderId),"cpu-ram",4096,1024,1});CHECK(decoder.status()==DecodeStatus::incompatible);CHECK_FALSE(decoder.decode());
}
FrameState advance(AresAdapter& core,Ps1DemoDecoder& decoder,const FrameState& previous,InputState input){
    REQUIRE(ok(core.setInput(input)));
    for(unsigned i=0;i<4;++i){REQUIRE(ok(core.stepFrame()));if(auto next=decoder.decode();next&&next->number!=previous.number)return *next;}
    FAIL("PS1 game did not commit a new frame");return {};
}
}
TEST_CASE("Real PS1 EXE, serial pad, GTE and DMA polygons form a verified world frame"){
    AresAdapter core;REQUIRE(ok(core.initialize()));REQUIRE(core.selectSystem("ps1"));REQUIRE(ok(core.loadRom(MRR_PS1_ROM)));
    CHECK(core.cartridge()->sha256==ps1DemoDigest);
    Ps1DemoDecoder decoder(core,{std::string(ps1DecoderId),"cpu-ram",4096,1024,1});
    const auto frame=boot(core,decoder);REQUIRE(frame);REQUIRE(frame->geometry);
    CHECK(frame->geometry->confidence==GraphicsConfidence::verified);CHECK(frame->objects.size()==10);
    CHECK(frame->geometry->worldError<.055F);CHECK(frame->geometry->nativeTriangles>30);
    CHECK(frame->geometry->cameraProvenance==GraphicsProvenance::knownHomebrewDebug);
    const auto capture=readPs1Capture(core);REQUIRE(capture);REQUIRE(capture->transforms.size()==81);CHECK(capture->dmaLinks.size()>30);
    CHECK((capture->transforms.back().instruction&63)==0x30);
    CHECK(capture->transforms.back().dataAfter[12]!=capture->transforms.back().dataAfter[13]);
    CHECK(capture->transforms.back().dataAfter[13]!=capture->transforms.back().dataAfter[14]);
    CHECK(frame->geometry->sourceOrderDraws.size()==capture->dmaLinks.size());
    unsigned projectedCount{};float maxPixels{};
    for(unsigned i=0;i<80;++i){const auto& g=capture->transforms[i];const auto xy=g.dataBefore[0];
        const Vec3 world{float(std::int16_t(xy))/32,float(std::int16_t(xy>>16))/32,float(std::int16_t(g.dataBefore[1]))/32};
        const auto projected=projectToNdc(frame->geometry->clip,world);if(!projected||projected->z<0||projected->z>1||std::abs(projected->x)>.9F||std::abs(projected->y)>.9F)continue;
        const auto actual=g.dataAfter[14];const float sx=float(std::int16_t(actual)),sy=float(std::int16_t(actual>>16));
        const float error=std::hypot((projected->x+1)*160-sx,(projected->y+1)*120-sy);maxPixels=std::max(maxPixels,error);++projectedCount;
    }
    CHECK(projectedCount>12);CHECK(maxPixels<2.2F);std::cout<<"PS1 recovered camera maximum interior projection error pixels "<<maxPixels<<'\n';
    CHECK(std::ranges::any_of(capture->primitives,[](const auto& p){return p.kind==SourcePrimitiveKind::quad;}));
    CHECK(std::ranges::any_of(capture->primitives,[](const auto& p){return p.kind==SourcePrimitiveKind::rectangle&&p.textured;}));
    CHECK(std::ranges::any_of(capture->primitives,[](const auto& p){return p.shaded;}));
    CHECK(std::ranges::any_of(capture->primitives,[](const auto& p){return p.semiTransparent;}));
    CHECK(frame->geometry->textures.size()>=3);
    const auto before=frame->objects[5].transform.position;
    REQUIRE(ok(core.setInput({.right=true,.primary=true,.shoulderR=true})));
    for(unsigned i=0;i<5;++i)REQUIRE(ok(core.stepFrame()));
    const auto moved=decoder.decode();REQUIRE(moved);CHECK(moved->objects[5].transform.position.x>before.x);
    CHECK(moved->objects[5].transform.position.y>before.y);CHECK_FALSE(moved->player->grounded);
    CHECK(moved->camera->eye!=frame->camera->eye);
    REQUIRE(ok(core.pause()));CHECK_FALSE(ok(core.stepFrame()));REQUIRE(ok(core.stepFrame(StepMode::singleFrame)));
    REQUIRE(ok(core.resume()));REQUIRE(ok(core.reset()));CHECK(boot(core,decoder));
}
TEST_CASE("PS1 ROM owns platform landing, collectible pickup, two enemy types and combat"){
    AresAdapter core;REQUIRE(ok(core.initialize()));REQUIRE(ok(core.loadRom(MRR_PS1_ROM)));
    Ps1DemoDecoder decoder(core,{std::string(ps1DecoderId),"cpu-ram",4096,1024,1});auto ready=boot(core,decoder);REQUIRE(ready);auto frame=*ready;
    CHECK(frame.objects[6].actor->kind!=frame.objects[7].actor->kind);
    frame=advance(core,decoder,frame,{.right=true,.down=true,.primary=true});
    for(unsigned i=0;i<40&&!frame.player->collectibles;++i){const auto p=frame.objects[5].transform.position;
        frame=advance(core,decoder,frame,{.right=p.x<2.6F,.down=p.z<1.7F});}
    CHECK(frame.player->collectibles==1);CHECK_FALSE(frame.objects[8].visible);
    for(unsigned i=0;i<30;++i)frame=advance(core,decoder,frame,{});
    CHECK(frame.player->grounded);CHECK(frame.objects[5].transform.position.y==doctest::Approx(3));
    REQUIRE(ok(core.reset()));decoder.reset();ready=boot(core,decoder);REQUIRE(ready);frame=*ready;
    const auto enemyStart=frame.objects[6].transform.position;
    for(unsigned i=0;i<100&&frame.objects[6].actor->health;++i){const auto p=frame.objects[5].transform.position,e=frame.objects[6].transform.position;
        frame=advance(core,decoder,frame,{.left=p.x>e.x+.5F,.right=p.x<e.x-.5F,.up=p.z>e.z+.5F,.down=p.z<e.z-.5F,.secondary=i%2==0});}
    frame=advance(core,decoder,frame,{});
    CHECK(frame.objects[6].transform.position!=enemyStart);CHECK_FALSE(frame.objects[6].visible);
    CHECK(frame.objects[6].actor->health==0);CHECK(frame.objects[5].actor->health>0);
}
TEST_CASE("PS1 texture decoding handles indexed/direct pixels, window masking and palette mutation"){
    std::vector<std::byte> vram(1048576);
    const auto put=[&](unsigned x,unsigned y,unsigned value){const auto at=(y*1024+x)*2;vram[at]=std::byte(value&255);vram[at+1]=std::byte(value>>8);};
    SourcePrimitive p;p.textured=true;p.vertexCount=3;p.nativeState[16]=p.nativeState[17]=255;
    p.nativeState[12]=640;p.nativeState[14]=32;p.nativeState[15]=480;
    p.uv[0]={0,0};p.uv[1]={1,0};p.uv[2]={0,1};
    put(640,0,0x0021);put(640,1,0x0010);put(33,480,0x001f);put(34,480,0x03e0);
    auto four=decodePs1Texture(vram,p);REQUIRE(four);CHECK(four->image.width==2);CHECK(four->image.rgba[0]==255);CHECK(four->image.rgba[5]==255);
    CHECK(four->image.rgba[11]==0); // index zero transparent
    put(33,480,0x7c00);auto changed=decodePs1Texture(vram,p);REQUIRE(changed);CHECK(changed->image.rgba[2]==255);
    p.nativeState[11]=1;put(640,0,0x0201);auto eight=decodePs1Texture(vram,p);REQUIRE(eight);CHECK(eight->image.rgba[2]==255);CHECK(eight->image.rgba[5]==255);
    p.nativeState[11]=2;put(640,0,0x8000);put(641,0,0x7fff);auto direct=decodePs1Texture(vram,p);REQUIRE(direct);CHECK(direct->semiTransparent);CHECK(direct->image.rgba[3]==255);CHECK(direct->image.rgba[4]==255);
    p.nativeState[16]=0;p.nativeState[18]=1;auto window=decodePs1Texture(vram,p);REQUIRE(window);CHECK(window->image.rgba[0]==255);
    auto full=decodePs1Texture(vram,p,true);REQUIRE(full);CHECK(full->image.width==256);CHECK(full->image.height==256);
    CHECK(full->minimumUV==Vec2{});CHECK(full->image.rgba[0]==window->image.rgba[0]);
    CHECK(full->image.rgba[255*4]==window->image.rgba[0]); // Same native texture-window mapping across the full page.
    p.nativeState[11]=3;CHECK_FALSE(decodePs1Texture(vram,p));CHECK_FALSE(decodePs1Texture({},p));
}

TEST_CASE("Malformed PS1 observations reject world recovery without touching emulation"){
    AresAdapter core;REQUIRE(ok(core.initialize()));REQUIRE(ok(core.loadRom(MRR_PS1_ROM)));
    Ps1DemoDecoder decoder(core,{std::string(ps1DecoderId),"cpu-ram",4096,1024,1});REQUIRE(boot(core,decoder));
    FaultView fault(core);
    for(const auto& [region,offset]:std::array<std::pair<std::string_view,unsigned>,7>{{
        {"ps1-capture-state",9},{"ps1-capture-state",25},{"ps1-gpu",0},{"ps1-gte",144},
        {"cpu-ram",0x4000},{"cpu-ram",0x4000+800*4},{"ps1-gp0",3}}}){
        fault.region=region;fault.offset=offset;
        const auto graphics=Ps1GraphicsExtractor{}.extract(fault);
        INFO(region<<" byte "<<offset<<": "<<graphics->reason);
        CHECK(graphics->confidence!=GraphicsConfidence::verified);
        CHECK(std::holds_alternative<VideoFrame>(core.videoFrame()));
    }
    const auto healthy=decoder.decode();REQUIRE(healthy);CHECK(healthy->geometry->confidence==GraphicsConfidence::verified);
}
TEST_CASE("Real PS1 display-disable transitions invalidate prior capture frames"){
    // Independent original MIPS-I executable: display on, wait/ack three real
    // VBlanks through MMIO, display off, loop. No BIOS calls or host simulation.
    const std::array<std::uint32_t,19> code{0x3c081f80,0x3c090300,0xad091814,0x240b0000,
        0x8d0a1070,0,0x314a0001,0x1140fffc,0,0x240afffe,0xad0a1070,0x256b0001,
        0x296a0003,0x1540fff6,0,0x35290001,0xad091814,0x1000ffff,0};
    std::vector<std::uint8_t> image(4096);
    const auto put=[&](unsigned at,std::uint32_t value){for(unsigned j=0;j<4;++j)image[at+j]=std::uint8_t(value>>(j*8));};
    std::memcpy(image.data(),"PS-X EXE",8);std::memcpy(image.data()+0x4c,"MRRPS1DEMO",10);
    put(0x10,0x80010000);put(0x18,0x80010000);put(0x1c,2048);
    for(unsigned i=0;i<code.size();++i)put(2048+i*4,code[i]);
    const auto path=std::filesystem::path(MRR_PS1_ROM).parent_path()/"blank-display-test.exe";
    struct Cleanup{std::filesystem::path path;~Cleanup(){std::error_code ec;std::filesystem::remove(path,ec);}}cleanup{path};
    {std::ofstream file(path,std::ios::binary);file.write(reinterpret_cast<const char*>(image.data()),image.size());}
    AresAdapter core;REQUIRE(ok(core.initialize()));REQUIRE(ok(core.loadRom(path)));
    bool visible{},blankAfterVisible{};
    for(unsigned i=0;i<8;++i){REQUIRE(ok(core.stepFrame()));
        if(readPs1Capture(core))visible=true;else if(visible)blankAfterVisible=true;
        REQUIRE(std::holds_alternative<VideoFrame>(core.videoFrame()));
    }
    CHECK(visible);CHECK(blankAfterVisible);CHECK_FALSE(readPs1Capture(core));
}
TEST_CASE("All fourteen digital PS1 buttons reach the real serial controller packet"){
    AresAdapter core;REQUIRE(ok(core.initialize()));REQUIRE(ok(core.loadRom(MRR_PS1_ROM)));
    for(unsigned i=0;i<3;++i)REQUIRE(ok(core.stepFrame()));
    const std::array<std::pair<InputState,unsigned>,14> buttons{{
        {{.right=true},1<<5},{{.left=true},1<<7},{{.up=true},1<<4},{{.down=true},1<<6},
        {{.primary=true},1<<14},{{.secondary=true},1<<13},{{.faceX=true},1<<15},{{.faceY=true},1<<12},
        {{.shoulderL=true},1<<10},{{.shoulderR=true},1<<11},{{.triggerL2=true},1<<8},{{.triggerR2=true},1<<9},
        {{.select=true},1},{{.start=true},1<<3}}};
    for(const auto& [input,expected]:buttons){
        REQUIRE(ok(core.setInput(input)));for(unsigned i=0;i<2;++i)REQUIRE(ok(core.stepFrame()));
        std::array<std::byte,4> packet{};REQUIRE(ok(core.readMemory("cpu-ram",0x1010,packet)));
        const unsigned actual=std::to_integer<unsigned>(packet[0])|std::to_integer<unsigned>(packet[1])<<8;
        INFO("Expected PS1 serial button bits "<<expected);CHECK(actual==expected);
    }
}
