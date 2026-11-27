// SPDX-License-Identifier: MIT
#include "PerformanceWorkspace.hpp"
#include "SpriteAssets.hpp"
#include <ModernRetro3dRenderer/ProfileRuntime.hpp>
#include <ModernRetro3dRenderer/Graphics3D.hpp>
#include <ModernRetro3dRenderer/GameAnalysis.hpp>
#include <ModernRetro3dRenderer/DemoPresentation.hpp>
#include "MockEmulator.hpp"
#include "Mock3D.hpp"
#include <SDL3/SDL.h>
#include <imgui.h>
#include <nlohmann/json.hpp>
#include <fstream>
#include <iostream>
#include <thread>
#include <limits>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#include <psapi.h>
#endif
namespace mrr {
namespace {
using Clock=std::chrono::steady_clock;
double ms(Clock::time_point t){return std::chrono::duration<double,std::milli>(Clock::now()-t).count();}
void require(bool b,const char *s){if(!b)throw std::runtime_error(s);}
bool success(const EmulatorResult<> &r){return std::holds_alternative<std::monostate>(r);}
nlohmann::json stats(const std::vector<double> &v,bool milliseconds=true){auto s=sampleStatistics(v,milliseconds?16.667:std::numeric_limits<double>::infinity());nlohmann::json j={{"count",s.count},{"mean",s.mean},{"median",s.median},{"p95",s.p95},{"p99",s.p99},{"max",s.maximum},{"variance",s.variance},{"unit",milliseconds?"milliseconds":"count"}};if(milliseconds)j["samplesOver16_667ms"]=s.longFrames;return j;}
nlohmann::json memory(){
#ifdef _WIN32
 PROCESS_MEMORY_COUNTERS_EX m{};m.cb=sizeof(m);if(GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&m),sizeof(m)))return {{"workingSet",m.WorkingSetSize},{"privateCommit",m.PrivateUsage},{"peakWorkingSet",m.PeakWorkingSetSize}};
#endif
 return nullptr;
}
}
int runPerformanceBenchmark(IRenderer &r,const std::filesystem::path &root,const std::filesystem::path &output,unsigned frames,unsigned objects,unsigned seconds) {
    require(frames>=4&&frames<=100000&&objects>=1&&objects<=512&&seconds<=3600,"Benchmark limits: frames 4..100000, objects 1..512, seconds 0..3600");
    const auto before=r.resourceStatistics();const auto begin=Clock::now();
    nlohmann::json report={{"format","mrr-performance-benchmark"},{"version",1},{"build",MRR_BENCHMARK_CONFIGURATION},{"revision",MRR_BENCHMARK_REVISION},{"device",r.deviceName()},{"validation",r.validationEnabled()},{"cpu",SDL_GetNumLogicalCPUCores()},{"platform",SDL_GetPlatform()},{"objects",objects},{"frames",frames},{"warmup",8},{"memoryBefore",memory()},{"workloads",nlohmann::json::object()}};
    const auto caps=r.graphicsCapabilities();report["hardware"]={{"apiVersion",caps.apiVersion},{"driverVersion",caps.driverVersion},{"timestamps",caps.timestamps},{"rayPipeline",caps.rayPipeline},{"rayEnabled",caps.rayTracingEnabled}};
    auto atlas=loadSpriteAtlas(demoAtlasPath());auto texture=r.uploadSpriteTexture(loadAtlasImage(atlas));
    {
    MockEmulator side;MockDecoder decoder(side);Mock3D arena;
    require(success(side.initialize())&&success(side.loadGame(mockGame))&&success(arena.initialize())&&success(arena.loadGame(mock3DGame)),"Mock benchmark initialization");
    ProfileRuntime profiles(root,r,&atlas,texture);DemoPresentation presentation(atlas,texture);
    const auto asset=root/"assets/characters/robot.glb";std::ifstream f(asset,std::ios::binary);std::string data(std::istreambuf_iterator<char>(f),{});
    const auto rig=character::readSkeletalGltf(data,[](auto){return std::string{};});std::vector<MeshId> meshes;for(auto &p:rig.primitives)meshes.push_back(r.uploadMesh(p.mesh));
    auto baked=profiles.manager().prepare("arena-baked");const auto bakedAsset=baked->assets.at("baked");
    const auto bakedTexture=r.uploadSpriteTexture(bakedAsset->image);const auto &bakedAtlas=*bakedAsset->atlas;
    std::uint64_t authority{};
    auto capture=std::make_shared<Graphics3DFrame>();capture->confidence=GraphicsConfidence::verified;
    capture->texture={512,512,std::vector<std::uint8_t>(512*512*4,255)};capture->textureIdentity="original-white";
    for(unsigned i=0;i<16;++i){GeometryDraw draw;draw.geometry=std::to_string(i);draw.mesh=rig.primitives[0].mesh;draw.model.position={float(i%4)*2,0,float(i/4)*2};draw.texture="original-white";capture->draws.push_back(std::move(draw));}
    GeometryPresentation geometry(r);
    for(const auto &name:{"A-mock2d","B-mock3d","F-immutable-geometry","F-static4096","G-skeletal","G-sprites","H-advanced"}) {
        std::vector<double> update,render,prepare,gpu,shadow,record,draws,descriptors,reuses,wall;std::uint64_t pixelDigest{};
        if(std::string_view(name)=="B-mock3d")require(profiles.activate("arena-skeletal","mock-arena",mock3DGame),"Mock character profile failed");
        std::vector<character::Controller> controllers(objects);SpriteAnimator animator;
        FrameState current=std::string_view(name)=="A-mock2d"?decoder.decode().value():arena.decode().value();FrameState previous=current;RenderScene scene;scene.camera={{0,18,32},{0,0,0},Projection::perspective,.9F};
        scene.graphics=graphicsPreset(std::string_view(name)=="H-advanced"?Quality::high:Quality::low);scene.graphics.enabled=true;
        scene.camera.farPlane=200;
        const auto wallStart=Clock::now();unsigned n{};
        do {
            const auto frameStart=Clock::now();
            if(std::string_view(name)=="A-mock2d"&&n>=1&&n<=4)ImGui::GetIO().AddKeyEvent(ImGuiKey_F12,n==1||n==3);
            SDL_Event event;while(SDL_PollEvent(&event)){if(event.type==SDL_EVENT_QUIT)throw std::runtime_error("Benchmark cancelled");}
            const auto start=Clock::now();scene.meshes.clear();scene.sprites.clear();
            const auto text=std::string_view(name);
            if(text=="A-mock2d") {
                require(success(side.setInput({}))&&success(side.stepFrame(StepMode::running)),"Mock2D step");previous=current;current=decoder.decode().value();
                presentation.advance(current,current.camera.value(),current.camera.value());PresentationSettings settings;settings.mode=PresentationMode::hybrid;
                scene=presentation.compose(previous,current,1,settings,current.camera.value());
            } else if(text=="B-mock3d") {
                require(success(arena.setInput({}))&&success(arena.stepFrame(StepMode::running)),"Mock3D step");previous=current;current=arena.decode().value();
                auto *p=profiles.active();p->advance(current,scene.camera);p->apply(scene,previous,current,1);authority=current.number;
            } else if(text=="F-immutable-geometry") {
                geometry.append(scene,std::shared_ptr<const Graphics3DFrame>(capture));
                scene.camera.eye.x=std::sin(float(n)*.01F)*3;
            } else if(text=="G-skeletal") {
                for(unsigned i=0;i<objects;++i) {
                    character::PlaybackRequest request;request.clip=i%2?"walk":"idle";request.offset=i*.013;
                    auto pose=controllers[i].update(rig,request,n,n/60.);auto palette=std::make_shared<const std::vector<Matrix>>(character::skinPalette(rig,pose));
                    for(unsigned p=0;p<meshes.size();++p){scene.meshes.push_back({Primitive::box,{{float(int(i%32)-16)*.8F,0,float(int(i/32)-8)*1.1F},{},{.6F,.6F,.6F}},rig.primitives[p].material,i+1,meshes[p]});scene.meshes.back().skin=palette;}
                    if(i%8==0){auto local=character::attachmentTransform(rig,pose,{"hand",{},{}},"walk");if(local){scene.meshes.push_back({Primitive::box,{{float(int(i%32)-16)*.8F,0,float(int(i/32)-8)*1.1F},{},{.6F,.6F,.6F}},{{.6F,.2F,.1F}},i+1});scene.meshes.back().local=*local;}}
                }
            } else if(text=="G-sprites") {
                const auto &def=bakedAtlas.actors.begin()->second;FrameState frame;frame.number=n;frame.simulationSeconds=n/60.;
                for(unsigned i=0;i<objects*4;++i){ObjectState o;o.id=i+1;o.animation=AnimationState{"walk",n/60.+i*.013,true};o.transform.position={float(int(i%64)-32)*.6F,0,float(int(i/64)-16)*.8F};frame.objects.push_back(o);}
                animator.advance(frame,scene.camera,[&](auto &){return SpriteSelection{&def,"walk"};});
                for(auto &o:frame.objects){auto sprite=animator.sample(o,def,bakedAtlas,bakedTexture,scene.camera,n/60.,{&def,"walk"});sprite.position=o.transform.position;scene.sprites.push_back(sprite);}
            } else {
                const unsigned count=text=="F-static4096"?objects*8:objects;
                for(unsigned i=0;i<count;++i)scene.meshes.push_back({Primitive::box,{{float(int(i%64)-32)*.7F,float(i%3)*.15F,float(int(i/64)-16)*.7F},{},{.4F,.4F,.4F}},{{.3F,.6F,.7F}}});
                if(text=="H-advanced"){scene.lights={Light{},Light{LightType::point,{2,4,2}}};scene.lights[0].shadow=true;scene.graphics.requestRayTracing=true;}
            }
            const auto updateMs=ms(start);const auto rendering=Clock::now();RgbaImage image;
            require(r.render(scene,{},n==8?&image:nullptr),"Benchmark render deferred");const auto renderMs=ms(rendering);
            const auto t=r.renderTimings();
            const auto keep=[&](auto &v,double value){if(v.size()<8192)v.push_back(value);else v[(n-8)%8192]=value;};
            if(n>=8){keep(wall,ms(frameStart));keep(update,updateMs);keep(render,renderMs);keep(prepare,t.preparation);keep(record,t.recording);keep(draws,t.submittedDraws);keep(descriptors,t.materialDescriptors);keep(reuses,t.materialReuses);if(t.frame)keep(gpu,*t.frame);if(t.shadow)keep(shadow,*t.shadow);}
            if(n==8){pixelDigest=analysis::contentDigest(std::as_bytes(std::span(image.rgba)));report["resolution"]={image.width,image.height};
                RgbaImage reference;r.instanceBatching(false);require(r.render(scene,{},&reference),"Unbatched reference deferred");r.instanceBatching(true);require(image.rgba==reference.rgba,"Instanced pixels differ from unbatched reference");}
            ++n;
        }while(n<frames+8||(seconds&&name==std::string_view("B-mock3d")&&ms(wallStart)<seconds*1000.));
        auto &w=report["workloads"][name];w={{"update",stats(update)},{"frameWall",stats(wall)},{"renderCall",stats(render)},{"prepare",stats(prepare)},{"record",stats(record)},{"GPU",stats(gpu)},{"shadow",stats(shadow)},{"submittedDraws",stats(draws,false)},{"pixelDigest",pixelDigest},{"frames",n},{"statisticsWindowCapacity",8192},{"durationSeconds",ms(wallStart)/1000.},{"memory",memory()}};
        w["materialDescriptors"]=stats(descriptors,false);w["materialReuses"]=stats(reuses,false);
        std::cout<<name<<" update "<<w["update"]["median"]<<" render "<<w["renderCall"]["median"]<<" GPU "<<w["GPU"]["median"]<<" ms\n";
    }
    report["lastMockAuthorityFrame"]=authority;
    for(unsigned mode=0;mode<4;++mode){
        RenderScene scene;scene.camera={{0,4,8},{0,0,0},Projection::perspective,.9F};scene.graphics=graphicsPreset(Quality::low);scene.graphics.enabled=true;scene.preserveMeshOrder=mode==3;scene.lights={Light{}};scene.lights[0].shadow=true;
        for(unsigned i=0;i<16;++i){Material material{{float(i%3)/3+.1F,float(i%5)/5+.1F,.5F}};material.roughness=.1F+i*.05F;
            if(mode==1){material.alpha=Material::Alpha::mask;material.opacity=i%2?.8F:.3F;material.alphaCutoff=.5F;}
            if(mode==2){material.alpha=Material::Alpha::blend;material.opacity=.4F;}
            scene.meshes.push_back({Primitive::box,{{float(int(i%4)-2)*.5F,.2F,float(int(i/4)-2)*.5F},{},{.7F,.7F,.7F}},material});}
        RgbaImage a,b;r.instanceBatching(true);require(r.render(scene,{},&a),"Instancing correctness render failed");const auto merged=r.renderTimings().submittedDraws;r.instanceBatching(false);require(r.render(scene,{},&b),"Unbatched correctness render failed");const auto separate=r.renderTimings().submittedDraws;r.instanceBatching(true);
        if(mode==0)require(merged<separate,"Consecutive compatible draws did not instance");if(mode==3)require(merged==separate,"Source-order draws were instanced");
        require(a.rgba==b.rgba,"Batching changed per-instance material, alpha, shadow or source order");
    }
    {
        RenderScene scene;scene.camera={{0,3,8},{0,1,0},Projection::perspective,.9F};scene.graphics=graphicsPreset(Quality::low);scene.graphics.enabled=true;
        for(unsigned i=0;i<12;++i){auto pose=character::sample(rig,rig.clips[6],i*.025,false);character::constrainRoot(rig,pose);auto skin=std::make_shared<const std::vector<Matrix>>(character::skinPalette(rig,pose));
            scene.meshes.push_back({Primitive::box,{{float(int(i%4)-2),0,float(int(i/4)-1)},{},{.7F,.7F,.7F}},rig.primitives[0].material,i+1,meshes[0]});scene.meshes.back().skin=skin;}
        RgbaImage a,b;r.instanceBatching(true);require(r.render(scene,{},&a),"Instanced skin reference failed");const auto merged=r.renderTimings().submittedDraws;r.instanceBatching(false);require(r.render(scene,{},&b),"Separate skin reference failed");const auto separate=r.renderTimings().submittedDraws;r.instanceBatching(true);
        require(merged<separate&&a.rgba==b.rgba,"Independent instanced palettes differ from separate draws");
    }
    report["instancingPixelReferencesPassed"]=12;
    report["performanceWorkspaceWarmup"]=true;
    std::vector<double> activation;
    for(unsigned i=0;i<12;++i){const auto start=Clock::now();require(profiles.activate(i%2?"arena-retarget":"arena-skeletal","mock-arena",mock3DGame),"Activation benchmark failed");activation.push_back(ms(start));}
    report["synchronousProfileActivation"]=stats(activation);
    std::vector<double> requests,preparation,commits;unsigned loadingFrames{};
    for(unsigned i=0;i<6;++i){
        const auto start=Clock::now();profiles.requestActivation(i%2?"arena-baked":"arena-retarget","mock-arena",std::string(mock3DGame));requests.push_back(ms(start));
        const auto deadline=Clock::now()+std::chrono::seconds(10);bool applied{};
        while(profiles.preparing()&&Clock::now()<deadline){
            require(success(arena.stepFrame(StepMode::running)),"Gameplay did not continue during preparation");auto state=arena.decode().value();
            applied|=profiles.pollActivation("mock-arena",mock3DGame);RenderScene scene;scene.camera={{0,6,16},{0,1,0},Projection::perspective,.9F};profiles.active()->advance(state,scene.camera);profiles.active()->apply(scene,state,state,1);
            require(r.render(scene,{}),"Loading fallback failed to render");++loadingFrames;
        }
        require(applied&&!profiles.preparing(),"Asynchronous preparation did not activate");preparation.push_back(profiles.preparationMilliseconds());commits.push_back(profiles.commitMilliseconds());
    }
    report["asyncProfileActivation"]={{"request",stats(requests)},{"CPU-worker",stats(preparation)},{"GPU-owner-commit",stats(commits)},{"gameplayFramesWhilePreparing",loadingFrames}};
    report["geometryCache"]={{"hashedBytes",geometry.statistics().hashedBytes},{"immutableHits",geometry.statistics().immutableHits}};
    r.releaseSpriteTexture(bakedTexture);for(auto id:meshes)r.releaseMesh(id);side.shutdown();arena.shutdown();
    }
    r.releaseSpriteTexture(texture);const auto after=r.resourceStatistics();
    require(after.meshes==before.meshes&&after.textures==before.textures,"Benchmark resource counts did not return to baseline");
    report["resources"]={{"beforeMeshes",before.meshes},{"afterMeshes",after.meshes},{"beforeTextures",before.textures},{"afterTextures",after.textures},{"meshUploads",after.meshUploads-before.meshUploads},{"textureUploads",after.textureUploads-before.textureUploads}};
    report["durationSeconds"]=ms(begin)/1000.;report["memoryAfter"]=memory();
    if(!output.parent_path().empty())std::filesystem::create_directories(output.parent_path());std::ofstream out(output);require(bool(out<<report.dump(2)<<'\n'),"Benchmark report write failed");return 0;
}
}
