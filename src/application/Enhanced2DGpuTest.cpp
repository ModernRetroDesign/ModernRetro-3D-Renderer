// SPDX-License-Identifier: MIT
#include "Enhanced2DGpuTest.hpp"
#include "SpriteAssets.hpp"
#include <ModernRetro3dRenderer/UI.hpp>
#include <ModernRetro3dRenderer/Renderer.hpp>
#include <ModernRetro3dRenderer/Performance.hpp>
#include <SDL3/SDL.h>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace mrr {
namespace {
void require(bool value,const char* text){if(!value)throw std::runtime_error(std::string("Enhanced 2D GPU: ")+text);}
struct Textures{IRenderer& renderer;std::vector<TextureId> ids;~Textures(){for(auto id:ids)renderer.releaseSpriteTexture(id);}TextureId add(const RgbaImage& i){auto id=renderer.uploadSpriteTexture(i);ids.push_back(id);return id;}};
RgbaImage capture(IRenderer& renderer,const RenderScene& scene){RgbaImage image;for(unsigned i=0;i<12;++i){if(renderer.render(scene,{},&image))return image;SDL_Delay(1);}throw std::runtime_error("Enhanced 2D capture deferred");}
std::array<unsigned,3> pixel(const RgbaImage& i,float x,float y){require(x>=0&&y>=0&&x<i.width&&y<i.height,"sample outside capture");auto at=(std::size_t(y)*i.width+unsigned(x))*4;return {i.rgba[at],i.rgba[at+1],i.rgba[at+2]};}
std::array<unsigned,3> logical(const RgbaImage& i,float x,float y){return pixel(i,x*i.width/256,y*i.height/240);}
bool pink(std::array<unsigned,3> c){return c[0]>220&&c[1]<30&&c[2]>220;}
bool black(std::array<unsigned,3> c){return c[0]<20&&c[1]<20&&c[2]<20;}
RgbaImage solid(unsigned w,unsigned h,std::array<unsigned char,4> color){RgbaImage i{w,h,std::vector<std::uint8_t>(std::size_t(w)*h*4)};for(std::size_t n=0;n<i.rgba.size();n+=4)std::copy(color.begin(),color.end(),i.rgba.begin()+n);return i;}
void raw(const std::filesystem::path& path,const RgbaImage& image){std::ofstream out(path,std::ios::binary);const std::array<std::uint32_t,2> size{image.width,image.height};out.write(reinterpret_cast<const char*>(size.data()),sizeof(size));out.write(reinterpret_cast<const char*>(image.rgba.data()),std::streamsize(image.rgba.size()));if(!out)throw std::runtime_error("Controlled capture export failed");}
}
void testEnhanced2DGpu(IRenderer& renderer,SDL_Window& window,const std::filesystem::path& root){
    require((SDL_GetWindowFlags(&window)&SDL_WINDOW_MAXIMIZED)==0,
            "Controlled GPU qualification must retain its bounded non-maximized window");
    using Json=nlohmann::json;using Clock=std::chrono::steady_clock;
    const auto folder=std::filesystem::path("test-results/milestone20")/(renderer.validationEnabled()?"gpu-validation":"gpu-release");std::filesystem::create_directories(folder);
    const auto before=renderer.resourceStatistics();Json report;
    {
    Textures textures{renderer};RenderScene scene;scene.clearColor={0,0,0};scene.pixels={256,240,false,false,false,false};scene.captureSceneOnly=true;
    SpriteSizing sizing;sizing.sourceSize=sizing.logicalSize=sizing.visualSize={32,32};
    std::vector<std::uint8_t> reference;
    for(auto size:{std::pair{32U,32U},{64U,64U},{96U,96U},{128U,128U},{256U,256U},{137U,91U}}){
        auto texture=textures.add(solid(size.first,size.second,{255,0,255,255}));SpriteInstance s;s.space=SpriteSpace::screen;s.position={128,120,0};s.texture=texture;sizeSprite(s,sizing,size.first,size.second);scene.sprites={s};
        auto image=capture(renderer,scene);if(reference.empty())reference=image.rgba;else require(reference==image.rgba,"texture resolution changed logical size/pivot");
    }
    report["resolutionPixelReferences"]=6;
    auto art=solid(128,192,{255,0,255,255});for(unsigned y=0;y<art.height;++y)for(unsigned x=0;x<art.width;++x)if(x<8||x>=120||y<8||y>=184)art.rgba[(y*art.width+x)*4+3]=0;
    const auto hd=textures.add(art);SpriteInstance hero;hero.texture=hd;hero.space=SpriteSpace::screen;hero.position={128,120,0};sizing.visualSize={48,72};sizeSprite(hero,sizing,128,192);scene.sprites={hero};
    auto oversized=capture(renderer,scene);require(pink(logical(oversized,108,60)),"oversized pixels clipped to original 32x32 box");raw(folder/"oversized.rgba",oversized);
    scene.sprites[0].position.x=-18;auto edge=capture(renderer,scene);require(pink(logical(edge,1,100)),"offscreen source anchor incorrectly culled visible replacement");
    scene.sprites[0].position.x=-40;auto outside=capture(renderer,scene);require(black(logical(outside,1,100))&&renderer.renderTimings().spriteCulled>0,"visual-bounds culling did not reject fully outside quad");
    scene.sprites={hero};scene.sprites[0].clipRect=Rect2D{0,90,256,30};auto clipped=capture(renderer,scene);require(black(logical(clipped,128,60))&&pink(logical(clipped,128,105)),"authored clip rectangle failed");
    auto green=textures.add(solid(8,8,{0,255,0,255}));auto marker=hero;marker.texture=green;marker.position={200,60,0};marker.size={10,10};marker.pivot={0,0};marker.clipRect.reset();scene.sprites.push_back(marker);auto restored=capture(renderer,scene);require(logical(restored,205,65)[1]>220,"sprite clip leaked to unrelated sprite");
    auto red=textures.add(solid(8,8,{255,0,0,255}));auto rear=marker;rear.texture=red;rear.layer=1;marker.layer=2;scene.sprites={marker,rear};auto layered=capture(renderer,scene);require(logical(layered,205,65)[1]>220,"authored screen priority did not preserve foreground");
    auto checker=solid(2,2,{255,255,255,255});checker.rgba[0]=checker.rgba[1]=checker.rgba[2]=0;checker.rgba[12]=checker.rgba[13]=checker.rgba[14]=0;auto check=textures.add(checker);auto filtered=marker;filtered.texture=check;filtered.size={31,31};scene.sprites={filtered};auto nearest=capture(renderer,scene);scene.sprites[0].style.filter=SpriteFilter::linear;auto linear=capture(renderer,scene);require(nearest.rgba!=linear.rgba,"per-sprite nearest and linear sampling indistinguishable");
    auto minified=solid(256,256,{255,255,255,255});for(unsigned y=0;y<256;++y)for(unsigned x=0;x<256;++x)if((x+y)%2==0){auto at=(y*256+x)*4;minified.rgba[at]=minified.rgba[at+1]=minified.rgba[at+2]=0;}minified.mipmaps=true;
    const auto mipped=textures.add(minified);filtered.texture=mipped;filtered.size={8,8};scene.sprites={filtered};auto mipImage=capture(renderer,scene);auto gray=logical(mipImage,204,64);require(gray[0]>180&&gray[0]<196&&gray[1]==gray[0]&&gray[2]==gray[0],"minified full-image mip sampling did not preserve linear-light average");require(!renderer.updateSpriteTexture(mipped,std::as_bytes(std::span(minified.rgba))),"streaming update accepted stale mip levels");report["optionalMipMinification"]=true;
    // Both renderer paths retain actual world depth and explicit clip rectangles for oversized geometry.
    for(bool advanced:{false,true}){RenderScene world;world.camera={{0,2,10},{0,2,0},Projection::orthographic};world.camera.orthoHeight=8;world.pixels={256,240,false,false,false,false};world.clearColor={0,0,0};world.captureSceneOnly=true;world.graphics.enabled=advanced;
        auto actor=hero;actor.space=SpriteSpace::world;actor.position={0,0,0};auto dimensions=sizing;dimensions.unitsPerLogical=1.F/16;sizeSprite(actor,dimensions,128,192);world.sprites={actor};
        auto unoccluded=capture(renderer,world);require(pink(logical(unoccluded,128,120)),"oversized world sprite absent");
        world.meshes={{Primitive::box,{{0,2,1},{},{.8F,2,.2F}},{{0,1,0},0,1},{}}};auto occluded=capture(renderer,world);auto greenPixel=logical(occluded,128,120);require(greenPixel[1]>greenPixel[0]+100&&greenPixel[1]>greenPixel[2]+100,"foreground 3D mesh did not occlude oversized sprite");
        world.meshes.clear();world.sprites[0].clipRect=Rect2D{0,0,256,110};auto authoredClip=capture(renderer,world);require(black(logical(authoredClip,128,150))&&pink(logical(authoredClip,128,80)),"world oversized clipping failed or used source hardware bounds");}
    report["worldDepthAndClippingPaths"]=2;
    // Native-resolution world remains letterboxed; UI uses physical presentation pixels.
    scene.sprites.clear();scene.pixels={256,240,true,true,false,false};scene.preserveWorldAspect=true;
    const auto native=textures.add(solid(256,240,{0,0,255,255}));scene.originalFrame=SourceView{native,256,240,SourceViewMode::original};
    auto source=std::make_shared<UIFrameState>();source->sourceFrame=42;source->width=256;source->height=240;source->provenance="Original GPU fixture source contract";source->scene="controlled-ui";source->separableRegions=true;
    UIElementState hp;hp.id="health";hp.category=UICategory::hud;hp.confidence=UIConfidence::verified;hp.sourceFrame=42;hp.provenance="Controlled source-owned value";hp.value=2;hp.maximum=4;hp.originalRegion=Rect2D{0,0,100,20};source->elements.push_back(hp);
    auto text=hp;text.id="dialogue";text.category=UICategory::dialogue;text.text="AV HEALTH \xcf\x80";source->elements.push_back(text);
    auto profile=std::make_shared<UIProfile>();profile->logicalSize={320,240};profile->fontFallback={"font-hd","font-symbols"};
    UIBinding bar;bar.id="health";bar.source="health";bar.kind=UIKind::bar;bar.bounds={10,10,100,12};bar.color={0,1,0,1};profile->bindings.push_back(bar);
    UIBinding label;label.id="text";label.source="dialogue";label.kind=UIKind::text;label.font="font-hd";label.bounds={10,40,280,40};label.fontSize=16;label.outlineWidth=1;profile->bindings.push_back(label);
    const auto beforeFonts=renderer.resourceStatistics();auto resources=std::make_shared<UIResources>();
    for(auto name:{"font-hd","font-symbols"}){auto atlas=std::make_shared<const SpriteAtlas>(loadSpriteAtlas(root/"assets/enhanced2d"/(std::string(name)+".json")));auto texture=textures.add(loadAtlasImage(*atlas));resources->fonts.push_back({name,atlas,texture});}
    const auto afterFonts=renderer.resourceStatistics();report["fontResources"]={{"textures",afterFonts.textures-beforeFonts.textures},{"applicationTextureBytes",afterFonts.textureBytes-beforeFonts.textureBytes},{"scope","Vulkan image allocation bytes; driver process memory is separate"}};
    auto ui=std::make_shared<UIPresentation>();ui->profile=profile;ui->state=source;ui->sourceFrame=42;ui->resources=resources;scene.ui=ui;
    auto hud=capture(renderer,scene);require(pixel(hud,60,60)[1]>220,"HD HUD did not render outside native world target");require(renderer.renderTimings().uiGlyphs>0,"bitmap glyphs absent from UI");require(renderer.renderTimings().uiDraws<renderer.renderTimings().uiQuads,"compatible UI quads were not batched");raw(folder/"hd-ui.rgba",hud);
    auto again=capture(renderer,scene);require(again.rgba==hud.rgba,"frozen source UI changed between renders");require(renderer.renderTimings().textCacheHits>0,"unchanged UI text did not reuse cached layout");
    auto nativeScene=scene;nativeScene.ui.reset();nativeScene.sourceView=nativeScene.originalFrame;auto original=capture(renderer,nativeScene);
    source->elements[1].text.reset();auto fallback=capture(renderer,scene);require(fallback.rgba==original.rgba,"unknown semantic dialogue did not preserve full original frame");source->elements[1].text="AV HEALTH \xcf\x80";
    ui->sourceFrame=43;fallback=capture(renderer,scene);require(fallback.rgba==original.rgba,"stale UI frame did not preserve original");ui->sourceFrame=42;
    auto retained=hp;retained.id="original-text";retained.category=UICategory::text;retained.text.reset();retained.originalRegion=Rect2D{32,32,64,32};source->elements.push_back(retained);
    UIBinding region;region.id="retained";region.source="original-text";region.kind=UIKind::originalRegion;region.coordinates=UICoordinates::source;region.bounds=*retained.originalRegion;profile->bindings.push_back(region);
    auto mixed=capture(renderer,scene);const auto viewport=pixelViewport(PixelSettings{256,240,false,true,true},mixed.width,mixed.height);require(pixel(mixed,viewport.x+50*viewport.width/256,viewport.y+50*viewport.height/240)[2]>220,"verified original text region absent");
    profile->bindings.pop_back();source->elements.pop_back();
    for(auto dimensions:{std::pair{800,600},std::pair{960,540},std::pair{960,600},std::pair{1260,540}}){
        require(SDL_SetWindowSize(&window,dimensions.first,dimensions.second),"aspect-ratio resize failed");renderer.resize();auto image=capture(renderer,scene);require(renderer.renderTimings().uiGlyphs>0,"UI lost during aspect change");report["aspects"].push_back({image.width,image.height});}
    require(SDL_SetWindowSize(&window,1152,720),"restore window size failed");renderer.resize();(void)capture(renderer,scene);
    for(auto enabled:{false,true}){
        scene.ui=enabled?ui:nullptr;std::map<std::string,std::vector<double>> samples;
        for(unsigned i=0;i<104;++i){const auto start=Clock::now();require(renderer.render(scene,{}),"performance present deferred");if(i<8)continue;auto t=renderer.renderTimings();samples["renderCall"].push_back(std::chrono::duration<double,std::milli>(Clock::now()-start).count());samples["UI"].push_back(t.uiPreparation);samples["textLayout"].push_back(t.textLayout);samples["UI-draws"].push_back(t.uiDraws);samples["UI-quads"].push_back(t.uiQuads);if(t.frame)samples["GPU"].push_back(*t.frame);}
        for(auto& [name,values]:samples){auto s=sampleStatistics(values);report[enabled?"HD-UI":"world-only"][name]={{"unit",name.starts_with("UI-")?"count":"milliseconds"},{"median",s.median},{"p95",s.p95},{"p99",s.p99},{"max",s.maximum},{"variance",s.variance},{"count",s.count}};}
    }
    report["textCacheHits"]=renderer.renderTimings().textCacheHits;report["validation"]=renderer.validationEnabled();report["device"]=renderer.deviceName();report["apiVersion"]=renderer.graphicsCapabilities().apiVersion;report["driverVersion"]=renderer.graphicsCapabilities().driverVersion;report["source"]= "Original frozen GPU fixture; native gameplay acceptance is separate";
    scene.ui=ui;const auto stressResources=renderer.resourceStatistics();auto& stressText=profile->bindings[1];stressText.bounds={10,40,300,190};stressText.fontSize=6;stressText.outlineWidth=0;stressText.shadow[3]=0;
    const std::string longText(1024,'A');std::vector<double> stressPrepare,stressLayout;unsigned maxGlyphs{},maxQuads{},maxDraws{};const auto stressStart=Clock::now();
    for(unsigned i=0;i<320;++i){source->elements[1].text=longText+std::to_string(i/2);require(renderer.render(scene,{}),"UI glyph stress presentation deferred");auto timing=renderer.renderTimings();require(!timing.uiFallback,"valid stress text fell back");if(i>=8){stressPrepare.push_back(timing.uiPreparation);stressLayout.push_back(timing.textLayout);}maxGlyphs=std::max(maxGlyphs,timing.uiGlyphs);maxQuads=std::max(maxQuads,timing.uiQuads);maxDraws=std::max(maxDraws,timing.uiDraws);}
    const auto endResources=renderer.resourceStatistics();require(endResources.textureUploads==stressResources.textureUploads&&endResources.textures==stressResources.textures,"dynamic text created GPU textures");require(maxGlyphs>=1024&&maxDraws<maxQuads,"glyph stress did not exercise batching");require(renderer.renderTimings().textCacheEntries<=256&&renderer.renderTimings().textCacheGlyphs<=65536,"glyph cache exceeded its budget");
    auto stress=sampleStatistics(stressPrepare),layout=sampleStatistics(stressLayout);report["glyphStress"]={{"presentations",320},{"actualSeconds",std::chrono::duration<double>(Clock::now()-stressStart).count()},{"maxGlyphs",maxGlyphs},{"maxQuads",maxQuads},{"maxDraws",maxDraws},{"UIprepareMedianMs",stress.median},{"UIprepareP95Ms",stress.p95},{"layoutMedianMs",layout.median},{"layoutP95Ms",layout.p95},{"textureUploadsDuringStress",endResources.textureUploads-stressResources.textureUploads},{"textures",endResources.textures},{"textCacheEntries",renderer.renderTimings().textCacheEntries},{"textCacheGlyphs",renderer.renderTimings().textCacheGlyphs},{"textCacheHits",renderer.renderTimings().textCacheHits},{"textCacheMisses",renderer.renderTimings().textCacheMisses}};
    report["glyphStress"]["applicationTextureBytes"]=endResources.textureBytes;report["glyphStress"]["textureByteGrowth"]=endResources.textureBytes-stressResources.textureBytes;
    RenderScene empty;empty.clearColor={0,0,0};(void)capture(renderer,empty);
    }
    const auto after=renderer.resourceStatistics();require(before.meshes==after.meshes&&before.textures==after.textures,"GPU fixture leaked application texture/mesh handles");
    report["resourcesRestored"]=true;std::ofstream(folder/"report.json")<<report.dump(2)<<'\n';
    std::cout<<"Enhanced 2D GPU passed: six resolution references, oversized anchors/culling/clipping, filtering/layers, batched HD UI/text, four aspects, mixed original regions and strict full-frame fallback; report "<<folder/"report.json"<<'\n';
}
} // namespace mrr
