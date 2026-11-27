// SPDX-License-Identifier: MIT
// Owned presentation/PCM producer using the unmodified production recorder.
// Controlled-clock cases are labelled separately from 120-second wall runs.
#include "RecordingMetrics.hpp"
#include <ModernRetro3dRenderer/Recording.hpp>
#include "../src/project/ProjectIo.hpp"
#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <thread>

using namespace mrr;
using namespace std::chrono_literals;
namespace {
void need(bool value,const char* message){if(!value)throw std::runtime_error(message);}
RgbaImage image(unsigned width,unsigned height,bool marker=false) {
    RgbaImage result{width,height,std::vector<std::uint8_t>(std::size_t(width)*height*4,255)};
    for(unsigned y=0;y<height;++y)for(unsigned x=0;x<width;++x) {
        const auto p=(std::size_t(y)*width+x)*4;
        result.rgba[p]=std::uint8_t(x%251);result.rgba[p+1]=std::uint8_t(y%251);result.rgba[p+2]=marker?203:29;
    }
    return result;
}
auto interval(unsigned n,unsigned rate) {
    return std::chrono::nanoseconds((std::uint64_t(n)*1000000000+rate-1)/rate);
}
nlohmann::json statistics(const recording::Statistics& s) {
    return {{"phase",unsigned(s.phase)},{"frames",s.frames},{"sourceFrames",s.sourceFrames},
        {"duplicates",s.duplicated},{"queueDropped",s.queueDropped},{"maximumQueueDepth",s.maximumQueueDepth},
        {"audioFrames",s.audioFrames},{"silenceFrames",s.silenceFrames},{"audioOverflows",s.audioOverflows},
        {"audioDiscontinuities",s.audioDiscontinuities},{"audioClockJitterFrames",s.audioClockJitterFrames},
        {"trimmedAudioFrames",s.trimmedAudioFrames},{"pauses",s.pauses},{"bytes",s.bytes},
        {"durationSeconds",s.elapsedSeconds},{"workerMilliseconds",s.workerMilliseconds},
        {"maximumWorkerMilliseconds",s.maximumWorkerMilliseconds},{"sha256",s.sha256},{"message",s.message}};
}
void waitRoom(recording::Session& session) {
    const auto deadline=recording::Clock::now()+5s;
    while(session.statistics().queueDepth>=2) {
        need(session.statistics().phase!=recording::Phase::failed,"Owned recorder worker failed before producer drain");
        need(recording::Clock::now()<deadline,"Owned producer worker-drain bound exceeded");
        std::this_thread::sleep_for(1ms);
    }
}
nlohmann::json wallDuration(const std::filesystem::path& run,unsigned rate) {
    recording::Options options;options.file=run/"clip.avi";options.width=rate==30?64:160;options.height=rate==30?48:120;
    options.rate=rate;options.maximumBytes=512ULL*1024*1024;
    const auto begin=recording::Clock::now();recording::Session session(options,begin);
    const auto pixels=image(options.width,options.height),changed=image(options.width,options.height,true);
    const auto original=pixels.rgba;std::vector<float> positive(1600,.25F),negative(1600,-.25F);const auto originalPcm=positive;
    std::uint64_t cursor{},publications{},polls{},notWanted{};recording::Clock::duration paused{};
    bool pauseDone{},marker{};double markerHost{};
    for(;;) {
        const auto now=recording::Clock::now();const auto active=now-begin-paused;
        if(active>=120s)break;
        if(!pauseDone&&active>=30s) {
            session.pause(true,now);std::this_thread::sleep_for(200ms);const auto resumed=recording::Clock::now();
            session.pause(false,resumed);paused+=resumed-now;pauseDone=true;continue;
        }
        const auto due=std::uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(active).count())*48000/1000000000ULL+800;
        while(cursor<due&&cursor<48000*120) {
            const bool nextMarker=cursor>=48000*60;
            const auto at=begin+std::chrono::nanoseconds((cursor*1000000000+47999)/48000)+paused;
            session.audio(nextMarker?negative:positive,at,1);
            if(nextMarker&&!marker){marker=true;markerHost=std::chrono::duration<double>(active).count();}
            cursor+=800;
        }
        // Match the production capture contract: only acquire a new image when
        // the recorder requests one. OS scheduling can place two fixed-rate
        // wakeups in one CFR interval; that is not an unconditional-video API.
        ++polls;
        if(session.wantsFrame(now))need(session.video(marker?changed:pixels,now,++publications),"Requested wall-clock video rejected");
        else ++notWanted;
        std::this_thread::sleep_for(1ms);
    }
    need(!session.video(changed,recording::Clock::now(),publications+1),"Wall recording exceeded the existing duration limit");
    session.stop();session.wait();const auto s=session.statistics();
    need(s.phase==recording::Phase::completed&&s.frames==rate*120&&s.elapsedSeconds==120,"Wall-clock duration/finalization differs");
    need(s.pauses==1&&s.maximumQueueDepth<=4&&!s.audioOverflows&&s.audioFrames==std::uint64_t(48000)*120,
         "Wall-clock pause/queue/PCM bounds differ");
    need(pixels.rgba==original&&positive==originalPcm,"Wall recorder changed source pixels/PCM");
    return {{"statistics",statistics(s)},{"rate",rate},{"width",options.width},{"height",options.height},
        {"clock","actual monotonic wall-paced owned producer; generated 48-kHz source clock; no physical audio device"},
        {"markerSourceActiveSeconds",markerHost},{"producerPolls",polls},{"notRequestedPolls",notWanted},
        {"wallSeconds",std::chrono::duration<double>(recording::Clock::now()-begin).count()},
        {"maximumBytes",options.maximumBytes},{"maximumSeconds",options.maximumSeconds},{"sourcePcmUnchanged",true}};
}
nlohmann::json duration(const std::filesystem::path& run,unsigned rate,bool wall) {
    if(wall)return wallDuration(run,rate);
    recording::Options options;options.file=run/"clip.avi";options.width=rate==30?64:160;options.height=rate==30?48:120;
    options.rate=rate;options.maximumSeconds=120;options.maximumBytes=512ULL*1024*1024;
    const auto begin=recording::Clock::now();recording::Session session(options,begin);
    auto pixels=image(options.width,options.height);auto changed=image(options.width,options.height,true);
    const auto original=pixels.rgba;const unsigned count=rate*120,pcmFrames=48000/rate;
    std::vector<float> positive(pcmFrames*2,.25F),negative(pcmFrames*2,-.25F);
    const auto originalPcm=positive;recording::Clock::duration paused{};
    double markerHost{};bool markerSent{};
    for(unsigned n=0;n<count;++n) {
        auto scheduled=begin+interval(n,rate)+paused;
        if(wall)std::this_thread::sleep_until(scheduled);
        if(n==rate*30) {
            const auto start=wall?recording::Clock::now():scheduled;
            session.pause(true,start);
            const auto pauseLength=wall?200ms:1000ms;
            if(wall)std::this_thread::sleep_for(pauseLength);
            const auto end=wall?recording::Clock::now():start+pauseLength;
            session.pause(false,end);paused+=end-start;scheduled+=end-start;
        }
        if(!wall)waitRoom(session);
        const auto at=wall?recording::Clock::now():scheduled;
        const bool marker=n>=rate*60;
        if(marker&&!markerSent){markerSent=true;markerHost=std::chrono::duration<double>(at-begin-paused).count();}
        // One owned source event supplies image and PCM. Nothing reads, mutates
        // or paces an emulator, device clock, game or presentation renderer.
        session.audio(marker?negative:positive,at,1);
        need(session.video(marker?changed:pixels,at,n+1),"Owned duration source submission rejected");
    }
    const auto boundary=begin+interval(count,rate)+paused;
    if(wall)std::this_thread::sleep_until(boundary);
    need(!session.video(changed,wall?recording::Clock::now():boundary,count+1),"Existing 120-second limit accepted another frame");
    session.stop();session.wait();const auto s=session.statistics();
    need(s.phase==recording::Phase::completed,"Duration clip did not finalize");
    need(s.frames==count&&s.elapsedSeconds==120&&s.pauses==1&&s.maximumQueueDepth<=4,"Duration/frame/pause/queue bounds differ");
    need(s.audioFrames==std::uint64_t(48000)*120&&!s.audioOverflows,"Duration source PCM extent or overflow differs");
    need(pixels.rgba==original&&positive==originalPcm,"Recorder changed owned source image or PCM");
    return {{"statistics",statistics(s)},{"rate",rate},{"width",options.width},{"height",options.height},
        {"clock",wall?"actual monotonic wall clock":"controlled owned fixture timestamps; not wall-time stress"},
        {"markerSourceActiveSeconds",markerHost},{"wallSeconds",std::chrono::duration<double>(recording::Clock::now()-begin).count()},
        {"maximumBytes",options.maximumBytes},{"maximumSeconds",options.maximumSeconds},{"sourcePcmUnchanged",true}};
}
nlohmann::json maximumSize(const std::filesystem::path& run) {
    recording::Options options;options.file=run/"clip.avi";options.width=1920;options.height=1080;options.audio=false;
    options.maximumBytes=2047ULL*1024*1024;
    need(std::filesystem::space(run).available>=8ULL*1024*1024*1024,"Maximum-size qualification requires 8 GiB free; no cleanup attempted");
    auto pixels=image(options.width,options.height);const auto original=pixels.rgba;
    const auto begin=recording::Clock::now();recording::Session session(options,begin);
    for(unsigned n=0;n<600;++n) {
        const auto s=session.statistics();if(s.phase==recording::Phase::completed||s.phase==recording::Phase::failed||s.phase==recording::Phase::finalizing)break;
        waitRoom(session);
        if(!session.video(pixels,begin+interval(n,options.rate),n+1))break;
    }
    session.stop();session.wait();const auto s=session.statistics();
    const auto payload=std::uint64_t(options.width)*options.height*3;
    need(s.phase==recording::Phase::completed&&s.message=="Recording byte limit reached","Maximum configured byte limit was not reached/finalized");
    need(s.bytes<=options.maximumBytes&&options.maximumBytes-s.bytes<payload+65536,"File does not reach the maximum byte boundary safely");
    need(pixels.rgba==original&&s.maximumQueueDepth<=4,"Size campaign changed input or exceeded queue bound");
    return {{"statistics",statistics(s)},{"rate",options.rate},{"width",options.width},{"height",options.height},
        {"maximumBytes",options.maximumBytes},{"clock","controlled owned timestamps; actual approximately 2-GiB file IO"},
        {"wallSeconds",std::chrono::duration<double>(recording::Clock::now()-begin).count()}};
}
nlohmann::json pressure(const std::filesystem::path& run) {
    recording::Options options;options.file=run/"clip.avi";options.width=1920;options.height=1080;options.rate=60;
    options.audio=false;options.maximumBytes=16*1024*1024;
    const auto begin=recording::Clock::now();recording::Session session(options,begin);const auto pixels=image(1920,1080);
    for(unsigned n=0;n<64;++n)static_cast<void>(session.video(pixels,begin+interval(n,60),n+1));
    session.stop();session.wait();const auto s=session.statistics();
    need(s.phase==recording::Phase::completed&&s.frames>0&&s.maximumQueueDepth<=4&&s.bytes<=options.maximumBytes,"Pressure finalization/bounds differ");
    need(s.queueDropped>0&&s.maximumQueueDepth==4,"Queue pressure was not actually observed; do not qualify it");
    return {{"statistics",statistics(s)},{"rate",60},{"width",1920},{"height",1080},{"maximumBytes",options.maximumBytes},
        {"clock","controlled owned timestamps, unpaced burst; actual queue drops required"}};
}
nlohmann::json audioEpoch(const std::filesystem::path& run) {
    recording::Options options;options.file=run/"clip.avi";options.width=64;options.height=48;
    const auto begin=recording::Clock::now();recording::Session session(options,begin);auto pixels=image(64,48);
    std::vector<float> pcm(3200,.25F);const auto original=pcm;
    session.audio(pcm,begin,1);need(session.video(pixels,begin,1),"Epoch baseline video rejected");
    session.audio(pcm,begin+34ms,2);need(session.video(pixels,begin+34ms,2),"Epoch continuation rejected");
    session.stop();session.wait();const auto s=session.statistics();
    need(s.phase==recording::Phase::completed&&s.audioDiscontinuities==1&&pcm==original,"Epoch observation modified source or concealed discontinuity");
    return {{"statistics",statistics(s)},{"rate",30},{"width",64},{"height",48},{"maximumBytes",options.maximumBytes},
        {"clock","controlled owned PCM epoch transition; not a device-clock repair"}};
}
}
int main(int argc,char** argv) {
    if(argc!=3){std::cerr<<"Expected mode and private work parent\n";return 2;}
    const std::string mode=argv[1];
    if(mode!="logical30"&&mode!="logical60"&&mode!="duration30"&&mode!="duration60"&&mode!="maxsize"&&mode!="pressure"&&mode!="epoch"&&mode!="abrupt")return 2;
    std::filesystem::path run;nlohmann::json report={{"format","mrr-private-startup-report"},{"version",1},{"case","M29 owned recorder qualification"},
        {"mode",mode},{"status","FAIL"},{"nativeExecutionCalls",0},{"nativeStateCalls",0},{"physicalAudioDevice",false}};
    try {
        auto parent=std::filesystem::absolute(argv[2]);std::filesystem::create_directories(parent);project::safeRoot(parent);
        run=parent/(mode+"-"+project::token());need(std::filesystem::create_directory(run),"New recording evidence required");
        if(mode.starts_with("duration")||mode.starts_with("logical"))report["observation"]=duration(run,mode.ends_with("30")?30:60,mode.starts_with("duration"));
        else if(mode=="maxsize")report["observation"]=maximumSize(run);
        else if(mode=="pressure")report["observation"]=pressure(run);
        else if(mode=="epoch")report["observation"]=audioEpoch(run);
        else {
            recording::Options options;options.file=run/"clip.avi";options.width=64;options.height=48;options.audio=false;
            recording::Session session(options);need(session.video(image(64,48),recording::Clock::now(),1),"Abrupt fixture initial video rejected");
            const auto deadline=recording::Clock::now()+3s;
            while(session.statistics().frames<1){need(recording::Clock::now()<deadline,"First-frame boundary not reached");std::this_thread::sleep_for(1ms);}
            report["boundary"]="After first worker-encoded frame, before stop/finalization; no serializer or native process";
            report["status"]="EXPECTED_INTERRUPTION";project::atomicJson(run,"boundary.private.json",report);
            std::cout<<(run/"boundary.private.json").generic_string()<<std::endl;std::_Exit(23);
        }
        report["status"]="PASS";
    }catch(const std::exception& error){report["error"]=error.what();std::cerr<<error.what()<<'\n';}
    report["processMetrics"]=recording_tests::processMetrics();
    if(!run.empty())try{project::atomicJson(run,"result.private.json",report);std::cout<<(run/"result.private.json").generic_string()<<'\n';}
    catch(const std::exception& error){std::cerr<<"Recording evidence: "<<error.what()<<'\n';return 1;}
    return report["status"]=="PASS"?0:1;
}
