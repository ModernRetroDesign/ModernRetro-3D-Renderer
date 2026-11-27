// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/ProfileRuntime.hpp>
#include <ModernRetro3dRenderer/SpriteBaker.hpp>
#include <fstream>
#include <iostream>
#include <chrono>
#include <cmath>
#include <sstream>
#include <numbers>
namespace mrr {
void testCharacterGpu(IRenderer &renderer,const std::filesystem::path &root) {
    const auto require=[](bool b,const char *s){if(!b)throw std::runtime_error(s);};
    const auto read=[](const std::filesystem::path &p){std::ifstream f(p,std::ios::binary);if(!f)throw std::runtime_error("Original character fixture missing");return std::string(std::istreambuf_iterator<char>(f),{});};
    auto model=character::readSkeletalGltf(read(root/"assets/characters/robot.glb"),[](auto){return std::string{};});
    std::vector<MeshId> meshes;
    for(const auto &p:model.primitives)meshes.push_back(renderer.uploadMesh(p.mesh));
    unsigned differences{};
    for(const double time:{0.,.125,.25,.4}) {
        auto pose=character::sample(model,model.clips[6],time,false);character::constrainRoot(model,pose);
        auto palette=std::make_shared<const std::vector<Matrix>>(character::skinPalette(model,pose));
        RenderScene gpu;gpu.camera={{0,1,4},{0,.8F,0},Projection::orthographic,.72F,2.5F};gpu.clearColor={.03F,.04F,.05F};
        gpu.graphics=graphicsPreset(Quality::low);gpu.graphics.enabled=true;gpu.graphics.toneMap=ToneMap::none;gpu.graphics.ambient={.35F,.35F,.35F};
        RenderScene cpu=gpu;std::vector<MeshId> reference;
        for(unsigned i=0;i<model.primitives.size();++i) {
            gpu.meshes.push_back({Primitive::box,{},model.primitives[i].material,1,meshes[i]});gpu.meshes.back().skin=palette;
            const auto id=renderer.uploadMesh(character::skinCpu(model.primitives[i].mesh,*palette));reference.push_back(id);
            cpu.meshes.push_back({Primitive::box,{},model.primitives[i].material,1,id});
        }
        RgbaImage a,b;require(renderer.render(gpu,{},&a)&&renderer.render(cpu,{},&b),"Character GPU reference render failed");
        require(a.rgba.size()==b.rgba.size(),"Character reference dimensions differ");
        unsigned different{},visible{};
        for(std::size_t i=0;i<a.rgba.size();i+=4) {
            if(a.rgba[i]+a.rgba[i+1]+a.rgba[i+2]>70)++visible;
            int delta{};for(unsigned c=0;c<3;++c)delta+=std::abs(int(a.rgba[i+c])-int(b.rgba[i+c]));if(delta>12)++different;
        }
        require(visible>500,"Skeletal model was not visible");require(different<=64,"GPU skinning differs from CPU reference");differences+=different;
        if(time==.25) {
            std::filesystem::create_directories("out/m18");std::ofstream f("out/m18/skeletal-reference.ppm",std::ios::binary);
            f<<"P6\n"<<a.width<<" "<<a.height<<"\n255\n";for(std::size_t i=0;i<a.rgba.size();i+=4)f.write(reinterpret_cast<const char*>(a.rgba.data()+i),3);
        }
        for(auto id:reference)renderer.releaseMesh(id);
    }
    // Shared immutable mesh resources with independent per-instance palettes.
    std::vector<character::Controller> controllers(64);
    RenderScene crowd;crowd.camera={{0,6,16},{0,1,0},Projection::perspective,.9F};
    crowd.graphics=graphicsPreset(Quality::low);crowd.graphics.enabled=true;
    double evaluation{},render{};
    for(unsigned frame=0;frame<12;++frame) {
        const auto start=std::chrono::steady_clock::now();crowd.meshes.clear();
        for(unsigned i=0;i<controllers.size();++i) {
            character::PlaybackRequest request;request.clip=i%2?"walk":"idle";request.offset=i*.03;
            auto pose=controllers[i].update(model,request,frame,frame/60.);
            auto palette=std::make_shared<const std::vector<Matrix>>(character::skinPalette(model,pose));
            for(unsigned p=0;p<model.primitives.size();++p) {
                crowd.meshes.push_back({Primitive::box,{{float(int(i%8)-4)*1.5F,0,float(i/8)*-1.5F},{},{.65F,.65F,.65F}},model.primitives[p].material,i+1,meshes[p]});
                crowd.meshes.back().skin=palette;
            }
        }
        evaluation+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        const auto begin=std::chrono::steady_clock::now();require(renderer.render(crowd,{}),"Character crowd render failed");
        render+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();
    }
    for(auto id:meshes)renderer.releaseMesh(id);
    auto atlasText=read(root/"assets/characters/robot-8.json");std::istringstream stream(atlasText);const auto atlas=readSpriteAtlas(stream);
    const auto bytes=read(root/"assets/characters/robot-8.rgba");
    const auto texture=renderer.uploadSpriteTexture({atlas.width,atlas.height,{bytes.begin(),bytes.end()}});
    const auto &definition=atlas.actors.at("articulated-robot");SpriteAnimator sprites;ObjectState actor;actor.id=1;actor.animation=AnimationState{"walk",.2,true};
    FrameState observed;observed.objects={actor};std::set<unsigned> directions;
    RenderScene world;world.clearColor={.02F,.03F,.04F};world.graphics=graphicsPreset(Quality::low);world.graphics.enabled=true;
    world.graphics.toneMap=ToneMap::none;world.graphics.ambient={.7F,.7F,.7F};
    for(unsigned i=0;i<8;++i) {
        const float angle=float(i)*2*std::numbers::pi_v<float>/8;
        world.camera={{std::sin(angle)*5,1.4F,std::cos(angle)*5},{0,.8F,0},Projection::orthographic,.72F,3};
        observed.number=i;observed.simulationSeconds=i/60.;sprites.advance(observed,world.camera,[&](auto &){return SpriteSelection{&definition,"walk"};});
        auto sprite=sprites.sample(actor,definition,atlas,texture,world.camera,.2,{&definition,"walk"});directions.insert(sprite.direction);world.sprites={sprite};
        require(renderer.render(world,{}),"Baked atlas did not render at a camera direction");
    }
    require(directions.size()==8,"Camera-relative baked sprite direction coverage failed");
    world.camera={{0,1.4F,5},{0,.8F,0},Projection::orthographic,.72F,3};
    auto sprite=sprites.sample(actor,definition,atlas,texture,world.camera,.2,{&definition,"walk"});world.sprites={sprite};
    MeshInstance occluder{Primitive::box,{{0,1,1},{},{3,4,.4F}},{{.3F,.5F,.7F}},{}};world.meshes={occluder};
    RgbaImage hidden,empty;require(renderer.render(world,{},&hidden),"Baked depth capture failed");world.sprites.clear();require(renderer.render(world,{},&empty),"Baked occluder baseline failed");
    require(hidden.rgba==empty.rgba,"Foreground occlusion leaked baked sprite pixels");
    world.meshes={MeshInstance{Primitive::box,{{0,-.12F,0},{},{8,.2F,8}},{{.6F,.6F,.6F}},{}}};world.sprites={sprite};
    world.sprites.front().style.shadow=SpriteShadow::contact;world.sprites.front().style.shadowGround=0;
    world.camera={{2,3,5},{0,.6F,0},Projection::orthographic,.72F,3.5F};RgbaImage shadow,noShadow;
    require(renderer.render(world,{},&shadow),"Baked sprite contact shadow failed");world.sprites.front().style.shadow=SpriteShadow::none;
    require(renderer.render(world,{},&noShadow),"Baked no-shadow reference failed");unsigned shadowPixels{};
    for(std::size_t i=0;i<shadow.rgba.size();i+=4) {int delta{};for(unsigned c=0;c<3;++c)delta+=std::abs(int(shadow.rgba[i+c])-int(noShadow.rgba[i+c]));if(delta>12)++shadowPixels;}
    require(shadowPixels>100,"Baked sprite contact shadow did not affect ground pixels");renderer.releaseSpriteTexture(texture);
    std::cout<<"M18 GPU/CPU skin reference: 4 attack poses, "<<differences<<" differing pixels (>12 summed RGB), 64-pixel limit per pose; 64 actors/320 shared primitive draws: evaluation "<<evaluation/12<<" ms, render "<<render/12<<" ms; 12 snapshots\n";
    std::cout<<"M18 baked GPU: 8 camera-relative direction bins, exact foreground occlusion, "<<shadowPixels<<" contact-shadow ground pixels; original rig/atlas assets only\n";
    const auto timing=renderer.renderTimings();
    std::cout<<"M18 available render timing: opaque "<<timing.opaque.value_or(-1)<<" ms, transparent "<<timing.transparent.value_or(-1)<<" ms, shadow "<<timing.shadow.value_or(-1)<<" ms, post "<<timing.post.value_or(-1)<<" ms; render targets "<<timing.targetBytes<<" bytes; skin palette capacity 4194304 bytes; vertex-only GPU timing unavailable\n";
}
} // namespace mrr
