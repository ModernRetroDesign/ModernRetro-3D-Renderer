// SPDX-License-Identifier: MIT
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>
#include <ModernRetro3dRenderer/Recording.hpp>
#include <ModernRetro3dRenderer/RemasterProject.hpp>
#include <nlohmann/json.hpp>
#include <fstream>
#include <cmath>
#include <thread>
using namespace mrr;
using namespace std::chrono_literals;
namespace {
recording::Options options(std::string name="original.avi") {
    static unsigned sequence{};
    auto p=std::filesystem::current_path()/"out"/("m28-recording-"+std::to_string(recording::Clock::now().time_since_epoch().count())+"-"+std::to_string(++sequence));
    std::filesystem::create_directories(p);
    recording::Options o;o.file=p/name;o.width=64;o.height=48;return o;
}
RgbaImage frame(unsigned marker) {
    RgbaImage i{64,48,std::vector<std::uint8_t>(64*48*4,255)};
    for(unsigned y=0;y<48;++y)for(unsigned x=0;x<64;++x) {
        const auto p=(std::size_t(y)*64+x)*4;i.rgba[p]=std::uint8_t(x*4);i.rgba[p+1]=std::uint8_t(y*5);i.rgba[p+2]=std::uint8_t(marker);
    }return i;
}
std::vector<std::int16_t> decodedPcm(const std::filesystem::path &file) {
    const auto data=project::readFile(file,1024*1024);
    const auto le32=[&](std::size_t at){REQUIRE(at+4<=data.size());std::uint32_t v{};
        for(unsigned n=0;n<4;++n)v|=std::uint32_t(static_cast<unsigned char>(data[at+n]))<<(n*8);return v;};
    REQUIRE(data.substr(0,4)=="RIFF");REQUIRE(data.substr(8,4)=="AVI ");REQUIRE(le32(4)+8==data.size());
    std::vector<std::int16_t> samples;
    for(std::size_t top=12;top+8<=data.size();) {
        const auto end=top+8+le32(top+4);REQUIRE(end<=data.size());
        if(data.substr(top,4)=="LIST"&&data.substr(top+8,4)=="movi")
            for(std::size_t p=top+12;p+8<=end;) {
                const auto count=le32(p+4);REQUIRE(p+8+count<=end);
                if(data.substr(p,4)=="01wb") {
                    REQUIRE(count%4==0);
                    for(std::size_t n=p+8;n<p+8+count;n+=2) {
                        const auto word=unsigned(static_cast<unsigned char>(data[n]))|
                            (unsigned(static_cast<unsigned char>(data[n+1]))<<8);
                        samples.push_back(std::int16_t(word<32768?int(word):int(word)-65536));
                    }
                }
                p+=8+count+(count&1);
            }
        top=end+((end-top-8)&1);
    }
    return samples;
}
}
TEST_CASE("Real AVI finalization uses CFR duplicates, synchronized PCM and exclusive publication") {
    auto o=options();const auto time=recording::Clock::now();
    auto r=std::make_shared<recording::Session>(o,time);
    std::vector<float> pcm(4800*2);
    for(std::size_t n=0;n<pcm.size()/2;++n)pcm[n*2]=pcm[n*2+1]=.25F*std::sin(float(n)*.1F);
    const auto original=pcm;recording::activeAudio(r);recording::mixedAudio(pcm,time);CHECK(pcm==original);
    CHECK(r->video(frame(10),time,17));CHECK(r->video(frame(200),time+67ms,19));
    r->stop();r->wait();const auto s=r->statistics();
    CHECK_MESSAGE(s.phase==recording::Phase::completed,s.message);CHECK(s.frames==3);CHECK(s.duplicated==1);
    CHECK(s.sourceFrames==2);CHECK(s.firstSource==17);CHECK(s.lastSource==19);CHECK(s.audioFrames==4800);
    CHECK(s.silenceFrames==0);CHECK(s.maximumQueueDepth<=4);
    REQUIRE(std::filesystem::exists(o.file));CHECK(std::filesystem::file_size(o.file)==s.bytes);
    const auto metadata=project::readFile(o.file.string()+".session.json",16384);
    CHECK(metadata.find("mrr-private-recording-session")!=std::string::npos);
    CHECK_THROWS(recording::Session(o));
    recording::activeAudio({});
}
TEST_CASE("Host clock selection preserves an exact 4.1-second recording boundary") {
    auto o=options();o.audio=false;o.maximumBytes=16ULL*1024*1024;
    const auto start=recording::Clock::now();recording::Session session(o,start);
    for(unsigned n=0;n<=41;++n) {
        const auto deadline=recording::Clock::now()+5s;
        while(session.statistics().queueDepth>=2) {
            REQUIRE(recording::Clock::now()<deadline);std::this_thread::sleep_for(1ms);
        }
        REQUIRE(session.video(frame(n),start+std::chrono::milliseconds(n*100),n+1));
    }
    session.stop();session.wait();const auto stats=session.statistics();
    REQUIRE_MESSAGE(stats.phase==recording::Phase::completed,stats.message);
    CHECK(stats.sourceFrames==42);CHECK(stats.frames==124);CHECK(stats.duplicated==82);
    CHECK(stats.maximumQueueDepth<=4);CHECK(stats.rateSelectedOut==0);
}
TEST_CASE("Recording pause compresses host time without stepping or changing any source") {
    auto o=options();o.audio=false;const auto t=recording::Clock::now();recording::Session r(o,t);
    CHECK(r.video(frame(10),t,1));r.pause(true,t+10ms);CHECK_FALSE(r.video(frame(20),t+20ms,2));
    r.pause(false,t+1010ms);CHECK(r.video(frame(30),t+1034ms,3));r.stop();r.wait();
    CHECK_MESSAGE(r.statistics().phase==recording::Phase::completed,r.statistics().message);
    CHECK(r.statistics().frames==2);CHECK(r.statistics().pauses==1);CHECK(r.statistics().audioFrames==0);
}
TEST_CASE("A delayed first video starts both tracks at the same observed source interval") {
    unsigned rate{};
    SUBCASE("30 FPS"){rate=30;}
    SUBCASE("60 FPS"){rate=60;}
        auto o=options();o.rate=rate;CAPTURE(rate);CAPTURE(o.file);
        const auto t=recording::Clock::now();recording::Session r(o,t);
        std::vector<float> audio(24000*2,.25F);
        for(unsigned n=4800;n<24000;++n)audio[n*2]=audio[n*2+1]=-.5F;
        const auto original=audio;r.audio(audio,t,7);
        const auto first=100ms+1ns;
        const auto interval=std::chrono::nanoseconds(1000000000ULL/rate+1);
        REQUIRE(r.video(frame(10),t+first,17));
        REQUIRE(r.video(frame(200),t+first+interval,18));r.stop();r.wait();
        const auto s=r.statistics();REQUIRE_MESSAGE(s.phase==recording::Phase::completed,s.message);
        CHECK(s.frames==2);CHECK(s.duplicated==0);CHECK(s.sourceFrames==2);
        const auto pcm=decodedPcm(o.file);REQUIRE(pcm.size()==std::size_t(48000/rate)*4);
        CHECK(std::ranges::all_of(pcm,[](auto v){return v==-16384;}));
        CHECK(s.trimmedAudioFrames==4800);CHECK(audio==original);
        const auto meta=nlohmann::json::parse(project::readFile(o.file.string()+".session.json",16384));
        REQUIRE(meta.contains("omittedLeadingVideoIntervals"));REQUIRE(meta.contains("timelineOffsetSeconds"));
        CHECK(meta.at("omittedLeadingVideoIntervals")==rate/10);
        CHECK(meta.at("timelineOffsetSeconds").get<double>()==doctest::Approx(.1));
        CHECK(meta.at("firstVideoSourceActiveSeconds").get<double>()>=.1);
}
TEST_CASE("A pause before the first video uses active source time for both tracks") {
    auto o=options();const auto t=recording::Clock::now();recording::Session r(o,t);
    std::vector<float> before(1600,.25F),after(24000*2,-.5F);
    const auto originalBefore=before,originalAfter=after;
    r.audio(before,t,1);r.pause(true,t+10ms);r.pause(false,t+1010ms);
    r.audio(after,t+1010ms,1);
    REQUIRE(r.video(frame(10),t+1100ms+1ns,17));
    REQUIRE(r.video(frame(200),t+1134ms,18));r.stop();r.wait();
    const auto s=r.statistics();REQUIRE_MESSAGE(s.phase==recording::Phase::completed,s.message);
    CHECK(s.frames==2);CHECK(s.duplicated==0);CHECK(s.pauses==1);
    const auto pcm=decodedPcm(o.file);REQUIRE(pcm.size()==6400);
    CHECK(std::ranges::all_of(pcm,[](auto v){return v==-16384;}));
    CHECK(before==originalBefore);CHECK(after==originalAfter);
    const auto meta=nlohmann::json::parse(project::readFile(o.file.string()+".session.json",16384));
    CHECK(meta.at("timelineOffsetSeconds").get<double>()==doctest::Approx(.1));
    CHECK(meta.at("omittedLeadingVideoIntervals")==3);
}
TEST_CASE("A delayed first video preserves the configured encoded duration bound") {
    auto o=options();o.audio=false;o.maximumSeconds=1;
    const auto t=recording::Clock::now();recording::Session r(o,t);
    REQUIRE(r.video(frame(10),t+100ms+1ns,17));
    REQUIRE(r.video(frame(200),t+1067ms,18));
    CHECK_FALSE(r.video(frame(30),t+1101ms,19));r.stop();r.wait();
    const auto s=r.statistics();REQUIRE_MESSAGE(s.phase==recording::Phase::completed,s.message);
    CHECK(s.frames==30);CHECK(s.sourceFrames==2);CHECK(s.duplicated==28);
    CHECK(s.message.find("duration limit")!=std::string::npos);
}
TEST_CASE("An unavailable initial video cannot publish a fabricated leading clip") {
    auto o=options();const auto t=recording::Clock::now();recording::Session r(o,t);
    CHECK_FALSE(r.video(frame(10),t+2100ms,17));r.wait();
    CHECK(r.statistics().phase==recording::Phase::failed);
    CHECK(r.statistics().sourceFrames==0);CHECK_FALSE(std::filesystem::exists(o.file));
}
TEST_CASE("Buffered PCM from before a pause cannot mask resumed audio") {
    for(unsigned rate:{30U,60U})for(bool middle:{false,true}) {
        auto o=options();o.rate=rate;CAPTURE(rate);CAPTURE(middle);CAPTURE(o.file);
        const auto t=recording::Clock::now();recording::Session r(o,t);
        const auto count=48000/rate;
        const auto frameTime=std::chrono::nanoseconds(1000000000ULL/rate+1);
        const auto cut=middle?frameTime/2:frameTime;
        std::vector<float> before(4800*2,.25F),after(count*4,-.5F),paused(count*2,.75F);
        const auto immutableBefore=before,immutableAfter=after;
        r.audio(before,t,7);REQUIRE(r.video(frame(10),t,1));
        const auto deadline=recording::Clock::now()+10s;
        while(r.statistics().frames<1){REQUIRE(recording::Clock::now()<deadline);std::this_thread::yield();}
        r.pause(true,t+cut);const auto received=r.statistics().audioFrames;
        r.audio(paused,t+cut+500ms,7);CHECK(r.statistics().audioFrames==received);
        CHECK_FALSE(r.video(frame(20),t+cut+500ms,2));
        r.pause(false,t+cut+1s);r.audio(after,t+cut+1s,7);
        REQUIRE(r.video(frame(30),t+frameTime+1s,3));r.stop();r.wait();
        REQUIRE_MESSAGE(r.statistics().phase==recording::Phase::completed,r.statistics().message);
        const auto pcm=decodedPcm(o.file);REQUIRE(pcm.size()==std::size_t(count)*4);
        CHECK(std::ranges::all_of(pcm.begin(),pcm.begin()+count*2,[](auto v){return v==8192;}));
        CHECK(std::ranges::all_of(pcm.begin()+count*2,pcm.end(),[](auto v){return v==-16384;}));
        CHECK(before==immutableBefore);CHECK(after==immutableAfter);CHECK(r.statistics().pauses==1);
    }
}
TEST_CASE("Accepted PCM remains continuous under timestamp jitter and real epochs retain gaps") {
    const auto t=recording::Clock::now();auto o=options();
    recording::Session continuous(o,t);std::vector<float> block(1600,.25F);
    for(unsigned n=0;n<6;++n)continuous.audio(block,t+std::chrono::nanoseconds(std::uint64_t(n)*1000000000/60)+(n%2?5ms:0ms),1);
    REQUIRE(continuous.video(frame(1),t,1));REQUIRE(continuous.video(frame(2),t+99ms,2));continuous.stop();continuous.wait();
    REQUIRE_MESSAGE(continuous.statistics().phase==recording::Phase::completed,continuous.statistics().message);
    CHECK(continuous.statistics().silenceFrames==0);CHECK(continuous.statistics().trimmedAudioFrames==0);
    CHECK(continuous.statistics().audioClockJitterFrames>0);CHECK(continuous.statistics().audioDiscontinuities==0);
    auto other=options();recording::Session changed(other,t);std::vector<float> first(4800,.25F);
    changed.audio(first,t,1);changed.audio(block,t+80ms,2);
    REQUIRE(changed.video(frame(1),t,1));REQUIRE(changed.video(frame(2),t+99ms,2));changed.stop();changed.wait();
    REQUIRE_MESSAGE(changed.statistics().phase==recording::Phase::completed,changed.statistics().message);
    CHECK(changed.statistics().audioDiscontinuities==1);CHECK(changed.statistics().silenceFrames==1600);
}
TEST_CASE("A real byte limit closes a usable bounded file and preserves its integrity metadata") {
    auto o=options();o.audio=false;o.maximumBytes=1024*1024;
    const auto t=recording::Clock::now(),deadline=t+std::chrono::seconds(10);recording::Session r(o,t);
    for(unsigned n=0;n<200;++n) {
        if(!r.video(frame(n),t+std::chrono::nanoseconds(std::uint64_t(n)*1000000000/30+1),n))break;
        while(r.statistics().frames<=n&&r.statistics().phase==recording::Phase::recording) {
            REQUIRE(recording::Clock::now()<deadline);std::this_thread::yield();
        }
    }
    r.stop();r.wait();const auto s=r.statistics();REQUIRE_MESSAGE(s.phase==recording::Phase::completed,s.message);
    CHECK(s.bytes<=o.maximumBytes);CHECK(std::filesystem::file_size(o.file)==s.bytes);CHECK(s.frames>0);
    CHECK(s.message.find("byte limit")!=std::string::npos);
    CHECK(project::fileSha256(o.file,o.maximumBytes)==s.sha256);
}
TEST_CASE("Bad input and unfinished sessions retain private evidence and never publish a finished video") {
    auto o=options();auto bad=o;bad.width=1921;CHECK_THROWS(recording::validate(bad));bad=o;bad.rate=29;CHECK_THROWS(recording::validate(bad));
    {recording::Session empty(o);empty.stop();empty.wait();CHECK(empty.statistics().phase==recording::Phase::failed);CHECK_FALSE(std::filesystem::exists(o.file));}
    auto other=options();recording::Session r(other);auto image=frame(1);image.width=63;
    CHECK_FALSE(r.video(std::move(image),recording::Clock::now(),1));r.wait();
    CHECK(r.statistics().phase==recording::Phase::failed);CHECK_FALSE(std::filesystem::exists(other.file));
    CHECK(std::ranges::any_of(std::filesystem::directory_iterator(other.file.parent_path()),[](const auto &e){return e.path().extension()==".partial";}));
}
TEST_CASE("Capture queues remain bounded under a fast producer") {
    auto o=options();o.audio=false;const auto t=recording::Clock::now();recording::Session r(o,t);
    for(unsigned n=0;n<120;++n)r.video(frame(n),t+std::chrono::milliseconds(n*34),n);
    r.stop();r.wait();CHECK(r.statistics().maximumQueueDepth<=4);
    CHECK(r.statistics().queueDropped>0);
}
