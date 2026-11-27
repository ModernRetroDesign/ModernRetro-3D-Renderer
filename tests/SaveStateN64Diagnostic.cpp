// SPDX-License-Identifier: MIT
// Isolated qualification of the public native API, including capture-off mode.
// A recorded failure is a limitation, never a successful N64 restoration claim.
#include "AresBridge.h"
#include <ModernRetro3dRenderer/CartridgeBackend.hpp>
#include <nlohmann/json.hpp>
#include <fstream>
#include <iostream>
#include <memory>
#include <algorithm>
#include "AresAdapter.hpp"

namespace {
void need(bool okay,const char* text){if(!okay)throw std::runtime_error(text);}
struct Observation{int boundary{};unsigned flags{},nonBlackPixels{};std::string ram,video,audio;bool operator==(const Observation&)const=default;};
std::string hash(const std::uint8_t* p,std::size_t n){if(!p||!n)return {};const auto h=mrr::cartridgeSha256({p,n});need(h.has_value(),"Hash unavailable");return *h;}
Observation observe(MrrAres* core,int boundary,unsigned ram){
    Observation out;out.boundary=boundary;out.flags=mrrAresBoundaryFlags(core);
    MrrAresRegion region{};need(mrrAresRegion(core,ram,&region),"RAM metadata unavailable");
    // Snapshot publication is independent of video. Legacy return zero can
    // still have a fresh snapshot; never call unavailable RAM a byte mismatch.
    if(out.flags&1U)out.ram=hash(mrrAresMemory(core,ram),region.size);
    unsigned w{},h{},count{};const auto* rgba=mrrAresVideo(core,&w,&h);out.video=hash(rgba,std::size_t(w)*h*4);
    if(rgba)for(std::size_t i=0;i<std::size_t(w)*h;++i)out.nonBlackPixels+=(rgba[4*i]||rgba[4*i+1]||rgba[4*i+2]);
    const auto* audio=mrrAresAudio(core,&count);out.audio=hash(reinterpret_cast<const std::uint8_t*>(audio),count*sizeof(float));return out;
}
}
int main(int argc,char** argv){
    try{
        need(argc==3||(argc==4&&std::string_view(argv[3])=="software"),"Usage: n64_state_diagnostic OWNED_ROM SCALAR_REPORT [software]");
        const bool gpu=argc==3;const unsigned frames=gpu?24:300;
        std::ifstream file(argv[1],std::ios::binary);std::vector<std::uint8_t> rom(std::istreambuf_iterator<char>(file),{});
        need(hash(rom.data(),rom.size())=="88e9918ce849728b877b6a509b8ef60f23346d69a14304d15e42868a00e188d2","Wrong owned ROM identity");
        nlohmann::json cases=nlohmann::json::array();bool anyFailure=false;
        for(bool capture:{true,false}){
            std::unique_ptr<MrrAres,decltype(&mrrAresClose)> core(mrrAresOpenPersistentOptions(MRR_N64,rom.data(),rom.size(),nullptr,0,nullptr,nullptr,0,gpu?1:0),mrrAresClose);need(bool(core),"Native open failed");mrrAresCapture(core.get(),capture);
            unsigned ram=~0U;for(unsigned i=0;i<mrrAresRegionCount(core.get());++i){MrrAresRegion r{};if(mrrAresRegion(core.get(),i,&r)&&std::string_view(r.id)=="rdram")ram=i;}need(ram!=~0U,"RDRAM descriptor missing");
            for(unsigned f=0;f<30;++f){mrrAresAnalog(core.get(),f>=18?22936:0,0);mrrAresStep(core.get(),f>=18?MRR_RIGHT:0);}
            const std::uint8_t* bytes{};std::size_t size{};need(mrrAresSaveState(core.get(),&bytes,&size),"Public native save failed");const std::vector<std::uint8_t> state(bytes,bytes+size);
            const auto saved=observe(core.get(),1,ram);std::vector<Observation> expected;
            for(unsigned f=0;f<frames;++f){mrrAresAnalog(core.get(),22936,0);expected.push_back(observe(core.get(),mrrAresStep(core.get(),MRR_RIGHT|(f==2?MRR_A:0)),ram));}
            need(std::ranges::all_of(expected,[](const auto& value){return (value.flags&1U)&&!value.ram.empty();}),"Reference snapshots unavailable; cannot qualify RAM continuation");
            need(expected.front().ram!=expected.back().ram,"Reference native RAM did not advance");
            need(mrrAresLoadState(core.get(),state.data(),state.size()),"Public native load rejected genuine state");const auto restored=observe(core.get(),1,ram);
            unsigned differences{},ramDifferences{},videoDifferences{},audioDifferences{},snapshotDifferences{},videoPublicationDifferences{};int first=-1;
            for(unsigned f=0;f<frames;++f){
                mrrAresAnalog(core.get(),22936,0);const auto actual=observe(core.get(),mrrAresStep(core.get(),MRR_RIGHT|(f==2?MRR_A:0)),ram);
                need((actual.flags&1U)&&!actual.ram.empty(),"Resumed native RAM snapshot unavailable");
                if(actual!=expected[f]){if(first<0)first=int(f);++differences;}
                ramDifferences+=actual.ram!=expected[f].ram;videoDifferences+=actual.video!=expected[f].video;audioDifferences+=actual.audio!=expected[f].audio;
                snapshotDifferences+=bool(actual.flags&1U)!=bool(expected[f].flags&1U);
                videoPublicationDifferences+=bool(actual.flags&2U)!=bool(expected[f].flags&2U);
            }
            cases.push_back({{"capture",capture},{"savedFrame",30},{"nativePayloadBytes",state.size()},{"ramBytesEach",4194304},{"immediateFullRamEqual",saved.ram==restored.ram},{"continuationFrames",24},{"firstDifference",first},{"differingFrames",differences},{"ramOrAvailabilityDifferences",ramDifferences},{"videoDifferences",videoDifferences},{"audioDifferences",audioDifferences},{"qualified",differences==0&&saved.ram==restored.ram}});
            cases.back()["snapshotAvailabilityDifferences"]=snapshotDifferences;
            cases.back()["continuationFrames"]=frames;
            cases.back()["savedNonBlackPixels"]=saved.nonBlackPixels;
            cases.back()["referenceLastNonBlackPixels"]=expected.back().nonBlackPixels;
            cases.back()["usablePresentationQualified"]=false;
            cases.back()["qualified"]=false;
            cases.back()["videoPublicationDifferences"]=videoPublicationDifferences;
            cases.back()["status"]=ramDifferences||snapshotDifferences||saved.ram!=restored.ram?"CONTINUATION_FAILED":videoDifferences||videoPublicationDifferences||!expected.back().nonBlackPixels?"PRESENTATION_FAILED":"NOT_YET_VERIFIED";
            anyFailure|=ramDifferences||snapshotDifferences||saved.ram!=restored.ram||videoDifferences||videoPublicationDifferences||!expected.back().nonBlackPixels;
            need(ramDifferences==0&&snapshotDifferences==0,"Measured owned RAM continuation changed; investigate separately from presentation");
        }
        // Exercise public frontend configuration/gates without bypassing them to
        // manufacture a production restoration success from matching black video.
        mrr::AresAdapter adapter;
        need(adapter.initialize()==mrr::EmulatorResult<>{}&&adapter.selectSystem("n64"),"Adapter setup failed");
        need(adapter.loadRom(argv[1])==mrr::EmulatorResult<>{},"Configured adapter load failed");
        const auto caps=adapter.stateCapabilities();
        need(!caps.save&&!caps.load&&caps.status==mrr::savestate::Status::presentationFailed,"Unqualified presentation incorrectly enabled states");
        need(std::holds_alternative<mrr::savestate::Error>(adapter.saveState()),"Production gate bypassed");
        adapter.shutdown();
        nlohmann::json report={{"classification","PRESENTATION_FAILED"},{"cause","UNCONFIRMED"},{"revision","0aafd85789215e84e1e43415c07d4c88461b7899"},{"sha256",hash(rom.data(),rom.size())},{"scope","Public synchronized Node serialization; ordinary 30-step prefix, then 24 identical right/jump input steps before and after genuine load. GPU path; on/off changes existing observation only."},{"cases",cases},{"upstreamRelatedReport","https://github.com/ares-emulator/ares/issues/2509"},{"uncertainty","Related upstream GPU-state report does not establish the cause. Standalone state reproduction unavailable. No hardware/serializer repair attempted."}};
        report["renderer"]=gpu?"GPU":"software";
        report["scope"]="Public synchronized native save/load after ordinary 30-step initialization; identical right/jump continuation, full 4 MiB RDRAM snapshots independent of video. Observation on/off. See cases for measured interval and baseline black-image counts; this is not visual gameplay qualification.";
        report["productionStatesGated"]=true;
        std::ofstream output(argv[2]);output<<report.dump(2)<<'\n';std::cout<<report.dump(2)<<'\n';need(bool(output),"Diagnostic report write failed");
        need(anyFailure,"Known failure did not reproduce; investigate without automatically enabling production states");return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
