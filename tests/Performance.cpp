// SPDX-License-Identifier: MIT
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>
#include <ModernRetro3dRenderer/Performance.hpp>
#include <ModernRetro3dRenderer/FixedStep.hpp>
#include <ModernRetro3dRenderer/Graphics3D.hpp>
#include <ModernRetro3dRenderer/Character.hpp>
#include <iostream>
#include <limits>
using namespace mrr;
using namespace std::chrono_literals;
TEST_CASE("bounded scheduling preserves rational frames and drains overload without duplicating execution") {
    for(const auto [n,d]:{std::pair{60U,1U},{50U,1U},{60000U,1001U}}) {
        FixedStep clock(n,d);unsigned frames{};
        for(unsigned i=0;i<10000;++i)frames+=clock.advance(1ms,4);
        CHECK(frames==(10ULL*n)/d);CHECK(clock.backlogFrames()<1);CHECK(clock.discardedWallMilliseconds()==0);
    }
    FixedStep clock(60,1);CHECK(clock.advance(250ms,4)==4);CHECK(clock.backlogFrames()==doctest::Approx(11));CHECK(clock.alpha()==1);
    unsigned frames=4;while(clock.backlogFrames()>=1)frames+=clock.advance(0ns,4);CHECK(frames==15);
    CHECK(clock.advance(-1ns,4)==0);CHECK_THROWS(clock.advance(1ms,0));
    for(unsigned i=0;i<100;++i){CHECK(clock.advance(1s,4)==4);CHECK(clock.backlogFrames()<=15);}
    CHECK(clock.discardedWallMilliseconds()>75000);clock.clear();CHECK(clock.backlogFrames()==0);CHECK(clock.discardedWallMilliseconds()==0);
    CHECK(clock.advance(0ns,4)==0); // paused/reset timelines cannot retain catch-up work
}
TEST_CASE("performance history is bounded and rejects misleading samples") {
    PerformanceHistory h;
    for(unsigned i=0;i<20000;++i)h.add("render",i%10);
    CHECK(h.statistics("render").count==512);
    auto v=sampleStatistics({1,2,3,4,100});CHECK(v.median==3);CHECK(v.p95==100);CHECK(v.longFrames==1);CHECK(v.mean==22);
    h.add("render",std::numeric_limits<double>::infinity());h.add("render",-1);CHECK(h.statistics("render").count==512);
    for(unsigned i=0;i<31;++i)h.add(std::to_string(i),1);
    CHECK_THROWS(h.add("over budget",1));h.clear();CHECK(h.names().empty());
}
namespace {
class Resources final:public IRenderer {
public:
    unsigned uploads{},images{},released{};std::uint64_t next=1;
    void resize()noexcept override{};bool render(const RenderScene&,const Overlay&,RgbaImage*)override{return true;}
    TextureId uploadSpriteTexture(const RgbaImage&)override{++images;return next++;}
    void releaseSpriteTexture(TextureId)override{++released;}
    MeshId uploadMesh(const MeshData&)override{++uploads;return next++;}
    void releaseMesh(MeshId)override{++released;}
    std::uint64_t atlasPreview(TextureId)const noexcept override{return 0;}
    std::optional<double> gpuFrameMilliseconds()const noexcept override{return {};}
    std::string_view deviceName()const noexcept override{return "fixture";}
    bool validationEnabled()const noexcept override{return false;}
};
}
TEST_CASE("immutable geometry caching owns frames and invalidates content, order, suppression and clear") {
    Resources r;GeometryPresentation cache(r);auto f=std::make_shared<Graphics3DFrame>();f->confidence=GraphicsConfidence::verified;
    GeometryDraw draw;draw.source=1;draw.geometry="body";draw.mesh.vertices.resize(3);draw.mesh.indices={0,1,2};f->draws={draw};f->sourceOrderDraws=f->draws;
    f->textureIdentity="palette";f->texture={1,1,{255,255,255,255}};
    RenderScene a;cache.append(a,std::shared_ptr<const Graphics3DFrame>(f));REQUIRE(a.meshes.size()==1);auto bytes=cache.statistics().hashedBytes;
    RenderScene b;b.camera.eye.x=100;cache.append(b,std::shared_ptr<const Graphics3DFrame>(f));CHECK(cache.statistics().hashedBytes==bytes);CHECK(cache.statistics().immutableHits==1);CHECK(b.meshes[0].mesh==a.meshes[0].mesh);
    RenderScene ordered;cache.append(ordered,std::shared_ptr<const Graphics3DFrame>(f),{},true);CHECK(ordered.preserveMeshOrder);CHECK(cache.statistics().hashedBytes>bytes);
    const std::array<ObjectId,1> hidden{1};RenderScene suppressed;cache.append(suppressed,std::shared_ptr<const Graphics3DFrame>(f),hidden);CHECK(suppressed.meshes.empty());
    auto changed=std::make_shared<Graphics3DFrame>(*f);changed->draws[0].model.position.x=4;RenderScene moved;cache.append(moved,std::shared_ptr<const Graphics3DFrame>(changed));CHECK(moved.meshes[0].transform.position.x==4);CHECK(r.uploads==1);
    auto dynamic=std::make_shared<Graphics3DFrame>(*changed);dynamic->draws[0].mesh.vertices[0].position.x=2;dynamic->texture.rgba[0]=0;RenderScene updated;cache.append(updated,std::shared_ptr<const Graphics3DFrame>(dynamic));CHECK(r.uploads==2);CHECK(r.images==2);CHECK(updated.meshes[0].mesh!=a.meshes[0].mesh);
    std::weak_ptr<const Graphics3DFrame> owner=dynamic;dynamic.reset();CHECK_FALSE(owner.expired());cache.clear();CHECK(owner.expired());CHECK(cache.meshes()==0);
    for(unsigned i=0;i<80;++i){auto copy=*f;copy.draws[0].geometry=std::to_string(i);RenderScene scene;cache.append(scene,copy);CHECK(cache.meshes()<=32);}
    CHECK(r.released>0);
}
TEST_CASE("one global hierarchy evaluation preserves palettes and all independent attachment transforms") {
    character::SkeletalModel m;m.root=0;
    for(unsigned i=0;i<128;++i){m.nodes.push_back({std::to_string(i),i?int(i-1):-1,{{.001F,.002F,0},{},{1,1,1}}});m.joints.push_back(i);m.inverseBind.push_back(character::matrix({}));}
    auto pose=character::restPose(m);auto g=character::globals(m,pose);
    CHECK(character::skinPalette(m,pose)==character::skinPaletteFromGlobals(m,g));
    for(unsigned i:{0U,20U,70U,127U}) {character::Attachment a{std::to_string(i),{{1,2,3},{},{1,1,1}},{"walk"}};
        CHECK(character::attachmentTransform(m,pose,a,"walk")==character::attachmentFromGlobals(m,g,a,"walk"));CHECK_FALSE(character::attachmentFromGlobals(m,g,a,"idle"));}
    CHECK_THROWS(character::skinPaletteFromGlobals(m,{}));CHECK_THROWS(character::attachmentFromGlobals(m,{}, {},"walk"));
    double sink{};const auto benchmark=[&](bool reuse){auto start=std::chrono::steady_clock::now();for(unsigned n=0;n<1000;++n){
        auto globals=reuse?character::globals(m,pose):std::vector<Matrix>{};auto palette=reuse?character::skinPaletteFromGlobals(m,globals):character::skinPalette(m,pose);sink+=palette[0][12];
        for(unsigned i:{20U,70U,127U}){character::Attachment a{std::to_string(i),{},{}};auto t=reuse?character::attachmentFromGlobals(m,globals,a,"walk"):character::attachmentTransform(m,pose,a,"walk");sink+=(*t)[12];}}
        return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()/1000;};
    const auto reference=benchmark(false),optimized=benchmark(true);CHECK(sink>0);std::cout<<"M19 128-node pose/palette/3 attachments: reference "<<reference<<" ms, reused globals "<<optimized<<" ms per actor\n";
}
