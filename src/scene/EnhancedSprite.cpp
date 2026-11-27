// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/EnhancedSprite.hpp>
#include <ModernRetro3dRenderer/Sprite.hpp>
#include <ModernRetro3dRenderer/Graphics.hpp>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace mrr {
namespace {
using Json=nlohmann::json;
float number(const Json& j,float lo,float hi) {
    if(!j.is_number())throw std::runtime_error("Sprite sizing requires finite numbers");
    const auto v=j.get<double>();
    if(!std::isfinite(v)||v<lo||v>hi)throw std::runtime_error("Sprite sizing number outside budget");
    return float(v);
}
Vec2 pair(const Json& j,float lo,float hi) {
    if(!j.is_array()||j.size()!=2)throw std::runtime_error("Sprite sizing requires a pair");
    return {number(j[0],lo,hi),number(j[1],lo,hi)};
}
}
SpriteSizing parseSpriteSizing(std::string_view text) {
    if(text.size()>16384)throw std::runtime_error("Sprite sizing metadata exceeds budget");
    auto j=Json::parse(text,[](int depth,Json::parse_event_t,Json&){if(depth>32)throw std::runtime_error("Sprite sizing nesting exceeds budget");return true;});if(!j.is_object())throw std::runtime_error("Sprite sizing must be an object");
    for(auto& [key,v]:j.items()){
        (void)v;
        if(key!="sourceSize"&&key!="logicalSize"&&key!="visualSize"&&key!="pivot"&&key!="pixelPivot"&&
           key!="anchor"&&key!="offset"&&key!="unitsPerLogical"&&key!="overflow"&&key!="clip"&&key!="layer")
            throw std::runtime_error("Unknown sprite sizing property: "+key);
    }
    SpriteSizing s;
    s.logicalSize=pair(j.at("logicalSize"),.001F,16384);
    s.visualSize=j.contains("visualSize")?pair(j["visualSize"],.001F,16384):s.logicalSize;
    if(j.contains("sourceSize"))s.sourceSize=pair(j["sourceSize"],1,16384);
    if(j.contains("offset"))s.offset=pair(j["offset"],-16384,16384);
    s.unitsPerLogical=number(j.value("unitsPerLogical",Json(1)),.000001F,1000);
    s.overflow=j.value("overflow",true);
    if(j.contains("anchor")){
        const auto a=j.at("anchor").get<std::string>();
        if(a=="bottom-center")s.pivot={.5F,1};else if(a=="center")s.pivot={.5F,.5F};
        else if(a=="top-center")s.pivot={.5F,0};else if(a=="bottom-left")s.pivot={0,1};
        else if(a=="bottom-right")s.pivot={1,1};else throw std::runtime_error("Unknown sprite anchor");
    }
    if(j.contains("pivot"))s.pivot=pair(j["pivot"],-8,8);
    if(j.contains("pixelPivot")){
        if(j.contains("pivot")||j.contains("anchor"))throw std::runtime_error("Choose one sprite pivot convention");
        s.pixelPivot=pair(j["pixelPivot"],-32768,32768);
    }
    if(j.contains("layer")){
        const auto& l=j["layer"];if(!l.is_number_integer()||l< -32768||l>32767)throw std::runtime_error("Invalid sprite layer");
        s.layer=l.get<int>();
    }
    if(j.contains("clip")){
        const auto& c=j["clip"];if(!c.is_array()||c.size()!=4)throw std::runtime_error("Sprite clip requires x/y/width/height");
        s.clip=Rect2D{number(c[0],-16384,16384),number(c[1],-16384,16384),number(c[2],.001F,16384),number(c[3],.001F,16384)};
    }
    return s;
}
std::string serializeSpriteSizing(const SpriteSizing& s) {
    Json j={{"logicalSize",{s.logicalSize.x,s.logicalSize.y}},{"visualSize",{s.visualSize.x,s.visualSize.y}},
      {"unitsPerLogical",s.unitsPerLogical},{"offset",{s.offset.x,s.offset.y}},{"overflow",s.overflow},{"layer",s.layer}};
    if(s.sourceSize.x>0&&s.sourceSize.y>0)j["sourceSize"]={s.sourceSize.x,s.sourceSize.y};
    if(s.pixelPivot)j["pixelPivot"]={s.pixelPivot->x,s.pixelPivot->y};else j["pivot"]={s.pivot.x,s.pivot.y};
    if(s.clip)j["clip"]={s.clip->x,s.clip->y,s.clip->width,s.clip->height};
    // The same strict path validates programmatic authoring before serialization.
    auto text=j.dump();(void)parseSpriteSizing(text);return text;
}
void sizeSprite(SpriteInstance& sprite,const SpriteSizing& s,unsigned w,unsigned h,bool flipX,bool flipY,Vec2 animationOffset) {
    if(!w||!h)throw std::runtime_error("Sprite frame has no texture dimensions");
    auto pivot=s.pixelPivot?Vec2{s.pixelPivot->x/float(w),s.pixelPivot->y/float(h)}:s.pivot;
    auto offset=s.offset;offset.x+=animationOffset.x;offset.y+=animationOffset.y;
    if(flipX){pivot.x=1-pivot.x;offset.x=-offset.x;}if(flipY){pivot.y=1-pivot.y;offset.y=-offset.y;}
    auto size=s.visualSize;
    // Offset changes only the displayed quad relative to its source anchor.
    Vec2 origin{-pivot.x*size.x+offset.x,-pivot.y*size.y+offset.y};
    if(!s.overflow){
        const auto crop=intersectRect({origin.x,origin.y,size.x,size.y},
            {-s.pivot.x*s.logicalSize.x,-s.pivot.y*s.logicalSize.y,s.logicalSize.x,s.logicalSize.y});
        if(!validRect(crop)){sprite.visible=false;return;}
        const auto uv=sprite.uv;
        sprite.uv={std::lerp(uv.u0,uv.u1,(crop.x-origin.x)/size.x),std::lerp(uv.v0,uv.v1,(crop.y-origin.y)/size.y),
            std::lerp(uv.u0,uv.u1,(crop.x+crop.width-origin.x)/size.x),std::lerp(uv.v0,uv.v1,(crop.y+crop.height-origin.y)/size.y)};
        origin={crop.x,crop.y};size={crop.width,crop.height};
    }
    sprite.size={size.x*s.unitsPerLogical,size.y*s.unitsPerLogical};
    sprite.pivot={-origin.x/size.x,-origin.y/size.y};
    sprite.sourceSize=s.sourceSize;sprite.logicalSize=s.logicalSize;sprite.clipRect=s.clip;sprite.layer=s.layer;
}
Rect2D intersectRect(Rect2D a,Rect2D b)noexcept {
    auto x=std::max(a.x,b.x),y=std::max(a.y,b.y);
    return {x,y,std::max(0.F,std::min(a.x+a.width,b.x+b.width)-x),std::max(0.F,std::min(a.y+a.height,b.y+b.height)-y)};
}
bool validRect(Rect2D r)noexcept{return std::isfinite(r.x)&&std::isfinite(r.y)&&std::isfinite(r.width)&&std::isfinite(r.height)&&r.width>0&&r.height>0;}
bool spriteOutsideClip(const SpritePlane& p,const Matrix& m)noexcept {
    return !visibleBounds(multiply(m,spriteTransform(p)),{{0,0,0},{1,1,0}});
}
} // namespace mrr
