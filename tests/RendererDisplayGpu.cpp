// SPDX-License-Identifier: MIT
#include "RendererDisplayGpu.hpp"
#include <ModernRetro3dRenderer/OfflineScene.hpp>
#include <ModernRetro3dRenderer/DisplayJson.hpp>
#include <ModernRetro3dRenderer/Startup.hpp>
#include <SDL3/SDL.h>
#include <imgui.h>
#include <set>
namespace mrr::renderer_tests {
namespace {
void require(bool value,const char *why){if(!value)throw std::runtime_error(why);}
std::string hash(const RgbaImage &v) {return project::sha256({reinterpret_cast<const char*>(v.rgba.data()),v.rgba.size()});}
}
void displayFixture(IRenderer &r,SDL_Window &window,const std::filesystem::path &report) {
    require(!std::filesystem::exists(report),"Display report exists");
    scene_capture::preparePrivateDirectory(report.parent_path());
    RenderScene scene;scene.camera.eye={4,3,6};scene.camera.target={0,0,0};scene.clearColor={.025F,.035F,.05F};
    scene.captureSceneOnly=true;scene.fixedPresentationSettings=true;
    scene.graphics=graphicsPreset(Quality::medium);
    MeshInstance mesh{};mesh.primitive=Primitive::box;mesh.material.color={.8F,.06F,.12F};scene.meshes.push_back(mesh);
    mesh.primitive=Primitive::crystal;mesh.transform.position={1.5F,0,0};mesh.material.color={.1F,.5F,.8F};scene.meshes.push_back(mesh);
    nlohmann::json rows=nlohmann::json::array();
    const auto draw=[&](bool editor=false) {
        RgbaImage image;bool success{};
        for(unsigned n=0;n<4;++n) {
            auto overlay=[&]{
                if(!editor)return;
                ImGui::SetNextWindowPos({20,20});ImGui::SetNextWindowSize({210,110});ImGui::SetNextWindowBgAlpha(1);
                ImGui::Begin("Readable editor fixture",nullptr,ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoResize);
                ImGui::TextUnformatted("CRT leaves this editor readable.");ImGui::End();
            };
            success=r.render(scene,overlay,&image);
        }
        require(success&&!image.rgba.empty(),"Display fixture failed presentation/readback");
        return image;
    };
    const auto record=[&](std::string name,const RgbaImage &image) {
        scene_capture::writeScreenshot(report.parent_path()/(report.stem().string()+"-"+name+".png"),image);
        std::set<std::uint32_t> colors;
        for(std::size_t n=0;n<image.rgba.size();n+=4) {
            colors.insert((std::uint32_t(image.rgba[n])<<16)|(std::uint32_t(image.rgba[n+1])<<8)|image.rgba[n+2]);
            require(image.rgba[n+3]==255,"Display output is not opaque");
        }
        require(colors.size()>=4,"Display fixture is unusable or blank");
        rows.push_back({{"case",name},{"width",image.width},{"height",image.height},{"sha256",hash(image)},{"colors",colors.size()}});
    };
    const auto baseline=draw();record("3d-disabled",baseline);
    scene.meshes[0].visible=false;const auto hidden=draw();require(hidden.rgba!=baseline.rgba,"Mesh visibility did not change presentation");
    scene.meshes[0].visible=true;require(draw().rgba==baseline.rgba,"Restoring mesh visibility changed original geometry");
    scene.display.enabled=true;require(draw().rgba==baseline.rgba,"Enabled neutral CRT changed pixels");
    for(unsigned n=0;n<5;++n) {
        scene.display=displayPreset(CrtPreset(n));const auto a=draw(),b=draw();
        require(a.rgba==b.rgba,"Static CRT output changes between frames");
        require(a.rgba!=baseline.rgba,"CRT preset did not affect actual output");record("3d-preset-"+std::to_string(n),a);
        scene.display.enabled=false;require(draw().rgba==baseline.rgba,"Disabled preset altered original path");
    }
    scene.display={};scene.captureSceneOnly=false;
    const auto editor=draw(true);scene.display=displayPreset(CrtPreset::consumer);
    const auto readable=draw(true);
    for(unsigned y=30;y<105;++y)for(unsigned x=30;x<220;++x) {
        const auto p=(std::size_t(y)*editor.width+x)*4;
        require(std::equal(editor.rgba.begin()+p,editor.rgba.begin()+p+4,readable.rgba.begin()+p),"CRT game/HUD policy altered opaque editor pixels");
    }
    scene.display.policy=CrtPolicy::entirePresentation;
    const auto all=draw(true);require(all.rgba!=readable.rgba,"Entire presentation policy did not treat editor");record("entire-policy",all);
    scene.captureSceneOnly=true;scene.display={};
    RgbaImage pattern{320,240,std::vector<std::uint8_t>(320*240*4,255)};
    for(unsigned y=120;y<240;++y)for(unsigned x=0;x<320;++x) {
        auto p=(std::size_t(y)*320+x)*4;
        pattern.rgba[p]=x<107?255:0;pattern.rgba[p+1]=x>=107&&x<214?255:0;pattern.rgba[p+2]=x>=214?255:0;
    }
    const auto sourceHash=hash(pattern);auto texture=r.uploadSpriteTexture(pattern);
    struct Release{IRenderer &renderer;TextureId texture;~Release(){renderer.releaseSpriteTexture(texture);}} release{r,texture};
    scene.sourceView=SourceView{texture,320,240};scene.pixels.width=320;scene.pixels.height=240;
    for(auto size:{std::pair{960,720},std::pair{853,561},std::pair{1440,600}}) {
        require(SDL_SetWindowSize(&window,size.first,size.second),"Fixture resize rejected");SDL_PumpEvents();r.resize();
        scene.display={};const auto plain=draw();record("2d-disabled-"+std::to_string(size.first),plain);
        scene.display=displayPreset(CrtPreset::arcade);scene.display.reducedFlicker=false;
        const auto filtered=draw();require(filtered.rgba==draw().rgba,"Resized CRT output unstable");
        require(filtered.rgba!=plain.rgba,"CRT did not filter native original surface");record("2d-crt-"+std::to_string(size.first),filtered);
        if(size.first==960) {
            scene.display={};scene.display.enabled=true;scene.display.scanlines=1;scene.display.reducedFlicker=false;
            const auto lines=draw();const auto at=[&](unsigned y){return lines.rgba[(std::size_t(y)*lines.width+lines.width/2)*4];};
            require(at(61)==at(64)&&at(62)==at(65)&&at(63)==at(66),"Logical scanlines do not repeat every three output rows at 3x scale");
            require(at(61)!=at(62)||at(62)!=at(63),"Scanline contrast missing");
        }
        scene.display.enabled=false;require(draw().rgba==plain.rgba,"Resized neutral bypass mismatch");
    }
    require(hash(pattern)==sourceHash,"Display modified immutable source pixels");
    startup::timeline().note("CRT fixture",{{"cases",rows},{"neutralExact",true},{"staticStable",true},{"editorOpaqueRegionExact",true},
        {"originalPixelsUnchanged",true},{"scanlinePeriodAt3x",3},{"validation",r.validationEnabled()},{"nativeBackendCalls",0}});
}
} // namespace mrr::renderer_tests
