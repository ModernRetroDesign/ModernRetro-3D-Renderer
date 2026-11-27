// SPDX-License-Identifier: MIT
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>
#include <ModernRetro3dRenderer/EnhancedSprite.hpp>
#include <ModernRetro3dRenderer/Sprite.hpp>
#include <ModernRetro3dRenderer/UI.hpp>
#include <ModernRetro3dRenderer/Renderer.hpp>
#include <sstream>
using namespace mrr;
TEST_CASE("optional mip chains preserve linear-light coverage, transparent-edge color and arbitrary odd extents"){
    RgbaImage image{2,1,{255,0,0,255,0,0,255,0},true};auto chain=textureMipChain(image);REQUIRE(chain.levels.size()==2);CHECK(chain.bytes[8]==255);CHECK(chain.bytes[9]==0);CHECK(chain.bytes[10]==0);CHECK(chain.bytes[11]==128);
    image={2,1,{255,255,255,255,0,0,0,255},true};chain=textureMipChain(image);CHECK(chain.bytes[8]==188);CHECK(chain.bytes[11]==255);CHECK(textureMipChain(image,true).bytes[8]==128);
    image={3,1,{0,0,0,255,0,0,0,255,255,255,255,255},true};chain=textureMipChain(image,true);CHECK(chain.bytes[12]==85);CHECK(chain.levels.back().width==1);
    image.mipmaps=false;CHECK(textureMipChain(image).levels.size()==1);image.rgba.pop_back();CHECK_THROWS(textureMipChain(image));
}

