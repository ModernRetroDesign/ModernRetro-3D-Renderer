// SPDX-License-Identifier: MIT
#include "RendererOutputGpu.hpp"
#include <ModernRetro3dRenderer/OfflineScene.hpp>
#include <ModernRetro3dRenderer/Startup.hpp>
#include <imgui.h>
#include <SDL3/SDL.h>
#include <cmath>
namespace mrr::renderer_tests {
void outputFixture(IRenderer &renderer,SDL_Window &window,const std::filesystem::path &report) {
    const auto require=[](bool v,const char *why){if(!v)throw std::runtime_error(why);};
    require(!std::filesystem::exists(report),"Output fixture report exists");scene_capture::preparePrivateDirectory(report.parent_path());
    const auto caps=renderer.displayOutputCapabilities();
    RenderScene scene;scene.camera.eye={0,0,3};scene.camera.target={0,0,0};scene.pixels.preserveAspect=false;
    scene.fixedPresentationSettings=true;scene.captureSceneOnly=true;
    nlohmann::json cases=nlohmann::json::array();
    const auto render=[&](const IRenderer::Overlay &overlay=IRenderer::Overlay{}) {
        RgbaImage image;bool presented{};for(unsigned n=0;n<3;++n)presented=renderer.render(scene,overlay,&image);
        require(presented&&!image.rgba.empty(),"Output calibration presentation deferred");return image;
    };
    for(float value:{0.F,.5F,1.F,4.F,8.F}) {
        scene.clearColor={value,value,value};const auto image=render();
        if(caps.activeHdr) {
            const auto measured=startup::timeline().report().at("notes").at("HDR readback");
            const auto expected=scRgbValue(value,measured.at("paperWhiteNits"),measured.at("peakNits"));
            require(std::abs(measured.at("minimumLinearScRGB").get<float>()-expected)<.002F&&
                std::abs(measured.at("maximumLinearScRGB").get<float>()-expected)<.002F,"Actual scRGB float target differs from luminance mapping");
            const auto expectedByte=scRgbSdrByte(expected,measured.at("paperWhiteNits"));
            for(std::size_t n=0;n<image.rgba.size();n+=4)
                require(image.rgba[n]==expectedByte&&image.rgba[n+1]==expectedByte&&image.rgba[n+2]==expectedByte&&image.rgba[n+3]==255,"SDR capture differs from explicit scRGB conversion");
            cases.push_back({{"sceneLinear",value},{"expectedScRGB",expected},{"measured",measured},{"SDRByte",expectedByte}});
        } else cases.push_back({{"sceneLinear",value},{"output","SDR fallback; not an HDR test"}});
        scene_capture::writeScreenshot(report.parent_path()/(report.stem().string()+"-gray-"+std::to_string(unsigned(value*10))+".png"),image);
    }
    scene.clearColor={};scene.captureSceneOnly=false;
    const auto ui=render([]{ImGui::GetForegroundDrawList()->AddRectFilled({0,0},{32,32},IM_COL32_WHITE);});
    require(ui.rgba[(std::size_t(16)*ui.width+16)*4]==255,"HDR editor white did not map to SDR white");
    if(caps.activeHdr) {
        const auto measured=startup::timeline().report().at("notes").at("HDR readback");
        require(std::abs(measured.at("maximumLinearScRGB").get<float>()-scRgbValue(1,measured.at("paperWhiteNits"),measured.at("peakNits")))<.002F,"Editor paper white differs from configured scene white");
    }
    scene.captureSceneOnly=true;
    for(unsigned channel=0;channel<3;++channel) {
        scene.clearColor=channel==0?Vec3{1,0,0}:channel==1?Vec3{0,1,0}:Vec3{0,0,1};const auto image=render();
        for(std::size_t n=0;n<image.rgba.size();n+=4)for(unsigned c=0;c<3;++c)
            require(image.rgba[n+c]==(c==channel?255:0),"Display primaries or readback channel order differ");
    }
    scene.captureSceneOnly=true;scene.clearColor={.5F,.25F,.125F};scene.display=displayPreset(CrtPreset::consumer);
    const auto a=render(),b=render();require(a.rgba==b.rgba,"CRT/output combination is not static");
    scene_capture::writeScreenshot(report.parent_path()/(report.stem().string()+"-crt.png"),a);
    nlohmann::json resizes=nlohmann::json::array();scene.display={};
    for(auto [width,height]:{std::pair{800,600},std::pair{997,613},std::pair{640,480}}) {
        require(SDL_SetWindowSize(&window,width,height),"Output resize request failed");SDL_PumpEvents();renderer.resize();
        const auto image=render();require(image.width==unsigned(width)&&image.height==unsigned(height),"Output resize did not recreate the actual target");
        require(renderer.displayOutputCapabilities().activeHdr==caps.activeHdr,"Output mode changed unexpectedly during same-monitor resize");
        if(caps.activeHdr) {
            const auto measured=startup::timeline().report().at("notes").at("HDR readback");
            const float white=measured.at("paperWhiteNits"),peak=measured.at("peakNits");
            const std::array expected{scRgbSdrByte(scRgbValue(.5F,white,peak),white),
                scRgbSdrByte(scRgbValue(.25F,white,peak),white),scRgbSdrByte(scRgbValue(.125F,white,peak),white)};
            for(std::size_t n=0;n<image.rgba.size();n+=4)for(unsigned c=0;c<3;++c)
                require(image.rgba[n+c]==expected[c],"HDR color conversion changed after actual window resize");
        }
        resizes.push_back({{"width",image.width},{"height",image.height},{"activeHDR",caps.activeHdr}});
    }
    startup::timeline().note("display output qualification",{{"activeHDR",caps.activeHdr},{"cases",cases},
        {"resizes",resizes},
        {"UIWhiteVerified",true},{"staticCRT",true},{"validation",renderer.validationEnabled()},
        {"physicalLuminance","unverified; numeric GPU target values only"},{"HDR10Output","not implemented"},{"nativeBackendCalls",0}});
}
} // namespace mrr::renderer_tests
