// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/ObservedSprites.hpp>
#include <algorithm>
#include <cmath>
#include <set>

namespace mrr {
std::optional<RgbaImage> observedSpriteImage(const ObservedSpriteFrame &source){
    if(!source.graphics||source.graphics->sprites.empty()||source.graphics->sprites.size()>256)return {};
    const auto &g=*source.graphics;unsigned cellWidth=1,cellHeight=1,lastSlot{};std::set<unsigned> slots;
    for(const auto &s:g.sprites){if(s.slot>=256||!slots.insert(s.slot).second||s.affine||s.width>64||s.height>64||!s.width||!s.height)return {};cellWidth=std::max(cellWidth,s.width);cellHeight=std::max(cellHeight,s.height);lastSlot=std::max(lastSlot,s.slot);}
    const unsigned width=16*cellWidth,height=(lastSlot/16+1)*cellHeight;
    RgbaImage image{width,height,std::vector<std::uint8_t>(std::size_t(width)*height*4)};
    for(const auto &s:g.sprites){const auto pattern=spritePatternImage(g,s);if(!pattern)return {};
        for(unsigned y=0;y<s.height;++y)for(unsigned x=0;x<s.width;++x){const auto index=pattern->indices.at(y*s.width+x);PaletteColor color{};
            if(s.palette<g.palettes.size()){const auto &colors=g.palettes[s.palette].colors;if(index>=colors.size())return {};color=colors[index];}
            else{if(index>=source.indexStyle.size())return {};color=source.indexStyle[index];}if(!index)color.alpha=0;
            const auto at=(std::size_t(s.slot/16*cellHeight+y)*width+s.slot%16*cellWidth+x)*4;
            image.rgba[at]=color.red;image.rgba[at+1]=color.green;image.rgba[at+2]=color.blue;image.rgba[at+3]=color.alpha;
        }}return image;
}
void ObservedSpritePresentation::clear()noexcept{if(atlas_){renderer_.releaseSpriteTexture(atlas_);atlas_=0;}key_=0;width_=height_=0;}
bool ObservedSpritePresentation::append(RenderScene& scene,const FrameState& frame){
    stats_.components=stats_.groups=0;stats_.authoredIndexColors=false;
    if(!frame.observedSprites)return true;
    const auto& source=*frame.observedSprites;
    if(!source.graphics||source.graphics->number!=frame.number||!std::isfinite(source.unitsPerPixel)||source.unitsPerPixel<=0||source.unitsPerPixel>100)return false;
    const auto& g=*source.graphics;if(g.sprites.size()>256||g.patterns.size()>32)return false;
    if(std::none_of(g.sprites.begin(),g.sprites.end(),[](const auto& s){return !s.hidden;}))return true;
    unsigned cellWidth=1,cellHeight=1;std::set<unsigned> slots;
    for(const auto& s:g.sprites){if(s.slot>=256||!slots.insert(s.slot).second||s.affine||s.width>64||s.height>64||!s.width||!s.height)return false;cellWidth=std::max(cellWidth,s.width);cellHeight=std::max(cellHeight,s.height);}
    std::uint64_t key=14695981039346656037ULL;const auto add=[&](unsigned v){for(unsigned n=0;n<4;++n){key=(key^(v&255))*1099511628211ULL;v>>=8;}};
    for(const auto& p:g.patterns){if(p.bytes.size()>1024*1024)return false;add(p.id);add(p.bitsPerPixel);add(unsigned(p.encoding));for(auto b:p.bytes)key=(key^std::to_integer<unsigned>(b))*1099511628211ULL;stats_.hashedBytes+=p.bytes.size();}
    for(const auto& p:g.palettes)for(auto c:p.colors){add(c.red);add(c.green);add(c.blue);add(c.alpha);}
    for(auto c:source.indexStyle){add(c.red);add(c.green);add(c.blue);add(c.alpha);}
    unsigned lastSlot{};for(const auto& s:g.sprites){lastSlot=std::max(lastSlot,s.slot);add(s.slot);add(s.width);add(s.height);add(s.pattern);add(s.patternBank);add(s.palette);add(s.flipX);add(s.flipY);add(s.patternRowStride);}
    const unsigned width=16*cellWidth,height=(lastSlot/16+1)*cellHeight;
    if(!atlas_||key_!=key){
        auto image=observedSpriteImage(source);if(!image)return false;
        const auto texture=renderer_.uploadSpriteTexture(*image);if(!texture)return false;
        if(atlas_)renderer_.releaseSpriteTexture(atlas_);atlas_=texture;key_=key;width_=width;height_=height;++stats_.uploads;
    }else ++stats_.hits;
    // Membership is explicit. Shared tiles/palettes and spatial adjacency never assign identity.
    std::map<unsigned,ObjectId> owners;std::set<unsigned> ambiguous;std::set<ObjectId> groupIds;
    for(const auto& group:source.groups){
        if(!group.verified||group.provenance.empty()||!group.object||group.members.empty()||group.members.size()>256||
           std::count_if(frame.objects.begin(),frame.objects.end(),[&](const auto& o){return o.id==group.object;})!=1)continue;
        if(!groupIds.insert(group.object).second){for(auto member:group.members)ambiguous.insert(member);for(auto& [slot,id]:owners)if(id==group.object)ambiguous.insert(slot);continue;}
        std::set<unsigned> unique;bool valid=true;for(auto member:group.members)valid&=slots.contains(member)&&unique.insert(member).second;
        if(!valid){for(auto member:group.members)ambiguous.insert(member);continue;}
        ++stats_.groups;
        for(auto member:group.members)if(!owners.emplace(member,group.object).second)ambiguous.insert(member);
    }
    std::set<ObjectId> invalidGroups;
    for(const auto& group:source.groups)if(std::any_of(group.members.begin(),group.members.end(),[&](auto slot){return ambiguous.contains(slot);}))invalidGroups.insert(group.object);
    std::erase_if(owners,[&](const auto& entry){return invalidGroups.contains(entry.second);});
    std::set<ObjectId> validOwners;for(auto& [slot,id]:owners){(void)slot;validOwners.insert(id);}stats_.groups=unsigned(validOwners.size());
    const auto before=scene.sprites.size();
    // NES-compatible source order: lower OAM slots are painted last at equal depth.
    for(auto it=g.sprites.rbegin();it!=g.sprites.rend();++it){const auto& s=*it;if(s.hidden)continue;
        SpriteInstance sprite;sprite.texture=atlas_;sprite.pivot={0,0};sprite.billboard=Billboard::fixed;
        sprite.position=source.origin+Vec3{float(s.x)*source.unitsPerPixel,-float(s.y)*source.unitsPerPixel,0};
        sprite.size={s.width*source.unitsPerPixel,s.height*source.unitsPerPixel};sprite.style.lighting=SpriteLighting::unlit;
        sprite.uv={float(s.slot%16*cellWidth)/width_,float(s.slot/16*cellHeight)/height_,float(s.slot%16*cellWidth+s.width)/width_,float(s.slot/16*cellHeight+s.height)/height_};
        if(auto id=owners.find(s.slot);id!=owners.end()&&!ambiguous.contains(s.slot))sprite.source=id->second;
        scene.sprites.push_back(sprite);++stats_.components;
    }
    stats_.authoredIndexColors=g.palettes.empty();return scene.sprites.size()>=before;
}
} // namespace mrr
