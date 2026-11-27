// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/Ps1Graphics.hpp>
#include "AresBridge.h"
#include <algorithm>
#include <bit>
#include <chrono>
#include <cmath>
#include <stdexcept>

namespace mrr {
namespace {
constexpr unsigned maximumAge=4;
constexpr float maximumProjectionError=2;
// Pinned ares/PS1 Flag: bit12 is depth-cue IR0 saturation. It does not
// invalidate the recorded screen projection. All other reported flags remain
// conservative rejection evidence; no native flag/register is changed.
constexpr std::uint32_t depthCueSaturation=1U<<12;
struct Point {
    Vec3 input, transformed;
    std::array<std::uint32_t,11> transform{};
    unsigned operation{}, inputSlot{}, submitted{}, pc{};
    float error{};
};
using Pixel=std::array<int,2>;
using Points=std::map<Pixel,std::vector<Point>>;
int half(std::uint32_t v) {return int(std::bit_cast<std::int16_t>(std::uint16_t(v)));}
double signedWord(std::uint32_t v) {return double(std::bit_cast<std::int32_t>(v));}
int drawOffset(std::uint32_t v) {return int(v&1023)-int(v&1024);}
Points points(std::span<const Ps1GteObservation> source) {
    Points result;
    for(unsigned i=0;i<source.size();++i) {
        const auto& g=source[i];const auto op=g.instruction&63;
        // Restrict reconstruction algebra to supported, unsaturated recorded
        // RTPS/RTPT projections. This does not emulate or alter the GTE.
        if(g.sequence!=i || (op!=1 && op!=48) || !(g.instruction&(1U<<19)) ||
           (g.controlAfter[31]&~depthCueSaturation) || !(g.controlBefore[26]&65535)) continue;
        std::array<double,9> r{};
        for(unsigned k=0;k<9;++k)
            r[k]=half(g.controlBefore[k/2]>>(16*(k%2)))/4096.;
        std::array<std::uint32_t,11> native{};
        std::copy_n(g.controlBefore.begin(),8,native.begin());
        native[8]=g.controlBefore[24];native[9]=g.controlBefore[25];native[10]=g.controlBefore[26]&65535;
        for(unsigned j=0;j<(op==48?3U:1U);++j) {
            const std::array<double,3> input{double(half(g.dataBefore[j*2])),
                double(half(g.dataBefore[j*2]>>16)),double(half(g.dataBefore[j*2+1]))};
            std::array<double,3> view{};
            for(unsigned axis=0;axis<3;++axis) {
                view[axis]=signedWord(g.controlBefore[5+axis]);
                for(unsigned k=0;k<3;++k)view[axis]+=r[axis*3+k]*input[k];
            }
            if(view[2]<=0 || std::ranges::any_of(view,[](double n){return !std::isfinite(n)||std::abs(n)>1e6;}))continue;
            const auto packed=g.dataAfter[op==48?12+j:14];
            const Pixel screen{half(packed),half(packed>>16)};
            const double h=native[10],x=signedWord(native[8])/65536.+h*view[0]/view[2],
                y=signedWord(native[9])/65536.+h*view[1]/view[2];
            const auto error=std::hypot(x-screen[0],y-screen[1]);
            if(!std::isfinite(error)||error>maximumProjectionError)continue;
            Point p;
            p.input={float(input[0]),float(input[1]),float(input[2])};
            p.transformed={float(view[0]),float(view[1]),float(view[2])};
            p.transform=native;p.operation=i;p.inputSlot=j;p.submitted=g.submittedPrimitives;p.pc=g.pc;p.error=float(error);
            result[screen].push_back(std::move(p));
        }
    }
    return result;
}
bool sameCoordinate(const Point& a,const Point& b) {
    return a.input==b.input && a.transformed==b.transformed && a.transform==b.transform;
}
}
void Ps1ProjectionAssociator::clear() noexcept {
    history_.clear();context_.clear();cached_.reset();frame_.reset();serial_=0;
}
std::shared_ptr<const SourceProjectionEvidence> Ps1ProjectionAssociator::observe(
    std::uint64_t frame,std::string_view context,const Ps1Capture& capture) {
    if(!frame||!capture.serial||context.empty()||capture.transforms.size()>MRR_PS1_GTE_LIMIT||capture.primitives.size()>MRR_PS1_DRAW_LIMIT)
        throw std::runtime_error("PS1 projection observation identity/budget exceeded");
    if(context_!=context || (frame_ && (frame<*frame_ || capture.serial<serial_))) clear();
    context_=context;
    if(frame_ && *frame_==frame) {
        if(serial_!=capture.serial)
            throw std::runtime_error("PS1 capture changed within one observation frame");
        return cached_;
    }
    if(frame_ && capture.serial==serial_) {
        // A repeated sealed packet does not acquire a new observation identity.
        // Withhold association evidence until a fresh interval arrives.
        history_.clear();frame_=frame;
        auto empty=std::make_shared<SourceProjectionEvidence>();empty->sourceFrame=frame;
        cached_=std::move(empty);return cached_;
    }
    frame_=frame;serial_=capture.serial;
    const auto start=std::chrono::steady_clock::now();
    history_.push_back({frame,capture.serial,capture.dropped,capture.transforms});
    while(!history_.empty() && frame-history_.front().frame>maximumAge)history_.pop_front();
    auto result=std::make_shared<SourceProjectionEvidence>();result->sourceFrame=frame;
    for(const auto& interval:history_) {
        if(interval.dropped)++result->incompleteCaptures;
        const auto source=points(interval.transforms);
        SourceProjectionAge age;age.age=unsigned(frame-interval.frame);age.observationFrame=interval.frame;
        for(const auto& primitive:capture.primitives) {
            if(primitive.kind!=SourcePrimitiveKind::triangle && primitive.kind!=SourcePrimitiveKind::quad)continue;
            if(primitive.vertexCount<3 || primitive.vertexCount>4 || primitive.transformCount>MRR_PS1_GTE_LIMIT)
                throw std::runtime_error("Invalid PS1 projection primitive");
            SourceProjectionCandidate candidate;
            candidate.observationFrame=interval.frame;candidate.age=age.age;
            candidate.primitive=primitive.order;candidate.vertexCount=primitive.vertexCount;
            bool coherent=true;std::optional<std::array<std::uint32_t,11>> transform;
            for(unsigned v=0;v<primitive.vertexCount;++v) {
                ++age.vertices;
                const auto x=primitive.positions[v].x-drawOffset(primitive.nativeState[9]),
                    y=primitive.positions[v].y-drawOffset(primitive.nativeState[10]);
                if(!std::isfinite(x)||!std::isfinite(y)||std::abs(x)>32768||std::abs(y)>32768||
                   std::floor(x)!=x||std::floor(y)!=y) {coherent=false;continue;}
                const auto found=source.find({int(x),int(y)});
                if(found==source.end()) {coherent=false;continue;}
                const Point* match{};bool ambiguous=false;
                for(const auto& point:found->second) {
                    // Current-interval operations must causally precede this
                    // GPU submission. Older intervals need no invented reindex.
                    if(!age.age && (point.operation>=primitive.transformCount || point.submitted>primitive.order))continue;
                    if(!match)match=&point;
                    else if(!sameCoordinate(*match,point))ambiguous=true;
                }
                if(!match) {coherent=false;continue;}
                ++age.matchedVertices;
                if(ambiguous) {++age.ambiguousVertices;coherent=false;continue;}
                if(transform && *transform!=match->transform)coherent=false;
                transform=match->transform;
                candidate.transform=match->transform;candidate.input[v]=match->input;
                candidate.transformed[v]=match->transformed;candidate.operation[v]=match->operation;
                candidate.inputSlot[v]=match->inputSlot;
                candidate.programCounter[v]=match->pc;
                candidate.maximumError=std::max(candidate.maximumError,match->error);
            }
            if(coherent) {++age.coherentPrimitives;result->candidates.push_back(std::move(candidate));}
        }
        result->ages.push_back(age);
    }
    result->milliseconds=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    cached_=std::move(result);return cached_;
}
} // namespace mrr
