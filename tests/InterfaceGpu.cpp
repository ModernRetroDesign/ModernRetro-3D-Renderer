// SPDX-License-Identifier: MIT
#include "InterfaceGpu.hpp"
#include "OwnedWindowFocus.hpp"
#include "../src/application/ApplicationUi.hpp"
#include <ModernRetro3dRenderer/SceneCapture.hpp>
#include <ModernRetro3dRenderer/OfflineScene.hpp>
#include <ModernRetro3dRenderer/Startup.hpp>
#include <imgui.h>
#include <nlohmann/json.hpp>
#include <array>
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>
#include <string>
#include <utility>
#include <backends/imgui_impl_sdl3.h>

namespace mrr::renderer_tests {
bool interfaceFixture(IRenderer& renderer,SDL_Window& window,const std::filesystem::path& report,bool readOnly) {
    ui::applicationGameActive(true); // The probe renders owned presentation content; no emulator is running.
    const auto preference=ui::applicationPreferences();
    if(!preference||preference->theme==ui::Theme::standard)throw std::runtime_error("Interface contrast probe requires the actual high-contrast shell");
    const auto p=ui::palette(preference->theme);
    struct Pair {ui::Color background,foreground;std::string role;float minimum;ImVec2 a,b;};
    std::vector<Pair> pairs;
    for(const auto background:{p.background,p.surface,p.selected})
        for(const auto& fg:{std::pair{p.text,"text"},std::pair{p.disabled,"disabled"},std::pair{p.focus,"focus"}})
            pairs.push_back({background,fg.first,fg.second,fg.second==std::string_view("focus")?3.F:4.5F,{},{}});
    RenderScene scene;scene.clearColor={.01F,.01F,.01F};RgbaImage image;
    const auto swatches=[&] {
        auto* draw=ImGui::GetForegroundDrawList();const auto size=ImGui::GetIO().DisplaySize;
        if(size.x<80||size.y<220)throw std::runtime_error("Interface contrast probe viewport too small");
        const auto color=[](ui::Color c){return ImGui::GetColorU32(ImVec4{c.r,c.g,c.b,1});};
        for(unsigned i=0;i<pairs.size();++i) {
            auto& pair=pairs[i];const float x=size.x-48,y=32+float(i)*18;
            pair.a={x+5,y+5};pair.b={x+23,y+5};
            draw->AddRectFilled({x,y},{x+10,y+10},color(pair.background));
            draw->AddRectFilled({x+18,y},{x+28,y+10},color(pair.foreground));
        }
    };
    nlohmann::json inputTrace=nlohmann::json::array();
    const auto routeEvents=[&] {
        SDL_Event event;
        while(SDL_PollEvent(&event)){
            ImGui_ImplSDL3_ProcessEvent(&event);ui::routeApplicationUi(event);
            if(inputTrace.size()<128&&(event.type==SDL_EVENT_WINDOW_FOCUS_GAINED||event.type==SDL_EVENT_WINDOW_FOCUS_LOST||
                ((event.type==SDL_EVENT_KEY_DOWN||event.type==SDL_EVENT_KEY_UP)&&
                 (event.key.scancode==SDL_SCANCODE_TAB||event.key.scancode==SDL_SCANCODE_RETURN))))
                inputTrace.push_back({{"event",event.type},{"windowInputFocus",bool(SDL_GetWindowFlags(&window)&SDL_WINDOW_INPUT_FOCUS)},
                    {"wantKeyboard",ImGui::GetIO().WantCaptureKeyboard},{"wantText",ImGui::GetIO().WantTextInput},
                    {"navigationActive",ImGui::GetIO().NavActive},{"applicationOwnsInput",ui::applicationUiOwnsInput()}});
        }
    };
    const auto initialPresent=[&]{routeEvents();if(!renderer.render(scene,swatches,&image))throw std::runtime_error("Actual interface render deferred");};
    if(!awaitOwnedWindowFocus(window,initialPresent)) {
        startup::timeline().note("M29 input environment",{{"windowInputFocus",false},{"inputTrace",inputTrace},
            {"reason","Ordinary foreground focus request was not granted; no synthetic focus or background input policy used"}});
        startup::timeline().exportNew(report);
        throw std::runtime_error("Owned UI test requires foreground window focus; original environment evidence retained");
    }
    for(unsigned frame=0;frame<4;++frame)initialPresent();
    if(image.width==0||image.height==0||image.rgba.size()!=std::size_t(image.width)*image.height*4)throw std::runtime_error("Actual interface readback absent");
    const auto dimensions=ImGui::GetIO().DisplaySize;
    const auto initialEffectiveScale=ui::applicationUiScale();
    const auto fontPixelSize=ImGui::GetFontSize();
    int windowWidth{},windowHeight{},pixelWidth{},pixelHeight{};
    SDL_GetWindowSize(&window,&windowWidth,&windowHeight);SDL_GetWindowSizeInPixels(&window,&pixelWidth,&pixelHeight);
    const auto sample=[&](ImVec2 at) {
        const auto x=unsigned(at.x*float(image.width)/dimensions.x),y=unsigned(at.y*float(image.height)/dimensions.y);
        if(x>=image.width||y>=image.height)throw std::runtime_error("Interface swatch outside readback");
        const auto offset=(std::size_t(y)*image.width+x)*4;
        return ui::Color{float(image.rgba[offset])/255,float(image.rgba[offset+1])/255,float(image.rgba[offset+2])/255};
    };
    nlohmann::json measurements=nlohmann::json::array(),controls=nlohmann::json::array();bool passed=true;
    for(const auto& pair:pairs) {
        const auto a=sample(pair.a),b=sample(pair.b);const auto measured=ui::contrast(a,b);
        const bool ok=measured>=pair.minimum;passed&=ok;
        measurements.push_back({{"role",pair.role},{"background",{a.r,a.g,a.b}},{"foreground",{b.r,b.g,b.b}},
            {"contrast",measured},{"requiredMinimum",pair.minimum},{"passed",ok}});
    }
    bool primary=false;
    for(const auto& item:ui::applicationControls()) {
        if(item.key=="action.return")primary=item.visible&&item.enabled;
        controls.push_back({{"key",item.key},{"label",item.label},{"value",item.value},{"rectangle",item.rectangle},
            {"focused",item.focused},{"visible",item.visible},{"enabled",item.enabled}});
    }
    passed&=primary;
    scene_capture::writeScreenshot(report.parent_path()/(report.stem().string()+"-interface.png"),image);
    nlohmann::json navigation=nlohmann::json::array();std::string interactionError;
    const auto present=[&] {
        routeEvents();
        if(!renderer.render(scene,{},&image))throw std::runtime_error("Interface input render deferred");
    };
    const auto focus=[] {
        for(const auto& item:ui::applicationControls())if(item.focused)return item.key;
        return std::string{};
    };
    const auto expectFocus=[&](std::string_view expected) {
        const auto current=focus();navigation.push_back({{"expected",expected},{"observed",current}});
        if(current!=expected)throw std::runtime_error("Rendered interface focus differs from expected owned sequence");
    };
    const auto press=[&](SDL_Scancode code,SDL_Keymod mod=SDL_KMOD_NONE) {
        if(!(SDL_GetWindowFlags(&window)&SDL_WINDOW_INPUT_FOCUS))throw std::runtime_error("Owned UI test window lost foreground focus");
        SDL_Event event{};event.type=SDL_EVENT_KEY_DOWN;event.key.windowID=SDL_GetWindowID(&window);
        event.key.scancode=code;event.key.key=SDL_GetKeyFromScancode(code,mod,true);event.key.mod=mod;
        if(!SDL_PushEvent(&event))throw std::runtime_error("Owned UI key event rejected");present();
        event.type=SDL_EVENT_KEY_UP;event.key.mod=SDL_KMOD_NONE;
        if(!SDL_PushEvent(&event))throw std::runtime_error("Owned UI release event rejected");present();present();
    };
    float savedScale=preference->scale;
    if(!readOnly) {
        try {
            expectFocus("action.return");
            for(unsigned n=0;n<16&&focus()!="menu.settings";++n)press(SDL_SCANCODE_TAB);
            expectFocus("menu.settings");
            press(SDL_SCANCODE_RETURN);expectFocus("action.apply");
            press(SDL_SCANCODE_TAB);expectFocus("action.cancel");press(SDL_SCANCODE_TAB);expectFocus("action.reload");
            press(SDL_SCANCODE_TAB);expectFocus("settings.scale");
            if(!ImGui::GetIO().WantTextInput)throw std::runtime_error("Rendered scale field did not enter text input");
            const auto text=preference->scale==1.25F?std::string("1.50"):std::string("1.25");
            SDL_Event input{};input.type=SDL_EVENT_TEXT_INPUT;input.text.windowID=SDL_GetWindowID(&window);input.text.text=text.c_str();
            if(!SDL_PushEvent(&input))throw std::runtime_error("Owned UI text event rejected");present();present();press(SDL_SCANCODE_RETURN);
            press(SDL_SCANCODE_TAB,SDL_KMOD_SHIFT);press(SDL_SCANCODE_TAB,SDL_KMOD_SHIFT);press(SDL_SCANCODE_TAB,SDL_KMOD_SHIFT);
            expectFocus("action.apply");press(SDL_SCANCODE_RETURN);
            const auto restored=ui::applicationPreferences();savedScale=std::stof(text);
            if(!restored||restored->scale!=savedScale||restored->theme!=preference->theme||restored->locale!=preference->locale)
                throw std::runtime_error("Rendered settings apply did not preserve expected values");
            scene_capture::writeScreenshot(report.parent_path()/(report.stem().string()+"-settings.png"),image);
        }catch(const std::exception& e){passed=false;interactionError=e.what();}
    }
    startup::timeline().note("M29 actual interface GPU qualification",{{"theme",unsigned(preference->theme)},
        {"scale",preference->scale},{"locale",preference->locale},{"primaryControlVisible",primary},
        {"effectiveUiScale",initialEffectiveScale},{"savedEffectiveUiScale",ui::applicationUiScale()},
        {"fontPixelSize",fontPixelSize},{"fontCount",ImGui::GetIO().Fonts->Fonts.Size},
        {"fontAtlasSize",{ImGui::GetIO().Fonts->TexWidth,ImGui::GetIO().Fonts->TexHeight}},
        {"windowSize",{windowWidth,windowHeight}},
        {"windowPixelSize",{pixelWidth,pixelHeight}},{"windowDisplayScale",SDL_GetWindowDisplayScale(&window)},
        {"windowPixelDensity",SDL_GetWindowPixelDensity(&window)},
        {"imguiDisplaySize",{dimensions.x,dimensions.y}},
        {"imguiFramebufferScale",{ImGui::GetIO().DisplayFramebufferScale.x,ImGui::GetIO().DisplayFramebufferScale.y}},
        {"paletteMeasurements",measurements},{"controls",controls},{"validation",renderer.validationEnabled()},
        {"navigation",navigation},{"inputTrace",inputTrace},{"interactionError",interactionError},{"readOnlyRestart",readOnly},{"savedScale",savedScale},
        {"passed",passed},{"nativeCalls",0},{"scope","Actual shell plus opaque foreground palette swatches through selected Vulkan output and canonical SDR readback; not universal widget/physical-display contrast or native accessibility."}});
    return passed;
}
}