TEST_CASE("texture scale is independent of logical display and stable source anchor") {
    SpriteSizing sizing;sizing.sourceSize=sizing.logicalSize=sizing.visualSize={32,32};
    for(unsigned multiplier:{1U,2U,3U,4U,8U}){
        SpriteInstance s;s.space=SpriteSpace::screen;s.position={70,100,0};
        sizeSprite(s,sizing,32*multiplier,32*multiplier);
        CHECK(s.size==Vec2{32,32});CHECK(s.logicalSize==Vec2{32,32});CHECK(s.sourceSize==Vec2{32,32});
        auto p=spritePlane(s,{},false);CHECK(p.origin==Vec3{54,68,0});CHECK(s.position==Vec3{70,100,0});
    }
    SpriteInstance arbitrary;sizeSprite(arbitrary,sizing,137,291);CHECK(arbitrary.size==Vec2{32,32});
}
TEST_CASE("oversized variable frames keep feet and custom attachment pivots stable") {
    SpriteSizing s;s.sourceSize=s.logicalSize={32,32};s.visualSize={48,72};
    SpriteInstance actor;actor.position={90,120,0};actor.space=SpriteSpace::screen;
    for(auto size:{Vec2{48,72},Vec2{56,72},Vec2{112,80},Vec2{96,48}}){
        s.visualSize=size;sizeSprite(actor,s,128,192);auto p=spritePlane(actor,{},false);
        CHECK(p.origin+p.right*.5F+p.down==actor.position);
        CHECK(actor.size==size);
    }
    s.visualSize={48,72};s.pixelPivot=Vec2{40,192};sizeSprite(actor,s,128,192);
    auto p=spritePlane(actor,{},false);CHECK(p.origin+p.right*(40.F/128)+p.down==actor.position);
    sizeSprite(actor,s,128,192,true);p=spritePlane(actor,{},false);
    CHECK(p.origin+p.right*(1-40.F/128)+p.down==actor.position);
    s.offset={10,-4};s.pixelPivot.reset();sizeSprite(actor,s,128,192,false,false,{2,3});p=spritePlane(actor,{},false);
    CHECK(p.origin+p.right*.5F+p.down==Vec3{102,119,0});
    CHECK(actor.position==Vec3{90,120,0});
}
TEST_CASE("explicit overflow clipping crops UVs while default never inherits hardware bounds") {
    SpriteSizing s;s.logicalSize={32,32};s.visualSize={96,64};
    SpriteInstance a;a.space=SpriteSpace::screen;sizeSprite(a,s,192,128);CHECK(a.size==Vec2{96,64});
    s.overflow=false;sizeSprite(a,s,192,128);CHECK(a.size==Vec2{32,32});
    CHECK(a.uv.u0==doctest::Approx(1.F/3));CHECK(a.uv.u1==doctest::Approx(2.F/3));CHECK(a.uv.v0==doctest::Approx(.5));
    CHECK(spritePlane(a,{},false).origin==Vec3{-16,-32,0});
}
TEST_CASE("visibility tests the actual visual quad including offscreen source anchors and camera scrolling") {
    PixelSettings px{320,240,false,true,false};auto clip=screenProjection(px,{0,0,320,240},320,240);
    SpriteInstance s;s.space=SpriteSpace::screen;s.position={-10,100,0};s.size={48,72};
    CHECK_FALSE(spriteOutsideClip(spritePlane(s,{},false),clip));
    s.position.x=-25;CHECK(spriteOutsideClip(spritePlane(s,{},false),clip));
    s.position.x=330;CHECK_FALSE(spriteOutsideClip(spritePlane(s,{},false),clip));
    s.position.x=345;CHECK(spriteOutsideClip(spritePlane(s,{},false),clip));
    CameraState camera{{0,0,10},{0,0,0},Projection::orthographic};camera.orthoHeight=240;
    s.space=SpriteSpace::world;s.position={170,0,0};auto world=clipFromWorld(camera,320.F/240);
    CHECK_FALSE(spriteOutsideClip(spritePlane(s,camera,false),world));
    camera.eye.x=camera.target.x= -80;world=clipFromWorld(camera,320.F/240);
    CHECK(spriteOutsideClip(spritePlane(s,camera,false),world));
}
TEST_CASE("strict sizing serialization validates author edits and preserves authored clip, pivot and units") {
    auto s=parseSpriteSizing(R"({"sourceSize":[32,32],"logicalSize":[32,32],"visualSize":[48,72],"unitsPerLogical":0.0625,"anchor":"bottom-center","clip":[0,32,256,208],"layer":3})");
    auto copy=parseSpriteSizing(serializeSpriteSizing(s));CHECK(copy.clip==s.clip);CHECK(copy.pivot==s.pivot);CHECK(copy.visualSize==s.visualSize);
    SpriteInstance sprite;sizeSprite(sprite,s,128,192);CHECK(sprite.size==Vec2{3,4.5F});
    CHECK_THROWS(parseSpriteSizing(R"({"logicalSize":[0,32]})"));
    CHECK_THROWS(parseSpriteSizing(R"({"logicalSize":[32,32],"visualSize":[-1,72]})"));
    CHECK_THROWS(parseSpriteSizing(R"({"logicalSize":[32,32],"inventCollision":true})"));
    CHECK_THROWS(parseSpriteSizing(R"({"logicalSize":[32,32],"anchor":"center","pixelPivot":[2,3]})"));
    CHECK_THROWS(parseSpriteSizing(R"({"logicalSize":[32,32],"layer":1.5})"));
}
TEST_CASE("atlas version two carries variable rect geometry without disturbing source-clock phase") {
    std::istringstream input(R"({"version":2,"texture":"fixture.png","width":256,"height":256,"frames":[{"x":0,"y":0,"width":128,"height":192},{"x":128,"y":0,"width":112,"height":80}],"actors":{"player":{"size":[32,32],"sizing":{"logicalSize":[32,32],"visualSize":[48,72]},"frameSizing":[{"frame":1,"sizing":{"logicalSize":[32,32],"visualSize":[112,80]}}],"defaultClip":"attack","clips":{"attack":{"loop":false,"directions":[{"frames":[{"index":0,"ms":100},{"index":1,"ms":100}]}]}}}}})");
    auto atlas=readSpriteAtlas(input);auto& def=atlas.actors.at("player");
    ObjectState object{1,ObjectType::player,{{50,70,0}}};object.animation=AnimationState{"attack",.15,true};
    SpriteAnimator animator;auto instance=animator.sample(object,def,atlas,1,{},.15);
    CHECK(instance.size==Vec2{112,80});CHECK(instance.frame==1);CHECK(instance.animationSeconds==.15);
    instance.space=SpriteSpace::screen;CHECK(spritePlane(instance,{},false).origin+Vec3{56,80,0}==object.transform.position);
    CHECK(atlas.uv(1).u0==.5F);CHECK(atlas.uv(1).v1==doctest::Approx(80.F/256));
}
namespace {
BitmapFont font(){
    BitmapFont f;for(std::uint32_t cp=32;cp<127;++cp)f.glyphs.emplace(cp,FontGlyph{unsigned(cp-32),8,{},{7,8}});
    f.glyphs.emplace(0xfffd,FontGlyph{95,8,{},{7,8}});f.kerning[{65,86}]=-2;return f;
}
}
TEST_CASE("UTF-8 font fallback, kerning, wrap and alignment use explicit metrics") {
    auto latin=font();BitmapFont greek;greek.glyphs.emplace(0x3c0,FontGlyph{0,8,{},{8,8}});
    const BitmapFont* fonts[]{&latin,&greek};
    auto text=layoutText("AV",fonts,8,0);CHECK(text.width==14);CHECK(text.glyphs.at(1).position.x==6);
    text=layoutText("A \xcf\x80",fonts,8,0);CHECK(text.validUtf8);CHECK(text.fallbackGlyphs==1);CHECK(text.missingGlyphs==0);CHECK(text.glyphs.at(1).font==1);
    text=layoutText("A A",fonts,8,16,TextAlign::center);CHECK(text.lines==2);CHECK(text.glyphs.back().position==Vec2{4,8});
    text=layoutText("A\nV",fonts,16,32,TextAlign::right,1.5F);CHECK(text.lines==2);CHECK(text.height==48);CHECK(text.glyphs.back().position==Vec2{16,24});
    text=layoutText("\xf0\x80\x80\x80",fonts,8,0);CHECK_FALSE(text.validUtf8);
    text=layoutText("\xe2\x98\x83",fonts,8,0);CHECK(text.missingGlyphs==1);
    text=layoutText("\xd7\x90",fonts,8,0);CHECK(text.complexShapingRequired);
    CHECK_THROWS(layoutText(std::string(4097,'A'),fonts,8,0));
}
TEST_CASE("text cache is bounded and retains owned layouts across eviction") {
    auto f=font();const BitmapFont* fonts[]{&f};TextLayoutCache cache;
    unsigned calls{};auto build=[&]{++calls;return layoutText("AV",fonts,8,0);};
    auto first=cache.get("font-generation-1:AV",build);CHECK(cache.get("font-generation-1:AV",build)==first);CHECK(calls==1);
    for(unsigned i=0;i<1000;++i)cache.get(std::to_string(i),build);
    CHECK(cache.statistics().entries==256);CHECK(cache.statistics().glyphs<=65536);CHECK(cache.statistics().evictions>0);CHECK(first->width==14);
    cache.clear();CHECK(cache.statistics().entries==0);CHECK(first->width==14);
}
TEST_CASE("bitmap font parser rejects ambiguous glyphs and invalid frame or Unicode references") {
    const auto valid=R"({"lineHeight":8,"glyphs":[{"codepoint":65,"frame":0,"advance":6,"size":[5,7]},{"codepoint":86,"frame":1,"advance":6,"size":[5,7]}],"kerning":[[65,86,-1]]})";
    auto f=parseBitmapFont(valid,2);CHECK(f.glyphs.size()==2);CHECK(f.kerning.at({65,86})==-1);
    CHECK_THROWS(parseBitmapFont(valid,1));
    CHECK_THROWS(parseBitmapFont(R"({"lineHeight":8,"glyphs":[{"codepoint":55296,"frame":0,"advance":6,"size":[5,7]}]})",1));
    CHECK_THROWS(parseBitmapFont(R"({"lineHeight":0,"glyphs":[]})",1));
}
namespace {
struct InterfaceFixture{
    std::shared_ptr<UIProfile> profile=std::make_shared<UIProfile>();
    std::shared_ptr<UIFrameState> state=std::make_shared<UIFrameState>();
    std::shared_ptr<UIResources> resources=std::make_shared<UIResources>();
    UIPresentation view;UIContext context{640,480,{0,0,640,480},{0,0,640,480},99,320,240,false};
    TextLayoutCache cache;UIBatch output;
    InterfaceFixture(){
        profile->logicalSize={320,240};profile->safeMargins={0,0,0,0};
        state->sourceFrame=3;state->width=320;state->height=240;state->provenance="Original controlled UI contract";state->separableRegions=true;
        UIElementState health;health.id="health";health.category=UICategory::hud;health.confidence=UIConfidence::verified;health.provenance="Verified read-only health field";health.sourceFrame=3;health.value=2;health.maximum=4;health.originalRegion=Rect2D{0,0,100,16};state->elements.push_back(health);
        UIBinding bar;bar.id="health-bar";bar.source="health";bar.kind=UIKind::bar;bar.bounds={10,10,100,10};profile->bindings.push_back(bar);
        view.profile=profile;view.state=state;view.sourceFrame=3;view.resources=resources;
    }
    void run(){compileUI(view,context,cache,output);}
};
}
TEST_CASE("HUD geometry uses authoritative values and physical safe-area layouts across aspect ratios") {
    InterfaceFixture f;
    for(auto size:{Vec2{640,480},Vec2{1280,720},Vec2{1280,800},Vec2{1680,720}}){
        f.context.width=unsigned(size.x);f.context.height=unsigned(size.y);f.context.worldViewport={0,0,size.x,size.y};f.run();
        REQUIRE_FALSE(f.output.fullFrameFallback);REQUIRE(f.output.quads.size()==2);CHECK(f.output.quads.back().bounds.width==f.output.quads.front().bounds.width*.5F);
        CHECK(f.state->elements[0].value==2); // compilation has no write authority
    }
    f.profile->safeMargins={8,8,8,8};auto& b=f.profile->bindings[0];b.anchor={1,0};b.pivot={1,0};b.bounds={0,0,100,10};f.context.width=640;f.context.height=480;f.run();
    CHECK(f.output.quads.front().bounds.x+f.output.quads.front().bounds.width==624);
    f.state->elements[0].value=5;f.run();CHECK(f.output.fullFrameFallback);CHECK(f.output.quads.empty());
}
TEST_CASE("UI frame association, unknown classification and invalid semantic values fail to original") {
    InterfaceFixture f;f.state->elements[0].sourceFrame=2;f.run();CHECK(f.output.fullFrameFallback);
    f.state->elements[0].sourceFrame=3;f.state->elements[0].confidence=UIConfidence::candidate;f.run();CHECK(f.output.fullFrameFallback);
    auto c=classifyUIRegion({{0,0,80,20},100,true,{},"Screen-stable observation"});CHECK(c.category==UICategory::unknown);CHECK(c.confidence==UIConfidence::candidate);
    c=classifyUIRegion({{0,0,80,20},100,true,UICategory::hud,"Reviewed original fixture field"});CHECK(c.confidence==UIConfidence::reviewed);
    f.state->elements[0].confidence=UIConfidence::verified;f.view.sourceFrame=4;f.run();CHECK(f.output.fullFrameFallback);
    f.view.sourceFrame=3;f.state->elements.push_back(f.state->elements[0]);f.run();CHECK(f.output.fullFrameFallback);
}
TEST_CASE("source erasure requires verified clean regions and keeps explicit original regions available") {
    InterfaceFixture f;f.context.originalBehind=true;f.run();CHECK(f.output.fullFrameFallback);
    f.profile->bindings[0].sourceCover=std::array<float,4>{0,0,0,1};f.run();CHECK_FALSE(f.output.fullFrameFallback);CHECK(f.output.quads.size()==3);
    f.state->separableRegions=false;f.run();CHECK(f.output.fullFrameFallback);CHECK(f.output.quads.empty());
    f.state->separableRegions=true;auto& b=f.profile->bindings[0];b.kind=UIKind::originalRegion;b.sourceCover.reset();f.run();CHECK_FALSE(f.output.fullFrameFallback);CHECK(f.output.sourceRegions==1);CHECK(f.output.quads[0].texture==99);
    f.context.originalTexture=0;f.run();CHECK(f.output.fullFrameFallback);
}
TEST_CASE("text compositor caches layout, uses font fallback and retains original when exact text is unavailable") {
    InterfaceFixture f;auto atlas=std::make_shared<SpriteAtlas>();atlas->width=atlas->height=128;for(unsigned i=0;i<96;++i)atlas->frames.push_back({0,0,8,8});atlas->font=font();
    f.resources->fonts.push_back({"original",atlas,7});auto& b=f.profile->bindings[0];b.kind=UIKind::text;b.font="original";b.bounds={0,0,100,40};b.shadow={0,0,0,0};
    f.state->elements[0].text="AV";f.run();CHECK_FALSE(f.output.fullFrameFallback);CHECK(f.output.glyphs==2);f.run();CHECK(f.cache.statistics().hits==1);
    auto changed=std::make_shared<SpriteAtlas>(*atlas);changed->font->glyphs[65].advance=20;f.resources->fonts[0].atlas=changed;f.run();CHECK(f.cache.statistics().misses==2);
    f.state->elements[0].text.reset();f.run();CHECK(f.output.fullFrameFallback);
    f.state->elements[0].text="\xe2\x98\x83";f.run();CHECK(f.output.fullFrameFallback);CHECK(f.output.quads.empty());
}
TEST_CASE("nine-slice panels, clipping and source-owned selection/transition state compile without menu logic") {
    InterfaceFixture f;auto& b=f.profile->bindings[0];b.kind=UIKind::panel;b.asset="panel";b.nineSlice=4;b.bounds={0,0,100,40};b.clip=Rect2D{0,0,80,40};
    f.resources->textures.emplace("panel",UITextureSource{8,16,16});f.run();CHECK_FALSE(f.output.fullFrameFallback);CHECK(f.output.quads.size()<=9);CHECK(f.output.quads.size()>1);
    for(auto& q:f.output.quads)CHECK(q.clip.width==160);
    b.asset.clear();b.nineSlice=0;b.kind=UIKind::selection;b.selectedOnly=true;f.run();CHECK(f.output.quads.empty());f.state->elements[0].selected=true;f.run();CHECK(f.output.quads.size()==1);
    b.kind=UIKind::transition;b.selectedOnly=false;f.state->elements[0].phase=.25F;f.run();CHECK(f.output.quads[0].color[3]==.25F);
}
TEST_CASE("UI profile validation and save serialization preserve explicit source mappings") {
    auto p=parseUIProfile(R"({"version":1,"logicalSize":[320,240],"safeMargins":[8,8,8,8],"fontFallback":["font"],"bindings":[{"id":"hp","source":"health","kind":"bar","bounds":[0,0,100,12]},{"id":"speech","source":"dialogue","kind":"text","bounds":[0,180,300,40],"font":"font","textMode":"source"}]})");
    auto copy=parseUIProfile(serializeUIProfile(p));CHECK(copy.bindings.size()==2);CHECK(copy.bindings[1].source=="dialogue");
    CHECK_THROWS(parseUIProfile(R"({"version":2,"logicalSize":[320,240],"bindings":[]})"));
    CHECK_THROWS(parseUIProfile(R"({"version":1,"logicalSize":[16,16],"safeMargins":[8,8,8,8],"bindings":[]})"));
    CHECK_THROWS(parseUIProfile(R"({"version":1,"logicalSize":[320,240],"bindings":[{"id":"hp","source":"health","kind":"bar","bounds":[0,0,100,12],"sourceCover":[0,0,0,0.5]}]})"));
}
