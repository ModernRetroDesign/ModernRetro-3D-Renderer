// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/SpriteBaker.hpp>
#include <stdexcept>
#include <ModernRetro3dRenderer/AnalysisStorage.hpp>
#include <algorithm>
#include <cmath>
namespace mrr::reconstruction {
namespace {
MeshData evaluated(const character::SkeletalModel &rig,const character::Clip &clip,double time,character::RootPolicy root) {
    auto pose=character::sample(rig,clip,time,clip.loop);character::constrainRoot(rig,pose,root);
    const auto palette=character::skinPalette(rig,pose);MeshData mesh;
    for(const auto &part:rig.primitives) {
        if(part.material.texture||part.material.opacity!=1||part.material.alpha!=Material::Alpha::opaque)
            throw std::runtime_error("Skeletal bake currently requires opaque factor/vertex-color materials");
        auto skinned=character::skinCpu(part.mesh,palette);const auto offset=unsigned(mesh.vertices.size());
        if(offset+skinned.vertices.size()>8192)throw std::runtime_error("Skeletal bake merged vertex budget");
        for(auto &v:skinned.vertices){v.color={v.color.x*part.material.color.x,v.color.y*part.material.color.y,v.color.z*part.material.color.z};mesh.vertices.push_back(v);}
        for(auto index:skinned.indices)mesh.indices.push_back(std::uint16_t(offset+index));
    }
    return mesh;
}
std::uint64_t identity(const character::SkeletalModel &rig,character::RootPolicy root) {
    std::string bytes;
    const auto append=[&](std::string_view data){bytes+=std::to_string(data.size())+":";bytes.append(data);};
    const auto raw=[&](auto span){const auto b=std::as_bytes(span);append({reinterpret_cast<const char*>(b.data()),b.size()});};
    raw(std::span(&root.maximumTranslation,1));bytes+=root.rotation?'1':'0';
    for(auto &n:rig.nodes){append(n.name);bytes+=std::to_string(n.parent);const auto m=character::matrix(n.rest);raw(std::span(m));}
    raw(std::span(rig.joints));raw(std::span(rig.inverseBind));
    for(auto &p:rig.primitives){raw(std::span(p.mesh.vertices));raw(std::span(p.mesh.indices));raw(std::span(&p.material.color,1));}
    for(auto &c:rig.clips){append(c.name);raw(std::span(&c.duration,1));bytes+=c.loop?'1':'0';
        for(auto &ch:c.channels){append(std::to_string(ch.node));append(std::to_string(unsigned(ch.path)));bytes+=ch.step?'1':'0';raw(std::span(ch.times));raw(std::span(ch.values));}}
    return analysis::contentDigest(std::as_bytes(std::span(bytes)));
}
}
BakingModel skeletalModel(const character::SkeletalModel &rig,std::string id,std::string author,
                         std::string license,std::string source,unsigned samples,
                         const std::vector<std::string> &selected,character::RootPolicy root) {
    character::validate(rig);
    if(samples<2||samples>64)throw std::runtime_error("Skeletal bake sample count must be 2..64");
    BakingModel out;out.id=std::move(id);out.author=std::move(author);out.license=std::move(license);
    out.source=std::move(source);out.skeletal=true;
    out.rig=std::make_shared<const character::SkeletalModel>(rig);out.root=root;out.rigIdentity=identity(rig,root);
    std::size_t bytes{};
    for(const auto &clip:rig.clips) {
        if(!selected.empty()&&std::ranges::find(selected,clip.name)==selected.end())continue;
        if(out.clips.size()>=16||clip.duration<=0||clip.duration>60)throw std::runtime_error("Skeletal bake clip/duration budget");
        ModelClip c;c.name=clip.name;c.loop=clip.loop;c.duration=clip.duration;
        for(unsigned i=0;i<samples;++i) {
            const double time=clip.duration*i/(clip.loop?samples:samples-1);
            auto mesh=evaluated(rig,clip,time,root);
            bytes+=mesh.vertices.size()*sizeof(MeshVertex)+mesh.indices.size()*2;
            if(bytes>32*1024*1024)throw std::runtime_error("Skeletal bake pose memory budget");
            c.poses.push_back({time,std::move(mesh)});
        }
        out.clips.push_back(std::move(c));
    }
    for(const auto &name:selected)if(std::ranges::none_of(out.clips,[&](const auto &c){return c.name==name;}))throw std::runtime_error("Selected skeletal clip is missing");
    if(out.clips.empty())throw std::runtime_error("No skeletal clips to bake");return out;
}
BakingModel sampleSkeletalFrames(const BakingModel &source,const BakeSettings &settings) {
    if(!source.rig)throw std::runtime_error("Skeletal source unavailable");
    if(!std::isfinite(settings.sampleFps)||settings.sampleFps<0||settings.sampleFps>120||
       !std::isfinite(settings.startSeconds)||settings.startSeconds<0||!std::isfinite(settings.endSeconds)||settings.endSeconds<0||
       !settings.frames||settings.frames>64)throw std::runtime_error("Invalid skeletal sampling controls");
    BakingModel out=source;out.rig.reset();out.clips.clear();out.sampledFrames=true;std::size_t bytes{};
    for(const auto &declared:source.clips) {
        if(!settings.clips.empty()&&std::ranges::find(settings.clips,declared.name)==settings.clips.end())continue;
        auto found=std::ranges::find(source.rig->clips,declared.name,&character::Clip::name);
        if(found==source.rig->clips.end())throw std::runtime_error("Skeletal clip unavailable");
        auto clip=*found;clip.loop=declared.loop;
        const auto begin=settings.startSeconds,end=settings.endSeconds>0?settings.endSeconds:clip.duration;
        if(begin>=end||end>clip.duration)throw std::runtime_error("Sampling range exceeds selected clip");
        std::vector<double> times{begin};
        if(settings.keyframeAligned) {
            for(const auto &ch:clip.channels)for(float t:ch.times)if(t>begin&&t<end)times.push_back(t);
            std::ranges::sort(times);times.erase(std::unique(times.begin(),times.end()),times.end());
            if(!clip.loop)times.push_back(end);
        } else {
            const auto count=settings.sampleFps>0?unsigned(std::max(1.,std::ceil((end-begin)*settings.sampleFps-1e-6))):settings.frames;
            if(!count||count>64)throw std::runtime_error("Skeletal sampling requires 1..64 frames per clip");
            times.clear();for(unsigned i=0;i<count;++i)times.push_back(begin+(end-begin)*i/(clip.loop?count:std::max(1U,count-1)));
        }
        if(times.size()>64)throw std::runtime_error("Keyframe-aligned sample budget exceeded");
        ModelClip c;c.name=clip.name;c.loop=clip.loop;c.duration=end-begin;
        for(auto t:times) {
            auto mesh=evaluated(*source.rig,clip,t,source.root);bytes+=mesh.vertices.size()*sizeof(MeshVertex)+mesh.indices.size()*2;
            if(bytes>32*1024*1024)throw std::runtime_error("Skeletal sampled mesh memory budget");
            c.poses.push_back({t-begin,std::move(mesh)});
        }
        out.clips.push_back(std::move(c));
    }
    for(const auto &name:settings.clips)if(std::ranges::none_of(out.clips,[&](const auto &c){return c.name==name;}))throw std::runtime_error("Requested skeletal clip missing");
    return out;
}
PixelProcessing pixelPreset(std::string_view style) {
    PixelProcessing p;
    if(style=="8bit") {p.levels=4;p.dither=true;p.outline=true;p.palette={{15,20,30},{40,80,120},{65,155,200},{230,120,40},{250,225,165},{240,245,245}};}
    else if(style=="16bit") {p.levels=8;p.dither=true;p.cleanEdges=true;}
    else if(style=="32bit") {p.levels=32;p.cleanEdges=true;}
    else if(style=="hd") p.levels=256;
    else throw std::runtime_error("Unknown sprite pixel style");return p;
}
} // namespace mrr::reconstruction
