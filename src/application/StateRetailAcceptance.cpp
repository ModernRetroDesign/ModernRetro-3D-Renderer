// SPDX-License-Identifier: MIT
// Private local qualification. Native state payloads live outside the repository.
#include "StateRetailAcceptance.hpp"
#include <ModernRetro3dRenderer/Compatibility.hpp>
#include <nlohmann/json.hpp>
#include <fstream>
#include <chrono>
#include <algorithm>

namespace mrr {
namespace {
using Json=nlohmann::json;
void need(bool okay,const std::string& message){if(!okay)throw std::runtime_error(message);}
std::string read(const std::filesystem::path& file){need(std::filesystem::is_regular_file(file)&&std::filesystem::file_size(file)<=1024*1024,"Private case/recipe unavailable or too large");std::ifstream in(file);return {std::istreambuf_iterator<char>(in),{}};}
struct Temporary {
    std::filesystem::path parent=std::filesystem::absolute(std::filesystem::temp_directory_path()).lexically_normal();
    std::filesystem::path root=parent/("mrr-retail-states-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    ~Temporary(){if(root.parent_path()==parent&&root.filename().string().starts_with("mrr-retail-states-")){std::error_code ec;std::filesystem::remove_all(root,ec);}}
};
}
int stateRetailAcceptance(ConsoleStates& states,ICartridgeBackend& core,IRenderer& renderer,
    const std::filesystem::path& caseFile,const std::filesystem::path& reportFile,
    const std::function<void(InputState)>& tick,const std::function<RenderScene()>& scene,
    const std::function<bool()>& process){
    const auto config=Json::parse(read(caseFile));need(core.cartridge()&&core.cartridge()->sha256==config.at("sha256").get<std::string>(),"Retail content identity mismatch");
    need(core.graphicsCapture(config.value("captureGraphics",true)),"Requested retail observation mode unavailable");
    Temporary temporary;states.root(temporary.root/"states");
    const auto system=std::string(core.systemInformation().systemId);const auto name=system=="n64"?"rdram":system.starts_with("gameboy")?"wram":"cpu-ram";
    MemoryRegion region{};bool found=false;for(const auto& r:std::get<std::span<const MemoryRegion>>(core.memoryRegions()))if(r.id==name){region=r;found=true;}
    need(found&&region.size<=16*1024*1024,"Retail main RAM not exposed");
    const auto memory=[&]()->std::optional<std::vector<std::byte>>{std::vector<std::byte> bytes(region.size);if(core.readMemory(name,0,bytes)!=EmulatorResult<>{})return {};return bytes;};
    const auto hash=[](std::span<const std::byte> bytes){return cartridgeSha256({reinterpret_cast<const std::uint8_t*>(bytes.data()),bytes.size()}).value_or("");};
    const auto video=[&]{return hash(std::get<VideoFrame>(core.videoFrame()).rgba8);};
    const auto audio=[&]{return hash(std::as_bytes(std::get<AudioSamples>(core.audioSamples()).interleaved));};
    unsigned frozenChecks{},unavailable{},renders{};Json cycles=Json::array();
    const auto render=[&](bool captureReference=false){
        auto before=memory();const auto frame=core.frameNumber();const auto v=video(),a=audio();auto display=scene();display.captureSceneOnly=true;RgbaImage capture;bool drawn=false;
        for(unsigned attempt=0;attempt<8&&!drawn;++attempt)drawn=renderer.render(display,{},&capture);
        need(drawn,"Retail state GPU render deferred");need(memory()==before&&frame==core.frameNumber()&&v==video()&&a==audio(),"Retail presentation changed frozen native output");++renders;
        if(captureReference&&config.value("captureReference",false)){
            std::filesystem::create_directories(reportFile.parent_path());
            const auto file=reportFile.parent_path()/(reportFile.stem().string()+"-observation.private.png");
            auto* surface=SDL_CreateSurfaceFrom(int(capture.width),int(capture.height),SDL_PIXELFORMAT_RGBA32,capture.rgba.data(),int(capture.width*4));
            need(surface!=nullptr,"Private reference surface allocation failed");const bool saved=SDL_SavePNG(surface,file.string().c_str());SDL_DestroySurface(surface);need(saved,"Private local reference image write failed");
        }
    };
    Json report={{"format","mrr-private-native-state-qualification"},{"title",config.value("title","")},{"sha256",core.cartridge()->sha256},{"system",system},{"backend",config.at("backend")},{"revision",system.starts_with("gameboy")?"ea667ad79aa28409f034b1fd6da7304e1844750d":"0aafd85789215e84e1e43415c07d4c88461b7899"},{"nativeSave",states.capabilities().save},{"nativeLoad",states.capabilities().load},{"capabilityReason",states.capabilities().reason},{"initialization","Fresh normal native load; no battery save root; existing ordinary input recipe. Native states are genuine user-authorized serialization, never forced initialization."},{"semanticGameplayStatus","Unverified unless a separate local visual observation is recorded; raw RAM equality alone does not identify player/level."},{"retailReplacementSemantics","Unavailable; current Original/fallback presentation is retained. Owned fixtures separately qualify reconstruction/audio/cinematic/environment restoration."},{"capturesExported",config.value("captureReference",false)},{"nativePayloadPublished",false}};
    report["capabilityStatus"]=savestate::statusName(states.capabilities().status);
    report["cause"]="UNCONFIRMED";
    report["nativeSaveLoadApiReturnsMeasured"]=false;
    std::string phase="prefix";
    const auto finish=[&]{report["phase"]=phase;report["cycles"]=cycles;report["frozenNativeChecks"]=frozenChecks;report["unavailableRamFrames"]=unavailable;report["frozenRenders"]=renders;report["nativeStateFilesOutsideRepository"]=true;states.unbind();if(!reportFile.parent_path().empty())std::filesystem::create_directories(reportFile.parent_path());std::ofstream out(reportFile);out<<report.dump(2)<<'\n';need(bool(out),"Private state report write failed");};
    try{
        std::optional<compatibility::Manifest> recipe;if(config.contains("recipe"))recipe=compatibility::Manifest::parse(read(config.at("recipe").get<std::string>()));
        const auto count=recipe?recipe->frameCount():config.value("frames",1800U);need(count>0&&count<=20000,"Retail state prefix exceeds bound");
        for(unsigned f=1;f<=count;++f){InputState input;if(recipe)input=recipe->inputAt(f);else{input.start=f==240||f==720;input.primary=f==480||f==960;}tick(input);const auto before=memory();const auto frame=core.frameNumber();const auto v=video(),a=audio();need(memory()==before&&frame==core.frameNumber()&&v==video()&&a==audio(),"Retail native observation was not frozen");if(before)++frozenChecks;else ++unavailable;}
        unsigned extraFrames{};
        if(config.contains("extraInputs"))for(const auto& segment:config.at("extraInputs")){
            const auto length=segment.at("frames").get<unsigned>();need(length<=10000&&extraFrames+length<=20000,"Extra ordinary input recipe exceeds bound");
            InputState input;input.start=segment.value("start",false);input.primary=segment.value("primary",false);input.secondary=segment.value("secondary",false);input.right=segment.value("right",false);input.down=segment.value("down",false);
            for(unsigned f=0;f<length;++f)tick(input);extraFrames+=length;
        }
        report["extraOrdinaryInputFrames"]=extraFrames;
        report["graphicsCapture"]=config.value("captureGraphics",true);
        report["prefixFrames"]=count;report["savedFrame"]=std::get<std::uint64_t>(core.frameNumber());phase="presentation";render(true);
        if(!states.capabilities().save||!states.capabilities().load){
            const auto frame=core.frameNumber();need(states.request(ConsoleStates::Action::load),"Unsupported load request not queued");need(!process()&&frame==core.frameNumber(),"Unsupported state load advanced native execution");
            phase="capability-gate";report["status"]=savestate::statusName(states.capabilities().status);report["productionStateRequestsGated"]=true;finish();return 0;
        }
        phase="save";
        need(states.request(ConsoleStates::Action::save),"Retail native save not queued");process();need(states.slots().size()==1,"Retail state save failed: "+states.diagnostic());
        const auto saved=memory();need(saved.has_value(),"Retail saved RAM observation unavailable");const auto savedFrame=core.frameNumber();
        struct Expected {std::optional<std::vector<std::byte>> ram;std::string video,audio;};std::vector<Expected> expected;
        phase="reference-continuation";
        for(unsigned f=0;f<60;++f){tick({.right=f<36,.primary=f==10,.analogX=f<36?.5F:0});expected.push_back({memory(),video(),audio()});}
        bool okay=true;
        for(unsigned cycle=0;cycle<2;++cycle){
            phase="load";
            need(states.request(ConsoleStates::Action::load),"Retail native load not queued");need(process(),"Retail native load failed: "+states.diagnostic());
            need(savedFrame==core.frameNumber()&&saved==memory(),"Retail immediate full RAM/frame restoration failed");phase="presentation";render();
            unsigned ramDifferences{},videoDifferences{},audioDifferences{};
            phase="continuation";
            for(unsigned f=0;f<expected.size();++f){tick({.right=f<36,.primary=f==10,.analogX=f<36?.5F:0});ramDifferences+=memory()!=expected[f].ram;videoDifferences+=video()!=expected[f].video;audioDifferences+=audio()!=expected[f].audio;}
            okay&=ramDifferences==0;cycles.push_back({{"loads",1},{"continuedFrames",60},{"immediateFullRamFrameEqual",true},{"ramOrAvailabilityDifferences",ramDifferences},{"videoDifferences",videoDifferences},{"audioDifferences",audioDifferences},{"generation",states.generation()}});phase="presentation";render();
        }
        report["status"]=okay?"SUPPORTED_WITH_RESTRICTIONS":"CONTINUATION_FAILED";report["measuredScope"]="Exposed main RAM/frame roundtrip through frontend store/transaction; output differences counted independently; no retail semantic or raw PCM equivalence claim";finish();return okay?0:1;
    }catch(const std::exception& e){report["status"]=phase=="save"?"SAVE_FAILED":phase=="load"?"LOAD_FAILED":phase=="continuation"?"CONTINUATION_FAILED":phase=="presentation"?"PRESENTATION_FAILED":"NOT_YET_VERIFIED";report["error"]=e.what();finish();return 1;}
}
} // namespace mrr
