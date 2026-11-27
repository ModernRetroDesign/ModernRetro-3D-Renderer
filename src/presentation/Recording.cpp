// SPDX-License-Identifier: MIT
#include "Avi.hpp"
#include "../project/ProjectIo.hpp"
#include <algorithm>
#include <cmath>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
namespace mrr::recording {
namespace {
constexpr unsigned videoQueueLimit=4,audioFrameLimit=96000;
void demand(bool b,const char *why){if(!b)throw std::runtime_error(why);}
struct Hub {std::mutex mutex;std::weak_ptr<Session> session;};
Hub &hub(){static Hub h;return h;}
}
void validate(const Options &o) {
    demand(o.width>0&&o.height>0&&o.width<=1920&&o.height<=1080,"Recording supports actual render dimensions up to 1920 x 1080");
    demand(o.rate==30||o.rate==60,"Recording frame rate must be 30 or 60");
    demand(o.maximumSeconds>0&&o.maximumSeconds<=120,"Recording duration must be 1..120 seconds");
    demand(o.maximumBytes>=1024*1024&&o.maximumBytes<=2ULL*1024*1024*1024-1024*1024,"Recording file bound must be 1 MiB through 2047 MiB");
    demand(o.file.extension()==".avi"&&!o.file.filename().empty(),"Recording output must use a new .avi filename");
}
struct Session::Impl {
    Options options;Clock::time_point origin,pauseStart;Clock::duration pausedTime{};
    mutable std::mutex mutex;std::condition_variable ready;std::thread worker;
    Statistics stats;bool stopping{},paused{};std::string fatal;
    std::int64_t lastQueued=-1;
    std::uint64_t firstVideoIndex{};
    double firstVideoActiveSeconds{};
    struct Video {RgbaImage image;std::uint64_t index{},source{};};std::deque<Video> videos;
    struct Audio {std::int64_t start{};std::vector<float> values;std::size_t offset{};};std::deque<Audio> audio;
    std::size_t queuedAudioFrames{};
    bool audioPrimed{};std::uint64_t audioEpoch{};std::int64_t audioEnd{};
    std::unique_ptr<Avi> avi;
    Impl(Options o,Clock::time_point start):options(std::move(o)),origin(start) {
        validate(options);options.file=std::filesystem::absolute(options.file).lexically_normal();
        project::safeRoot(options.file.parent_path());
        demand(!std::filesystem::exists(options.file.string()+".session.json"),"Recording session metadata already exists");
        const auto space=std::filesystem::space(options.file.parent_path());
        demand(space.available>=16ULL*1024*1024,"Recording needs at least 16 MiB free disk space");
        avi=std::make_unique<Avi>(options);worker=std::thread([this]{run();});
    }
    Clock::duration elapsed(Clock::time_point t) const {
        auto d=t-origin-pausedTime;if(paused&&t>pauseStart)d-=t-pauseStart;
        return std::max(d,Clock::duration::zero());
    }
    std::uint64_t index(Clock::time_point t,unsigned rate) const {
        // Select host recording intervals with integer arithmetic. A binary
        // floating conversion can put an exact boundary (4.1 s at 30 FPS) in
        // the preceding interval. This never changes an emulator/device clock.
        const auto active=elapsed(t);
        const auto seconds=std::chrono::duration_cast<std::chrono::seconds>(active);
        const auto fraction=std::chrono::duration_cast<std::chrono::nanoseconds>(active-seconds);
        return std::uint64_t(seconds.count())*rate+std::uint64_t(fraction.count())*rate/1000000000ULL;
    }
    std::vector<std::int16_t> pcm(std::uint64_t frame) {
        const auto count=48000/options.rate;std::vector<std::int16_t> result(std::size_t(count)*2,0);
        const auto begin=std::int64_t(frame*count),end=begin+count;std::int64_t cursor=begin;
        std::scoped_lock lock(mutex);
        while(!audio.empty()) {
            auto &p=audio.front();auto position=p.start+std::int64_t(p.offset/2);
            const auto available=(p.values.size()-p.offset)/2;
            if(position>=end)break;
            const auto trim=std::min<std::size_t>(available,std::size_t(std::max<std::int64_t>(0,cursor-position)));
            p.offset+=trim*2;queuedAudioFrames-=trim;stats.trimmedAudioFrames+=trim;position+=std::int64_t(trim);
            if(p.offset==p.values.size()){audio.pop_front();continue;}
            if(position>=end)break;
            const auto first=std::max(position,cursor);stats.silenceFrames+=std::uint64_t(first-cursor);
            const auto n=std::min<std::int64_t>(std::int64_t((p.values.size()-p.offset)/2),end-first);
            for(std::int64_t j=0;j<n*2;++j) {
                const auto v=std::clamp(p.values[p.offset+std::size_t(j)],-1.F,1.F);
                result[std::size_t(first-begin)*2+std::size_t(j)]=std::int16_t(std::lround(v*32767.F));
            }
            cursor=first+n;p.offset+=std::size_t(n)*2;queuedAudioFrames-=std::size_t(n);
            if(p.offset==p.values.size())audio.pop_front();
            if(cursor==end)break;
        }
        stats.silenceFrames+=std::uint64_t(end-cursor);return result;
    }
    void metadata() {
        nlohmann::json j;
        {std::scoped_lock lock(mutex);
        j={{"format","mrr-private-recording-session"},{"version",1},
            {"videoCodec","AVI 1.0 uncompressed BGR24, lossless RGB, opaque SDR sRGB bytes"},
            {"audioCodec",options.audio?"PCM signed 16-bit little endian, 48000 Hz stereo":"disabled"},
            {"clock","steady host presentation API return; no physical scanout claim"},
            {"policy","CFR host-time selection; begin at the first observed video interval and trim both tracks equally; explicit held output duplicates only after an observed image; pause time removed; no emulator timing/state changes"},
            {"audioPolicy","Accepted mixed PCM follows a continuous 48 kHz sample clock within each output epoch. First packet anchors to host enqueue plus estimated queue lead. Pause discards unencoded queued PCM at/after the cut; already encoded boundary audio has at most one video-frame quantization. Resume/clear/device epochs or clock errors over 100 ms re-anchor; gaps/overlaps are explicit. This is not a physical playback latency measurement."},
            {"width",options.width},{"height",options.height},{"rate",options.rate},{"maximumSeconds",options.maximumSeconds},
            {"maximumBytes",options.maximumBytes},{"frames",stats.frames},{"sourcePublications",stats.sourceFrames},
            {"firstRendererPublication",stats.firstSource},{"lastRendererPublication",stats.lastSource},
            {"omittedLeadingVideoIntervals",firstVideoIndex},
            {"timelineOffsetSeconds",double(firstVideoIndex)/options.rate},
            {"firstVideoSourceActiveSeconds",firstVideoActiveSeconds},
            {"duplicates",stats.duplicated},{"rateSelectedOut",stats.rateSelectedOut},{"queueDropped",stats.queueDropped},
            {"audioFramesReceived",stats.audioFrames},{"silenceFrames",stats.silenceFrames},{"trimmedAudioFrames",stats.trimmedAudioFrames},
            {"audioOverflows",stats.audioOverflows},{"maximumQueueDepth",stats.maximumQueueDepth},
            {"audioTailFramesNotEncoded",queuedAudioFrames},
            {"audioObservedClockJitterFrames",stats.audioClockJitterFrames},{"audioDiscontinuities",stats.audioDiscontinuities},
            {"workerMilliseconds",stats.workerMilliseconds},{"maximumWorkerMilliseconds",stats.maximumWorkerMilliseconds},
            {"durationSeconds",double(stats.frames)/options.rate},{"bytes",stats.bytes},{"pauses",stats.pauses},
            {"sha256",stats.sha256},
            {"message",stats.message},{"nativeStatesUsed",false},{"upstreamChanges",false}};
        }
        const auto root=options.file.parent_path(),path=project::confined(root,options.file.filename().string()+".session.json");
        const auto stage=project::confined(root,".recording-meta-"+project::token()+".tmp");
        project::writeNew(stage,j.dump(2)+"\n");project::publishNewFile(stage,path);
    }
    void run() noexcept {
        try {
            RgbaImage previous;
            for(;;) {
                Video item;std::uint64_t sourceBase{};
                {std::unique_lock lock(mutex);ready.wait(lock,[&]{return stopping||!videos.empty();});
                    if(!fatal.empty())throw std::runtime_error(fatal);
                    if(videos.empty()&&stopping)break;
                    item=std::move(videos.front());videos.pop_front();stats.queueDepth=unsigned(videos.size());sourceBase=firstVideoIndex;}
                std::uint64_t next;{std::scoped_lock lock(mutex);next=stats.frames;}
                demand(item.index>=sourceBase,"Recording source timestamp precedes its first video interval");
                const auto target=item.index-sourceBase;
                demand(target>=next&&target-next<=options.rate*2,"Recording presentation gap exceeds two seconds; incomplete stage retained");
                bool limit{};
                while(next<=target) {
                    const auto begin=Clock::now();const bool duplicate=next!=target;
                    demand(!duplicate||!previous.rgba.empty(),"Recording cannot fill time before the first observed image");
                    const auto &image=duplicate?previous:item.image;
                    const auto bytes=std::size_t((options.width*3+3)&~3U)*options.height;
                    if(!avi->fits(bytes,options.audio?std::size_t(48000/options.rate)*4:0)) {limit=true;break;}
                    // Both tracks use the same original source interval. Only
                    // unobserved leading time is omitted; PCM is not retimed.
                    auto samples=options.audio?pcm(next+sourceBase):std::vector<std::int16_t>{};avi->frame(image,samples);
                    const auto milliseconds=std::chrono::duration<double,std::milli>(Clock::now()-begin).count();
                    {std::scoped_lock lock(mutex);++stats.frames;stats.duplicated+=duplicate;
                        stats.workerMilliseconds+=milliseconds;stats.maximumWorkerMilliseconds=std::max(stats.maximumWorkerMilliseconds,milliseconds);
                        stats.bytes=stats.frames*(bytes+(options.audio?std::size_t(48000/options.rate)*4:0));}
                    ++next;
                }
                previous=std::move(item.image);
                if(limit){std::scoped_lock lock(mutex);stopping=true;stats.phase=Phase::finalizing;stats.message="Recording byte limit reached";stats.queueDropped+=videos.size();videos.clear();stats.queueDepth=0;break;}
            }
            const auto bytes=avi->finish();
            {std::scoped_lock lock(mutex);stats.bytes=bytes;stats.elapsedSeconds=double(stats.frames)/options.rate;}
            try {
                auto digest=project::fileSha256(options.file,options.maximumBytes);
                std::scoped_lock lock(mutex);stats.sha256=std::move(digest);
            }catch(const std::exception &e){std::scoped_lock lock(mutex);stats.message=std::string("Video finalized; integrity digest unavailable: ")+e.what();}
            // No producers are accepted after stop; this worker owns metadata publication.
            try{metadata();}catch(const std::exception &e){std::scoped_lock lock(mutex);stats.message=std::string("Video finalized; session metadata failed: ")+e.what();}
            {std::scoped_lock lock(mutex);stats.phase=Phase::completed;if(stats.message.empty())stats.message="Recording finalized and safely published";}
        }catch(const std::exception &e){std::scoped_lock lock(mutex);stopping=true;stats.phase=Phase::failed;stats.message=e.what();}
        catch(...){std::scoped_lock lock(mutex);stopping=true;stats.phase=Phase::failed;stats.message="Recording failed; private incomplete stage retained";}
    }
};
Session::Session(Options options,Clock::time_point origin):impl_(std::make_unique<Impl>(std::move(options),origin)){}
Session::~Session(){stop();wait();}
const Options &Session::options() const{return impl_->options;}
bool Session::wantsFrame(Clock::time_point t) const {
    auto &s=*impl_;std::scoped_lock lock(s.mutex);
    return !s.stopping&&!s.paused&&s.videos.size()<videoQueueLimit&&std::int64_t(s.index(t,s.options.rate))>s.lastQueued;
}
bool Session::video(RgbaImage image,Clock::time_point t,std::uint64_t publication) {
    auto &s=*impl_;std::scoped_lock lock(s.mutex);if(s.stopping||s.paused)return false;
    if(image.width!=s.options.width||image.height!=s.options.height||image.rgba.size()!=std::size_t(image.width)*image.height*4) {
        s.fatal="Recording render dimensions changed; incomplete stage retained";s.stopping=true;s.ready.notify_one();return false;
    }
    const auto i=s.index(t,s.options.rate);
    if(std::int64_t(i)<=s.lastQueued){++s.stats.rateSelectedOut;return false;}
    if(s.stats.sourceFrames==0&&i>std::uint64_t(s.options.rate)*2){s.fatal="Recording first video publication exceeds two seconds; incomplete stage retained";s.stopping=true;s.ready.notify_one();return false;}
    const auto base=s.stats.sourceFrames?s.firstVideoIndex:i;
    if(i-base>=std::uint64_t(s.options.rate)*s.options.maximumSeconds){s.stopping=true;s.stats.phase=Phase::finalizing;s.stats.message="Recording duration limit reached";s.ready.notify_one();return false;}
    if(s.videos.size()>=videoQueueLimit){++s.stats.queueDropped;return false;}
    if(s.stats.sourceFrames==0){
        s.firstVideoIndex=i;s.firstVideoActiveSeconds=std::chrono::duration<double>(s.elapsed(t)).count();
        if(i)s.stats.message="Recording begins at the first observed video interval; unobserved leading time omitted from both tracks";
    }
    s.lastQueued=std::int64_t(i);s.videos.push_back({std::move(image),i,publication});
    if(s.stats.sourceFrames++==0)s.stats.firstSource=publication;s.stats.lastSource=publication;
    s.stats.queueDepth=unsigned(s.videos.size());s.stats.maximumQueueDepth=std::max(s.stats.maximumQueueDepth,s.stats.queueDepth);
    s.stats.elapsedSeconds=std::chrono::duration<double>(s.elapsed(t)).count()-double(s.firstVideoIndex)/s.options.rate;s.ready.notify_one();return true;
}
void Session::audio(std::span<const float> stereo,Clock::time_point t,std::uint64_t epoch) {
    auto &s=*impl_;if(!s.options.audio||stereo.empty()||stereo.size()%2||stereo.size()>96000)return;
    if(!std::ranges::all_of(stereo,[](float v){return std::isfinite(v);}))return;
    std::scoped_lock lock(s.mutex);if(s.stopping||s.paused)return;
    if(stereo.size()/2>audioFrameLimit-s.queuedAudioFrames){++s.stats.audioOverflows;return;}
    const auto observed=std::int64_t(s.index(t,48000));auto start=observed;
    if(s.audioPrimed&&s.audioEpoch==epoch) {
        const auto jitter=std::uint64_t(std::abs(observed-s.audioEnd));
        s.stats.audioClockJitterFrames=std::max(s.stats.audioClockJitterFrames,jitter);
        if(jitter<=4800)start=s.audioEnd;
        else ++s.stats.audioDiscontinuities;
    } else if(s.audioPrimed)++s.stats.audioDiscontinuities;
    s.audio.push_back({start,{stereo.begin(),stereo.end()},0});
    s.audioPrimed=true;s.audioEpoch=epoch;s.audioEnd=start+std::int64_t(stereo.size()/2);
    s.queuedAudioFrames+=stereo.size()/2;s.stats.audioFrames+=stereo.size()/2;
}
void Session::pause(bool value,Clock::time_point t) {
    auto &s=*impl_;std::scoped_lock lock(s.mutex);if(s.stopping||s.paused==value)return;
    if(value){
        const auto cut=std::int64_t(s.index(t,48000));
        // These are recorder-owned copies. Queued output can lead the current
        // presentation clock; retaining that tail would mask newly resumed PCM.
        // Keep pre-cut samples still needed by the worker, never rewrite an
        // already encoded frame or touch the original output/device queue.
        for(auto p=s.audio.begin();p!=s.audio.end();) {
            const auto consumed=std::int64_t(p->offset/2),total=std::int64_t(p->values.size()/2);
            const auto retained=std::clamp(cut-p->start,consumed,total);
            const auto discarded=std::size_t(total-retained);
            s.queuedAudioFrames-=discarded;s.stats.trimmedAudioFrames+=discarded;
            p->values.resize(std::size_t(retained)*2);
            if(p->values.size()==p->offset)p=s.audio.erase(p);else ++p;
        }
        s.pauseStart=t;s.paused=true;s.stats.phase=Phase::paused;++s.stats.pauses;s.audioPrimed=false;
    }
    else {s.pausedTime+=t-s.pauseStart;s.paused=false;s.stats.phase=Phase::recording;}
}
void Session::stop(std::string message) {
    auto &s=*impl_;std::scoped_lock lock(s.mutex);s.stopping=true;
    if(!message.empty()&&s.stats.phase!=Phase::completed&&s.stats.phase!=Phase::failed)s.stats.message=message.substr(0,1024);
    if(s.stats.phase!=Phase::completed&&s.stats.phase!=Phase::failed)s.stats.phase=Phase::finalizing;s.ready.notify_one();
}
void Session::wait(){if(impl_->worker.joinable())impl_->worker.join();}
void Session::fail(std::string message) {
    auto &s=*impl_;std::scoped_lock lock(s.mutex);if(s.stopping)return;
    s.fatal=message.substr(0,1024);s.stopping=true;s.stats.phase=Phase::finalizing;s.ready.notify_one();
}
Statistics Session::statistics()const {auto &s=*impl_;std::scoped_lock lock(s.mutex);return s.stats;}
void activeAudio(std::weak_ptr<Session> value){auto &h=hub();std::scoped_lock lock(h.mutex);h.session=std::move(value);}
void mixedAudio(std::span<const float> stereo,Clock::time_point firstSample,std::uint64_t epoch) noexcept {
    try{std::shared_ptr<Session> session;{auto &h=hub();std::scoped_lock lock(h.mutex);session=h.session.lock();}
        if(session)session->audio(stereo,firstSample,epoch);}catch(...){} // Observation never changes audio delivery.
}
} // namespace mrr::recording
