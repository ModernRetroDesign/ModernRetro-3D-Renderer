// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/UI.hpp>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <set>
#include <stdexcept>

namespace mrr {
namespace {
using Json=nlohmann::json;
void fields(const Json& j,std::initializer_list<std::string_view> allowed){
    if(!j.is_object())throw std::runtime_error("UI object required");
    for(auto& [k,v]:j.items()){(void)v;if(std::find(allowed.begin(),allowed.end(),k)==allowed.end())throw std::runtime_error("Unknown UI property: "+k);}
}
float number(const Json& j,float lo,float hi){if(!j.is_number())throw std::runtime_error("UI number required");auto n=j.get<double>();if(!std::isfinite(n)||n<lo||n>hi)throw std::runtime_error("UI number outside budget");return float(n);}
Vec2 pair(const Json& j,float lo,float hi){if(!j.is_array()||j.size()!=2)throw std::runtime_error("UI pair required");return {number(j[0],lo,hi),number(j[1],lo,hi)};}
std::array<float,4> four(const Json& j,float lo,float hi){if(!j.is_array()||j.size()!=4)throw std::runtime_error("UI four numbers required");return {number(j[0],lo,hi),number(j[1],lo,hi),number(j[2],lo,hi),number(j[3],lo,hi)};}
Rect2D rectangle(const Json& j){auto r=four(j,-65536,65536);Rect2D out{r[0],r[1],r[2],r[3]};if(!validRect(out))throw std::runtime_error("UI rectangle has no area");return out;}
std::string name(const Json& j,std::string_view field){auto s=j.at(field).get<std::string>();if(s.empty()||s.size()>128)throw std::runtime_error("Invalid UI identifier");return s;}
constexpr std::array kinds{"panel","image","bar","text","selection","originalRegion","transition"};
constexpr std::array coordinates{"source","virtual","physical","normalized"};
template<std::size_t N>unsigned choice(const Json& j,const std::array<const char*,N>& values){auto s=j.get<std::string>();auto it=std::find(values.begin(),values.end(),s);if(it==values.end())throw std::runtime_error("Unknown UI enum: "+s);return unsigned(it-values.begin());}
bool trusted(const UIElementState& e){return (e.confidence==UIConfidence::reviewed||e.confidence==UIConfidence::verified)&&!e.provenance.empty()&&e.category!=UICategory::unknown;}
Rect2D bounds(Viewport v){return {v.x,v.y,v.width,v.height};}
Rect2D mapped(Rect2D r,Rect2D canvas,float sx,float sy){return {canvas.x+r.x*sx,canvas.y+r.y*sy,r.width*sx,r.height*sy};}
}
UIClassification classifyUIRegion(const UIRegionEvidence& e){
    if(!validRect(e.region))return {UICategory::unknown,UIConfidence::unknown,"Invalid source region"};
    if(e.reviewedCategory&&*e.reviewedCategory!=UICategory::unknown&&!e.provenance.empty())return {*e.reviewedCategory,UIConfidence::reviewed,e.provenance};
    if(e.stableFrames>=3&&e.cameraIndependent)return {UICategory::unknown,UIConfidence::candidate,"Stable camera-independent region; could still be background, not verified UI"};
    return {UICategory::unknown,UIConfidence::unknown,"Insufficient semantic evidence; preserve original"};
}
UIProfile parseUIProfile(std::string_view text){
    if(text.size()>1024*1024)throw std::runtime_error("UI profile exceeds budget");
    auto j=Json::parse(text,[](int depth,Json::parse_event_t,Json&){if(depth>32)throw std::runtime_error("UI nesting exceeds budget");return true;});
    fields(j,{"version","logicalSize","safeMargins","scale","textScale","aspect","highContrast","colorVisionFriendly","reducedFlashing","reducedShake","reducedBloom","fontFallback","messages","bindings"});
    if(!j.at("version").is_number_integer()||j.at("version")!=1)throw std::runtime_error("Unsupported UI profile version");UIProfile p;
    p.logicalSize=pair(j.at("logicalSize"),1,8192);if(j.contains("safeMargins"))p.safeMargins=four(j["safeMargins"],0,1024);
    if(p.safeMargins[0]+p.safeMargins[2]>=p.logicalSize.x||p.safeMargins[1]+p.safeMargins[3]>=p.logicalSize.y)throw std::runtime_error("UI safe area is empty");
    p.scale=number(j.value("scale",Json(1)),.5F,4);p.textScale=number(j.value("textScale",Json(1)),.5F,4);
    const auto aspect=j.value("aspect",std::string("window"));if(aspect!="window"&&aspect!="world")throw std::runtime_error("Unknown UI aspect policy");p.windowAspect=aspect=="window";
    p.highContrast=j.value("highContrast",false);p.colorVisionFriendly=j.value("colorVisionFriendly",false);
    p.reducedFlashing=j.value("reducedFlashing",true);p.reducedShake=j.value("reducedShake",true);p.reducedBloom=j.value("reducedBloom",false);
    if(j.contains("fontFallback")){if(!j["fontFallback"].is_array()||j["fontFallback"].size()>8)throw std::runtime_error("UI font fallback count exceeds budget");std::set<std::string> unique;
        for(const auto& f:j["fontFallback"]){auto id=f.get<std::string>();if(id.empty()||id.size()>128||!unique.insert(id).second)throw std::runtime_error("Invalid or duplicate UI font fallback");p.fontFallback.push_back(id);}}
    if(j.contains("messages")){const auto& m=j["messages"];if(!m.is_object()||m.size()>256)throw std::runtime_error("UI message count exceeds budget");
        for(auto& [k,v]:m.items()){auto value=v.get<std::string>();if(k.empty()||k.size()>128||value.size()>16384)throw std::runtime_error("UI message exceeds budget");p.messages.emplace(k,std::move(value));}}
    const auto& bindings=j.at("bindings");if(!bindings.is_array()||bindings.empty()||bindings.size()>256)throw std::runtime_error("UI binding count exceeds budget");std::set<std::string> ids;
    for(const auto& b:bindings){
        fields(b,{"id","source","kind","coordinates","anchor","pivot","bounds","clip","layer","asset","frame","font","color","background","outline","shadow","sourceCover","shadowOffset","fontSize","lineSpacing","outlineWidth","nineSlice","alignment","filter","textMode","required","selectedOnly"});
        UIBinding v;v.id=name(b,"id");v.source=name(b,"source");if(!ids.insert(v.id).second)throw std::runtime_error("Duplicate UI binding");
        v.kind=static_cast<UIKind>(choice(b.at("kind"),kinds));if(b.contains("coordinates"))v.coordinates=static_cast<UICoordinates>(choice(b["coordinates"],coordinates));
        if(b.contains("anchor"))v.anchor=pair(b["anchor"],0,1);if(b.contains("pivot"))v.pivot=pair(b["pivot"],0,1);v.bounds=rectangle(b.at("bounds"));if(b.contains("clip"))v.clip=rectangle(b["clip"]);
        if(b.contains("layer")){if(!b["layer"].is_number_integer()||b["layer"]< -32768||b["layer"]>32767)throw std::runtime_error("Invalid UI layer");v.layer=b["layer"].get<int>();}
        if(b.contains("asset"))v.asset=name(b,"asset");if(b.contains("font"))v.font=name(b,"font");
        if(b.contains("frame")){if(!b["frame"].is_number_integer()||b["frame"]<0||b["frame"]>65535)throw std::runtime_error("Invalid UI atlas frame");v.frame=b["frame"].get<unsigned>();}
        if(b.contains("color"))v.color=four(b["color"],0,1);if(b.contains("background"))v.background=four(b["background"],0,1);if(b.contains("outline"))v.outline=four(b["outline"],0,1);if(b.contains("shadow"))v.shadow=four(b["shadow"],0,1);
        if(b.contains("sourceCover")){v.sourceCover=four(b["sourceCover"],0,1);if((*v.sourceCover)[3]!=1)throw std::runtime_error("Source UI cover must be opaque");}
        if(b.contains("shadowOffset"))v.shadowOffset=pair(b["shadowOffset"],-32,32);
        v.fontSize=number(b.value("fontSize",Json(16)),1,512);v.lineSpacing=number(b.value("lineSpacing",Json(1)),.5F,4);v.outlineWidth=number(b.value("outlineWidth",Json(0)),0,4);v.nineSlice=number(b.value("nineSlice",Json(0)),0,4096);
        if(b.contains("alignment"))v.alignment=static_cast<TextAlign>(choice(b["alignment"],std::array{"left","center","right"}));
        if(b.contains("filter"))v.filter=static_cast<SpriteFilter>(choice(b["filter"],std::array{"nearest","linear"}));
        v.textMode=b.value("textMode",std::string("source"));if(v.textMode!="source"&&v.textMode!="value"&&v.textMode!="message")throw std::runtime_error("Unknown UI text mode");
        v.required=b.value("required",true);v.selectedOnly=b.value("selectedOnly",false);
        if((v.kind==UIKind::image)&&v.asset.empty())throw std::runtime_error("UI image requires an asset");
        if(v.kind==UIKind::text&&v.font.empty()&&p.fontFallback.empty())throw std::runtime_error("UI text requires a font");
        p.bindings.push_back(std::move(v));
    }
    return p;
}
std::string serializeUIProfile(const UIProfile& p){
    Json j={{"version",1},{"logicalSize",{p.logicalSize.x,p.logicalSize.y}},{"safeMargins",p.safeMargins},{"scale",p.scale},{"textScale",p.textScale},
      {"aspect",p.windowAspect?"window":"world"},{"highContrast",p.highContrast},{"colorVisionFriendly",p.colorVisionFriendly},{"reducedFlashing",p.reducedFlashing},{"reducedShake",p.reducedShake},{"reducedBloom",p.reducedBloom},
      {"fontFallback",p.fontFallback},{"messages",p.messages},{"bindings",Json::array()}};
    for(const auto& b:p.bindings){Json v={{"id",b.id},{"source",b.source},{"kind",kinds.at(unsigned(b.kind))},{"coordinates",coordinates.at(unsigned(b.coordinates))},
      {"anchor",{b.anchor.x,b.anchor.y}},{"pivot",{b.pivot.x,b.pivot.y}},{"bounds",{b.bounds.x,b.bounds.y,b.bounds.width,b.bounds.height}},{"layer",b.layer},{"frame",b.frame},
      {"color",b.color},{"background",b.background},{"outline",b.outline},{"shadow",b.shadow},{"shadowOffset",{b.shadowOffset.x,b.shadowOffset.y}},
      {"fontSize",b.fontSize},{"lineSpacing",b.lineSpacing},{"outlineWidth",b.outlineWidth},{"nineSlice",b.nineSlice},{"alignment",std::array{"left","center","right"}.at(unsigned(b.alignment))},
      {"filter",b.filter==SpriteFilter::nearest?"nearest":"linear"},{"textMode",b.textMode},{"required",b.required},{"selectedOnly",b.selectedOnly}};
      if(!b.asset.empty())v["asset"]=b.asset;if(!b.font.empty())v["font"]=b.font;if(b.clip)v["clip"]={b.clip->x,b.clip->y,b.clip->width,b.clip->height};if(b.sourceCover)v["sourceCover"]=*b.sourceCover;j["bindings"].push_back(std::move(v));}
    auto text=j.dump();(void)parseUIProfile(text);return text;
}
void compileUI(const UIPresentation& view,const UIContext& context,TextLayoutCache& cache,UIBatch& out){
    out.quads.clear();out.diagnostics.clear();out.fullFrameFallback=false;out.elements=out.glyphs=out.fallbackGlyphs=out.sourceRegions=out.culled=0;out.layoutMilliseconds=0;
    const auto fail=[&](std::string reason){out.fullFrameFallback=true;out.diagnostics.push_back(std::move(reason));out.quads.clear();};
    if(!view.profile)return;
    if(!view.state||view.state->sourceFrame!=view.sourceFrame||!view.state->width||!view.state->height||view.state->elements.size()>512||view.state->provenance.empty()){
        fail("UI source state unavailable or belongs to another frame; preserve complete native presentation");return;}
    const auto& p=*view.profile;const auto& state=*view.state;
    const UIResources empty;const auto& resources=view.resources?*view.resources:empty;
    if(!context.width||!context.height||context.width>16384||context.height>16384){fail("UI viewport unavailable");return;}
    const Rect2D screen{0,0,float(context.width),float(context.height)};
    const auto available=context.presentationViewport?intersectRect(screen,bounds(*context.presentationViewport)):screen;
    const auto area=p.windowAspect?available:intersectRect(available,bounds(context.worldViewport));
    const float unit=std::min(area.width/p.logicalSize.x,area.height/p.logicalSize.y);
    const Rect2D safe{area.x+p.safeMargins[0]*unit,area.y+p.safeMargins[1]*unit,
        area.width-(p.safeMargins[0]+p.safeMargins[2])*unit,area.height-(p.safeMargins[1]+p.safeMargins[3])*unit};
    if(!validRect(safe)){fail("UI safe area unavailable");return;}
    std::map<std::string,const UIElementState*,std::less<>> elements;
    for(const auto& e:state.elements){if(e.id.empty()||!elements.emplace(e.id,&e).second){fail("Ambiguous UI source identity");return;}}
    auto add=[&](Rect2D r,Rect2D clip,TextureId texture,SpriteUV uv,std::array<float,4> color,SpriteFilter filter,int layer){
        if(out.quads.size()>=8192)throw std::runtime_error("UI quad budget exceeded");
        clip=intersectRect(clip,screen);if(!validRect(intersectRect(r,clip))){++out.culled;return;}
        out.quads.push_back({r,clip,texture,uv,color,filter,layer});
    };
    std::set<std::string> covers,emittedCovers;
    for(const auto& b:p.bindings)if(b.sourceCover){auto e=elements.find(b.source);if(e!=elements.end()&&trusted(*e->second)&&e->second->sourceFrame==view.sourceFrame&&e->second->visible)covers.insert(b.source);}
    try{for(const auto& b:p.bindings){
        const auto found=elements.find(b.source);
        if(found==elements.end()||!trusted(*found->second)||found->second->sourceFrame!=view.sourceFrame){if(!b.required&&context.originalBehind)continue;fail("UI mapping "+b.id+" lacks trusted same-frame source; full native fallback");return;}
        const auto& e=*found->second;if(!e.visible||(b.selectedOnly&&!e.selected))continue;
        if(!std::isfinite(e.phase)||e.phase<0||e.phase>1){fail("Invalid source UI phase");return;}
        ++out.elements;
        Rect2D canvas=safe;float sx=unit*p.scale,sy=sx;
        if(b.coordinates==UICoordinates::source){canvas=bounds(context.sourceViewport);sx=canvas.width/state.width;sy=canvas.height/state.height;}
        else if(b.coordinates==UICoordinates::physical){sx=sy=p.scale;}
        else if(b.coordinates==UICoordinates::normalized){sx=safe.width;sy=safe.height;}
        auto r=Rect2D{canvas.x+canvas.width*b.anchor.x+b.bounds.x*sx-b.pivot.x*b.bounds.width*sx,
            canvas.y+canvas.height*b.anchor.y+b.bounds.y*sy-b.pivot.y*b.bounds.height*sy,b.bounds.width*sx,b.bounds.height*sy};
        auto clip=intersectRect(screen,area);if(b.clip)clip=intersectRect(clip,mapped(*b.clip,canvas,sx,sy));
        auto color=b.color;
        if(b.kind==UIKind::transition)color[3]*=e.phase;
        if(p.highContrast){color[0]=color[1]=color[2]=b.kind==UIKind::panel?.02F:1.F;}
        if(p.colorVisionFriendly&&b.kind==UIKind::bar)color={.1F,.75F,1,color[3]};
        if(b.sourceCover&&context.originalBehind&&emittedCovers.insert(e.id).second){
            if(!state.separableRegions||!e.originalRegion||!validRect(*e.originalRegion)){fail("Source UI region is not verified separable; preserve full frame");return;}
            auto region=mapped(*e.originalRegion,bounds(context.sourceViewport),context.sourceViewport.width/state.width,context.sourceViewport.height/state.height);
            add(region,bounds(context.sourceViewport),0,{},*b.sourceCover,SpriteFilter::nearest,-32768);
        }
        if(b.kind==UIKind::originalRegion){
            if(!state.separableRegions||!e.originalRegion||!context.originalTexture||!context.originalWidth||!context.originalHeight){fail("Original UI region unavailable; preserve complete frame");return;}
            const auto native=*e.originalRegion;
            if(!validRect(native)||native.x<0||native.y<0||native.x+native.width>context.originalWidth||native.y+native.height>context.originalHeight){fail("Original UI region exceeds source");return;}
            add(r,clip,context.originalTexture,{native.x/context.originalWidth,native.y/context.originalHeight,(native.x+native.width)/context.originalWidth,(native.y+native.height)/context.originalHeight},color,b.filter,b.layer);++out.sourceRegions;continue;
        }
        if(context.originalBehind&&!b.sourceCover&&b.required&&b.kind!=UIKind::transition){
            // A shared panel may cover a source element; otherwise no duplicate HUD.
            if(!covers.contains(e.id)){fail("Original UI has no verified suppression cover; preserve complete frame");return;}
        }
        if(b.kind==UIKind::bar){
            if(!e.value||!e.maximum||!std::isfinite(*e.value)||!std::isfinite(*e.maximum)||*e.maximum<=0||*e.value<0||*e.value>*e.maximum){fail("HUD value/max unavailable or invalid; preserve complete frame");return;}
            add(r,clip,0,{},b.background,b.filter,b.layer);r.width*=float(*e.value/ *e.maximum);if(r.width>0)add(r,clip,0,{},color,b.filter,b.layer);continue;
        }
        if(b.kind==UIKind::text){
            std::string text;
            if(b.textMode=="value"){
                if(!e.value||!std::isfinite(*e.value)||std::abs(*e.value)>1e12){fail("Numeric UI text unavailable");return;}
                text=std::to_string(std::int64_t(*e.value));
            }else if(b.textMode=="message"){
                auto message=e.textId?p.messages.find(*e.textId):p.messages.end();if(message==p.messages.end()){fail("Verified dialogue/menu message ID unavailable");return;}text=message->second;
            }else{if(!e.text){fail("Semantic UI text unavailable; retain original text");return;}text=*e.text;}
            std::vector<unsigned> indices;const auto font=[&](std::string_view id){auto it=std::find_if(resources.fonts.begin(),resources.fonts.end(),[&](const auto& f){return f.id==id&&f.atlas&&f.atlas->font&&f.texture;});if(it!=resources.fonts.end()){auto index=unsigned(it-resources.fonts.begin());if(std::find(indices.begin(),indices.end(),index)==indices.end())indices.push_back(index);}};
            if(!b.font.empty())font(b.font);for(auto& id:p.fontFallback)font(id);
            std::vector<const BitmapFont*> faces;for(auto i:indices)faces.push_back(&*resources.fonts[i].atlas->font);
            if(faces.empty()){fail("UI font unavailable; preserve original text");return;}
            const auto textUnit=b.coordinates==UICoordinates::normalized?unit*p.scale:sx;
            const auto size=b.fontSize*textUnit*p.textScale;
            std::vector<std::uint64_t> identities;for(auto f:faces)identities.push_back(f->identity?f->identity:fontFingerprint(*f));
            Json key={{"fonts",indices},{"identities",identities},{"text",text},{"size",size},{"width",r.width},{"alignment",int(b.alignment)},{"spacing",b.lineSpacing}};
            const auto start=std::chrono::steady_clock::now();auto layout=cache.get(key.dump(),[&]{return layoutText(text,faces,size,r.width,b.alignment,b.lineSpacing);});
            out.layoutMilliseconds+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
            if(!layout->validUtf8||layout->complexShapingRequired||layout->missingGlyphs){fail("Text glyph/shaping unavailable; preserve original text");return;}
            out.fallbackGlyphs+=layout->fallbackGlyphs;clip=intersectRect(clip,r);
            for(const auto& glyph:layout->glyphs){const auto& f=resources.fonts[indices.at(glyph.font)];auto uv=f.atlas->uv(glyph.frame);Rect2D quad{r.x+glyph.position.x,r.y+glyph.position.y,glyph.size.x,glyph.size.y};
                if(b.shadow[3]>0){auto shadow=quad;shadow.x+=b.shadowOffset.x*textUnit;shadow.y+=b.shadowOffset.y*textUnit;add(shadow,clip,f.texture,uv,b.shadow,b.filter,b.layer);}
                if(b.outlineWidth>0){for(auto offset:{Vec2{-1,0},Vec2{1,0},Vec2{0,-1},Vec2{0,1}}){auto q=quad;q.x+=offset.x*b.outlineWidth*textUnit;q.y+=offset.y*b.outlineWidth*textUnit;add(q,clip,f.texture,uv,b.outline,b.filter,b.layer);}}
                add(quad,clip,f.texture,uv,color,b.filter,b.layer);++out.glyphs;
            }continue;
        }
        TextureId texture{};SpriteUV uv;unsigned tw=1,th=1;
        if(!b.asset.empty()){auto it=resources.textures.find(b.asset);if(it==resources.textures.end()||!it->second.texture){fail("UI texture unavailable");return;}texture=it->second.texture;tw=it->second.width;th=it->second.height;
            if(it->second.atlas){uv=it->second.atlas->uv(b.frame);const auto& frame=it->second.atlas->frames.at(b.frame);tw=frame.width;th=frame.height;}}
        if(texture&&b.nineSlice>0){
            const auto border=std::min({b.nineSlice,float(tw)*.5F,float(th)*.5F});const float bx=std::min(border*sx,r.width*.5F),by=std::min(border*sy,r.height*.5F);
            const std::array<float,4> x{r.x,r.x+bx,r.x+r.width-bx,r.x+r.width},y{r.y,r.y+by,r.y+r.height-by,r.y+r.height};
            const std::array<float,4> u{uv.u0,std::lerp(uv.u0,uv.u1,border/tw),std::lerp(uv.u0,uv.u1,1-border/tw),uv.u1},v{uv.v0,std::lerp(uv.v0,uv.v1,border/th),std::lerp(uv.v0,uv.v1,1-border/th),uv.v1};
            for(unsigned row=0;row<3;++row)for(unsigned col=0;col<3;++col)add({x[col],y[row],x[col+1]-x[col],y[row+1]-y[row]},clip,texture,{u[col],v[row],u[col+1],v[row+1]},color,b.filter,b.layer);
        }else add(r,clip,texture,uv,color,b.filter,b.layer);
    }}catch(const std::exception& error){fail(std::string("UI preparation failed; original fallback: ")+error.what());return;}
    std::stable_sort(out.quads.begin(),out.quads.end(),[](const auto& a,const auto& b){return a.layer<b.layer;});
}
} // namespace mrr
