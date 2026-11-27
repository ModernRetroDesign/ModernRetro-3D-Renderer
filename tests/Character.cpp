// SPDX-License-Identifier: MIT
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>
#include <ModernRetro3dRenderer/Character.hpp>
#include <ModernRetro3dRenderer/SpriteBaker.hpp>
#include <nlohmann/json.hpp>
#include <fstream>
#include <cmath>
#include <chrono>
#include <iostream>
#include <numbers>
using namespace mrr;
using namespace mrr::character;
namespace {
std::string read(const std::filesystem::path &p) {std::ifstream f(p,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
auto fixture(std::string file="robot.gltf") {
    const auto root=std::filesystem::path(MRR_CHARACTER_ASSETS);
    return readSkeletalGltf(read(root/file),[&](auto uri){return read(root/std::string(uri));});
}
}
TEST_CASE("skeletal glTF/GLB validates hierarchy, materials, bind pose and bounded influences") {
    auto m=fixture();auto b=fixture("robot.glb");
    CHECK(m.joints.size()==6);CHECK(m.nodes.size()==7);CHECK(m.primitives.size()==5);CHECK(m.clips.size()==9);
    CHECK(m.nodes[3].parent==2);CHECK(b.clips.size()==m.clips.size());
    const auto skin=skinPalette(m,restPose(m));
    auto mesh=skinCpu(m.primitives[0].mesh,skin);
    for(unsigned i=0;i<mesh.vertices.size();++i) {
        CHECK(mesh.vertices[i].position.x==doctest::Approx(m.primitives[0].mesh.vertices[i].position.x));
        CHECK(mesh.vertices[i].position.y==doctest::Approx(m.primitives[0].mesh.vertices[i].position.y));
    }
    auto broken=m;broken.nodes[0].parent=3;CHECK_THROWS(validate(broken));
    broken=m;broken.joints[1]=99;CHECK_THROWS(validate(broken));
    broken=m;broken.primitives[0].mesh.vertices[0].weights[0]=-1;CHECK_THROWS(validate(broken));
    broken=m;broken.primitives[0].mesh.vertices[0].joints[0]=99;CHECK_THROWS(validate(broken));
    broken=m;broken.nodes[1].rest.scale.x=0;CHECK_THROWS(validate(broken));
    broken=m;broken.inverseBind[0][15]=2;CHECK_THROWS(validate(broken));
    auto j=nlohmann::json::parse(read(std::filesystem::path(MRR_CHARACTER_ASSETS)/"robot.gltf"));
    auto import=[&]{return readSkeletalGltf(j.dump(),[&](auto uri){return read(std::filesystem::path(MRR_CHARACTER_ASSETS)/std::string(uri));});};
    j["accessors"][0]["count"]=2000000;CHECK_THROWS(import());
    j["accessors"][0]["count"]=6;j["buffers"][0]["uri"]="../escape.bin";CHECK_THROWS(import());
    j["buffers"][0]["uri"]="robot.bin";j["scenes"].push_back(j["scenes"][0]);CHECK_THROWS(import());
    CHECK_THROWS(readSkeletalGltf("glTF",[](auto){return std::string{};}));
    auto glb=read(std::filesystem::path(MRR_CHARACTER_ASSETS)/"robot.glb");glb[8]=0;CHECK_THROWS(readSkeletalGltf(glb,[](auto){return std::string{};}));
}
TEST_CASE("sampling, quaternion interpolation and default root protection") {
    auto m=fixture();auto c=m.clips[1];
    auto p=sample(m,c,c.duration/2,false);
    CHECK(p[0].translation.x==doctest::Approx(.7));
    CHECK(std::abs(p[4].rotation.x)>.1F);
    auto removed=constrainRoot(m,p);
    CHECK(removed.x==doctest::Approx(.7));CHECK(p[0].translation==Vec3{});
    auto end=sample(m,c,c.duration,true);CHECK(end[4].rotation.x==doctest::Approx(0));
    auto q=slerp({0,0,0,1},{0,1,0,0},.5F);CHECK(q.y==doctest::Approx(std::sqrt(.5F)));
    auto negative=slerp(q,{-q.x,-q.y,-q.z,-q.w},.5F);CHECK(negative.y==doctest::Approx(q.y));
    p=sample(m,c,c.duration/2,false);constrainRoot(m,p,{.1F,false});CHECK(dot(p[0].translation,p[0].translation)==doctest::Approx(.01F));
}
TEST_CASE("snapshot controller keeps one-shot phase, blends interruptions, resets rewind") {
    auto m=fixture();Controller control;PlaybackRequest r;r.clip="idle";
    control.update(m,r,1,0);control.update(m,r,2,.2);CHECK(control.diagnostics().seconds==doctest::Approx(.2));
    r.clip="attack";r.loop=false;r.fade=.2;r.priority=4;control.update(m,r,3,.3);
    control.update(m,r,4,.4);CHECK(control.diagnostics().blendWeight==doctest::Approx(.5));
    auto before=control.diagnostics().seconds;control.update(m,r,4,.4);CHECK(control.diagnostics().seconds==before);
    r.clip="walk";r.priority=0;control.update(m,r,5,.5);CHECK(control.diagnostics().current=="attack");
    r.clip="attack";r.priority=4;control.update(m,r,6,1);CHECK(control.diagnostics().completed);CHECK(control.diagnostics().completionEvent);
    control.update(m,r,7,1.1);CHECK_FALSE(control.diagnostics().completionEvent);
    r.clip="walk";r.loop=true;control.update(m,r,8,1.2);CHECK(control.diagnostics().current=="walk");
    r.clip="hurt";r.fade=.4;r.priority=8;control.update(m,r,9,1.3);CHECK(control.diagnostics().blendWeight==0);
    control.update(m,r,1,0);CHECK(control.diagnostics().seconds==0);
}
TEST_CASE("rule retargeting aligns rest pose and scales translation without gameplay access") {
    auto s=fixture(),t=fixture("robot-tall.gltf");RetargetProfile mapping;
    for(unsigned i=0;i<6;++i)mapping.joints.push_back({s.nodes[i].name,t.nodes[i].name});
    CHECK(validateRetarget(s,t,mapping).empty());
    auto p=retarget(s,restPose(s),t,mapping);CHECK(p[2].translation==t.nodes[2].rest.translation);
    auto animated=sample(s,s.clips[1],.2,false);auto target=retarget(s,animated,t,mapping);
    CHECK(target[4].rotation.x==doctest::Approx(animated[4].rotation.x));
    mapping.joints[2].target="absent";CHECK_FALSE(validateRetarget(s,t,mapping).empty());CHECK_THROWS(retarget(s,animated,t,mapping));
    mapping.joints[2].target="legL";CHECK_FALSE(validateRetarget(s,t,mapping).empty());
    mapping.joints.clear();mapping.joints.push_back({"arm","arm",{0,0,.70710677F,.70710677F},2});
    auto translated=restPose(s);translated[2].translation.x+=.1F;
    auto corrected=retarget(s,translated,t,mapping);CHECK(corrected[2].translation.y>t.nodes[2].rest.translation.y+.2F);
    t.nodes[2].rest.rotation={0,.70710677F,0,.70710677F};auto aligned=retarget(s,restPose(s),t,mapping);
    CHECK(aligned[2].rotation.y==doctest::Approx(t.nodes[2].rest.rotation.y));CHECK(aligned[2].rotation.w==doctest::Approx(t.nodes[2].rest.rotation.w));
}
TEST_CASE("priority rejection preserves current rate and singular blended normals remain finite") {
    auto m=fixture();Controller c;PlaybackRequest r;r.clip="attack";r.loop=false;r.rate=2;r.offset=.1;r.priority=9;
    c.update(m,r,1,0);CHECK(c.diagnostics().seconds==doctest::Approx(.1));
    r.clip="walk";r.priority=0;r.rate=8;c.update(m,r,2,.05);CHECK(c.diagnostics().current=="attack");CHECK(c.diagnostics().seconds==doctest::Approx(.2));
    auto mesh=m.primitives[0].mesh;for(auto &v:mesh.vertices){v.joints={0,1,0,0};v.weights={.5F,.5F,0,0};}
    const std::vector<Matrix> palette{matrix({}),matrix({{},{0,0,1,0},{1,1,1}})};
    auto collapsed=skinCpu(mesh,palette);for(auto &v:collapsed.vertices){CHECK(std::isfinite(v.position.x));CHECK(std::isfinite(v.normal.x));}
    Controller observed;PlaybackRequest phase;phase.clip="attack";phase.loop=false;phase.priority=8;phase.observedSeconds=.1;
    observed.update(m,phase,1,0);CHECK(observed.diagnostics().observedPhase);
    phase.clip="walk";phase.priority=0;phase.loop=true;phase.observedSeconds=0;observed.update(m,phase,2,.05);
    CHECK(observed.diagnostics().seconds==doctest::Approx(.15));CHECK_FALSE(observed.diagnostics().observedPhase);
    observed.update(m,phase,3,.6);CHECK(observed.diagnostics().completed);
    phase.observedSeconds=.4;observed.update(m,phase,4,.65);CHECK(observed.diagnostics().current=="walk");CHECK(observed.diagnostics().observedPhase);
}
TEST_CASE("joint attachments follow pose, missing/hidden refs fall back, event replay deduplicates") {
    auto m=fixture();Attachment a;a.joint="hand";a.states={"attack"};
    auto p=sample(m,m.clips[6],.25,false);constrainRoot(m,p);
    auto weapon=attachmentTransform(m,p,a,"attack");REQUIRE(weapon);CHECK_FALSE(attachmentTransform(m,p,a,"idle"));
    auto rest=attachmentTransform(m,restPose(m),a,"attack");REQUIRE(rest);CHECK(*weapon!=*rest);
    a.joint="missing";CHECK_FALSE(attachmentTransform(m,p,a,"attack"));
    EventLedger ledger;CHECK(ledger.consume(10,123));CHECK_FALSE(ledger.consume(10,123));CHECK_FALSE(ledger.consume(11,123));CHECK_FALSE(ledger.consume(10,0));
    CHECK(ledger.consume(1,123));
}
TEST_CASE("real skeletal clips bake deterministic directional atlases with final palette and timing") {
    using namespace mrr::reconstruction;
    auto rig=fixture();auto model=skeletalModel(rig,"test-robot","Original author","MIT","original fixture",8,{"idle","walk","attack","jump"});
    BakeSettings s;s.resolution=16;s.frames=3;s.pixels=pixelPreset("8bit");s.pixels.upscale=2;s.shadingBands=4;
    for(unsigned directions:{4,8,16}) {
        s.directions=directions;auto a=bakeSprites(model,s),b=bakeSprites(model,s);
        CHECK(a.image.rgba==b.image.rgba);CHECK(a.atlasJson==b.atlasJson);CHECK(a.metadataJson==b.metadataJson);
        CHECK(a.atlas.frames.size()==4*3*directions);
        unsigned visible{},transparent{};
        for(std::size_t i=0;i<a.image.rgba.size();i+=4) {
            if(!a.image.rgba[i+3]){++transparent;continue;}++visible;
            std::array<std::uint8_t,3> c{a.image.rgba[i],a.image.rgba[i+1],a.image.rgba[i+2]};
            CHECK(std::ranges::find(s.pixels.palette,c)!=s.pixels.palette.end());
        }
        CHECK(visible>0);CHECK(transparent>visible);
        auto alignmentSettings=s;alignmentSettings.frames=1;alignmentSettings.clips={"idle"};alignmentSettings.pixels=pixelPreset("hd");alignmentSettings.ambient=1;alignmentSettings.shadingBands=0;
        const auto alignment=bakeSprites(model,alignmentSettings);const auto &cell=alignment.atlas.frames.front();unsigned minBlue=cell.width,maxBlue{},blue{};
        for(unsigned y=0;y<cell.height;++y)for(unsigned x=0;x<cell.width;++x) {
            const auto at=((std::size_t(cell.y+y)*alignment.image.width)+cell.x+x)*4;
            if(alignment.image.rgba[at+3]&&int(alignment.image.rgba[at+2])>int(alignment.image.rgba[at])+25&&int(alignment.image.rgba[at+1])>int(alignment.image.rgba[at])+15) {
                ++blue;minBlue=std::min(minBlue,x);maxBlue=std::max(maxBlue,x);
            }
        }
        REQUIRE(blue>0);CHECK(std::abs((minBlue+maxBlue)*.5F-cell.width*.5F)<=1.F);
        CHECK(a.atlas.actors.at("test-robot").pivot.x==doctest::Approx(.5));
        const auto metadata=nlohmann::json::parse(a.metadataJson);CHECK(metadata.at("sourceCapability")=="validated skeletal clips evaluated by CPU reference");
        auto atlas=nlohmann::json::parse(a.atlasJson);unsigned ms{};
        for(auto &f:atlas.at("actors").at("test-robot").at("clips").at("walk").at("directions")[0].at("frames"))ms+=f.at("ms").get<unsigned>();
        CHECK(ms==800);
    }
    CHECK_THROWS(skeletalModel(rig,"bad","a","MIT","s",0));
    s.directions=5;CHECK_THROWS(bakeSprites(model,s));
    s.directions=4;SpriteBakeCache cache;auto cached=cache.get(model,s);auto reused=cache.get(model,s);
    CHECK(cached==reused);CHECK(cache.hits()==1);
    auto changed=s;changed.pixels.outlineColor={255,255,255};CHECK(bakeFingerprint(model,s)!=bakeFingerprint(model,changed));
    auto other=model;other.clips[0].poses[0].mesh.vertices[0].position.x+=.1F;CHECK(bakeFingerprint(model,s)!=bakeFingerprint(other,s));
    s.clips={"walk"};s.sampleFps=10;s.startSeconds=.1;s.endSeconds=.5;
    auto ranged=sampleSkeletalFrames(model,s);REQUIRE(ranged.clips.size()==1);CHECK(ranged.clips[0].poses.size()==4);
    CHECK(ranged.clips[0].duration==doctest::Approx(.4));
    auto fps=bakeSprites(model,s);CHECK(fps.atlas.frames.size()==16);
    s.keyframeAligned=true;auto keyed=sampleSkeletalFrames(model,s);CHECK(keyed.clips[0].poses.size()==2);
    s.endSeconds=2;CHECK_THROWS(bakeSprites(model,s));
    s.endSeconds=0;s.startSeconds=0;s.keyframeAligned=false;s.sampleFps=0;s.startAngle=std::numbers::pi_v<float>/2;
    auto angled=bakeSprites(model,s);const auto &definition=angled.atlas.actors.at("test-robot");CHECK(definition.directionOffsetRadians==doctest::Approx(s.startAngle));
    ObjectState actor;actor.id=1;actor.animation=AnimationState{"walk",0,true};SpriteAnimator animator;
    auto sprite=animator.sample(actor,definition,angled.atlas,1,{{5,1,0},{0,1,0},Projection::orthographic},0,{&definition,"walk"});CHECK(sprite.direction==0);
    sprite=animator.sample(actor,definition,angled.atlas,1,{{0,1,5},{0,1,0},Projection::orthographic},0,{&definition,"walk"});CHECK(sprite.direction==3);
}
TEST_CASE("character reference timings expose CPU skin, retarget, blending and attachment costs") {
    auto s=fixture(),t=fixture("robot-tall.glb");RetargetProfile mapping;
    for(unsigned i=0;i<6;++i)mapping.joints.push_back({s.nodes[i].name,t.nodes[i].name});
    double sampling{},retargetMs{},skin{},attachment{};unsigned vertices{};
    for(unsigned i=0;i<100;++i) {
        auto start=std::chrono::steady_clock::now();auto p=sample(s,s.clips[1],i*.01,true);
        p=blend(restPose(s),p,.6F);constrainRoot(s,p);
        const auto ms=[&]{return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();};
        sampling+=ms();start=std::chrono::steady_clock::now();auto target=retarget(s,p,t,mapping);retargetMs+=ms();
        start=std::chrono::steady_clock::now();auto palette=skinPalette(t,target);
        for(auto &part:t.primitives)vertices+=unsigned(skinCpu(part.mesh,palette).vertices.size());skin+=ms();
        start=std::chrono::steady_clock::now();REQUIRE(attachmentTransform(t,target,{"hand"},"walk"));attachment+=ms();
    }
    CHECK(vertices==12000);
    std::cout<<"M18 CPU reference 100 poses/120 vertices: sampling+blend+root "<<sampling/100<<" ms, compatible retarget "<<retargetMs/100<<" ms, palette+CPU skin "<<skin/100<<" ms, joint attachment "<<attachment/100<<" ms\n";
}
