// SPDX-License-Identifier: MIT
#define SDL_MAIN_HANDLED
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>
#include "../src/application/ApplicationUi.hpp"
#include "../src/project/ProjectIo.hpp"
#include <ModernRetro3dRenderer/Localization.hpp>
#include <SDL3/SDL_main.h>
#include <backends/imgui_impl_sdl3.h>
#include <imgui.h>
#include <chrono>
#include <algorithm>
#include <filesystem>
using namespace mrr::ui;
namespace {
// Controlled ImGui navigation/layout model, not Vulkan pixels, OS focus, native
// gameplay or physical-controller qualification. Actual desktop checks are separate.
struct UiFixture {
    SDL_Window* window{};
    std::unique_ptr<Shell> shell;
    std::filesystem::path root;
    UiFixture(Preferences p={},bool completed=true) {
        SDL_SetMainReady();REQUIRE(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMEPAD));
        window=SDL_CreateWindow("MRR owned UI navigation fixture",1100,760,SDL_WINDOW_HIDDEN);REQUIRE(window);
        IMGUI_CHECKVERSION();ImGui::CreateContext();REQUIRE(ImGui_ImplSDL3_InitForOther(window));
        root=std::filesystem::temp_directory_path()/("mrr-ui-navigation-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        REQUIRE(std::filesystem::create_directory(root));
        p.setupComplete=completed;
        PreferenceStore prefs(root/"preferences");static_cast<void>(prefs.load());prefs.save(p);
        shell=std::make_unique<Shell>(*window,true,root/"preferences");
        // Owned keyboard-only model. This selects no physical gamepad; it does
        // not disable devices or change production routing/identity policy.
        ImGui_ImplSDL3_SetGamepadMode(ImGui_ImplSDL3_GamepadMode_Manual,nullptr,0);
        unsigned char* pixels{};int width{},height{};ImGui::GetIO().Fonts->GetTexDataAsRGBA32(&pixels,&width,&height);
        REQUIRE(pixels);REQUIRE(width>0);REQUIRE(height>0);
        frame();frame();frame();
    }
    ~UiFixture() {
        shell.reset();ImGui_ImplSDL3_Shutdown();ImGui::DestroyContext();
        if(window)SDL_DestroyWindow(window);SDL_Quit();
        // Keep small owned preference fixtures, including failures, for review.
    }
    void frame() {
        SDL_Event event;while(SDL_PollEvent(&event)){ImGui_ImplSDL3_ProcessEvent(&event);shell->event(event);}
        ImGui_ImplSDL3_NewFrame();auto& io=ImGui::GetIO();
        io.DisplaySize={1100,760};io.DeltaTime=1.F/60;io.AddFocusEvent(true);
        shell->frame();ImGui::NewFrame();shell->draw();ImGui::Render();
        REQUIRE(shell->completeControlObservation());
    }
    bool press(SDL_Scancode code,SDL_Keymod mod=SDL_KMOD_NONE) {
        SDL_Event event{};event.type=SDL_EVENT_KEY_DOWN;event.key.windowID=SDL_GetWindowID(window);
        event.key.scancode=code;event.key.key=SDL_GetKeyFromScancode(code,mod,true);event.key.mod=mod;
        ImGui_ImplSDL3_ProcessEvent(&event);const bool consumed=shell->event(event);frame();
        event.type=SDL_EVENT_KEY_UP;event.key.mod=SDL_KMOD_NONE;
        ImGui_ImplSDL3_ProcessEvent(&event);shell->event(event);frame();frame();
        return consumed;
    }
    void text(const std::string& value) {
        REQUIRE(ImGui::GetIO().WantTextInput);
        SDL_Event event{};event.type=SDL_EVENT_TEXT_INPUT;event.text.windowID=SDL_GetWindowID(window);event.text.text=value.c_str();
        ImGui_ImplSDL3_ProcessEvent(&event);shell->event(event);frame();frame();
    }
    std::string focus()const {
        for(const auto& item:shell->controls())if(item.focused)return item.key;
        return {};
    }
    const ControlObservation* find(std::string_view key)const {
        for(const auto& item:shell->controls())if(item.key==key)return &item;
        return nullptr;
    }
    void settings() {
        REQUIRE(focus()=="action.return");press(SDL_SCANCODE_TAB);REQUIRE(focus()=="menu.settings");
        press(SDL_SCANCODE_RETURN);REQUIRE(focus()=="action.apply");
    }
};
TEST_CASE("Escape returns to primary navigation without reaching the host quit shortcut") {
    UiFixture ui;
    REQUIRE(ui.focus()=="action.return");
    CHECK(ui.press(SDL_SCANCODE_ESCAPE));
    CHECK_FALSE(ui.shell->blocksGame());
    REQUIRE(ui.find("action.return")==nullptr);
    // This next Escape used to fall through to the Mock/native host exit
    // handlers once the application panel had closed.
    CHECK(ui.press(SDL_SCANCODE_ESCAPE));
    REQUIRE(ui.find("action.return")!=nullptr);
    CHECK(ui.focus()=="action.return");
    ui.settings();
    CHECK(ui.press(SDL_SCANCODE_ESCAPE));
    CHECK(ui.focus()=="action.return");
    CHECK(ui.press(SDL_SCANCODE_ESCAPE));
    REQUIRE(ui.find("action.return")==nullptr);
    SDL_Event repeat{};repeat.type=SDL_EVENT_KEY_DOWN;repeat.key.scancode=SDL_SCANCODE_ESCAPE;repeat.key.repeat=true;
    CHECK(ui.shell->event(repeat));
    ui.frame();
    CHECK(ui.find("action.return")==nullptr);
    // A window-close request still reaches the existing owner's dirty-work
    // protection. Escape is not a replacement for that explicit close action.
    SDL_Event close{};close.type=SDL_EVENT_WINDOW_CLOSE_REQUESTED;
    CHECK_FALSE(ui.shell->event(close));
}
struct OwnedGamepad {
    SDL_JoystickID id{};SDL_Gamepad* pad{};SDL_Joystick* joystick{};
    std::optional<std::string> backgroundHint;
    OwnedGamepad() {
        // This is a hidden owned layout model, so SDL must explicitly permit
        // virtual input without foreground focus. Production focus policy is unchanged.
        if(const auto* old=SDL_GetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS))backgroundHint=old;
        REQUIRE(SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1"));
        SDL_VirtualJoystickDesc d{};SDL_INIT_INTERFACE(&d);d.type=SDL_JOYSTICK_TYPE_GAMEPAD;
        d.naxes=SDL_GAMEPAD_AXIS_COUNT;d.nbuttons=SDL_GAMEPAD_BUTTON_COUNT;
        d.axis_mask=(1U<<SDL_GAMEPAD_AXIS_COUNT)-1;d.button_mask=(1U<<SDL_GAMEPAD_BUTTON_COUNT)-1;
        d.vendor_id=0x1209;d.product_id=0x2929;d.name="MRR owned UI gamepad fixture";
        id=SDL_AttachVirtualJoystick(&d);REQUIRE(id);pad=SDL_OpenGamepad(id);REQUIRE(pad);
        joystick=SDL_GetGamepadJoystick(pad);REQUIRE(joystick);
        REQUIRE(SDL_SetJoystickVirtualAxis(joystick,SDL_GAMEPAD_AXIS_LEFT_TRIGGER,-32768));
        REQUIRE(SDL_SetJoystickVirtualAxis(joystick,SDL_GAMEPAD_AXIS_RIGHT_TRIGGER,-32768));SDL_UpdateJoysticks();
        SDL_Gamepad* pads[]{pad};ImGui_ImplSDL3_SetGamepadMode(ImGui_ImplSDL3_GamepadMode_Manual,pads,1);
    }
    ~OwnedGamepad(){ImGui_ImplSDL3_SetGamepadMode(ImGui_ImplSDL3_GamepadMode_Manual,nullptr,0);if(pad)SDL_CloseGamepad(pad);if(id)SDL_DetachVirtualJoystick(id);if(backgroundHint)SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,backgroundHint->c_str());else SDL_ResetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS);}
    void held(UiFixture& ui,SDL_GamepadButton key,bool down){REQUIRE(SDL_SetJoystickVirtualButton(joystick,int(key),down));SDL_UpdateJoysticks();ui.frame();ui.frame();}
    void press(UiFixture& ui,SDL_GamepadButton key){
        held(ui,key,true);
        // Pinned SDL_gamepad.c holds Guide release events for at least 250 ms.
        // Respect that real event boundary rather than clearing the ownership latch.
        if(key==SDL_GAMEPAD_BUTTON_GUIDE)SDL_Delay(260);
        held(ui,key,false);ui.frame();
    }
};
}
TEST_CASE("Owned virtual gamepad navigates UI and returning to game waits for release") {
    Preferences p;p.gamepadMenu=true;UiFixture ui(p);OwnedGamepad pad;ui.frame();ui.frame();
    REQUIRE(ui.focus()=="action.return");
    pad.held(ui,SDL_GAMEPAD_BUTTON_SOUTH,true);CHECK(ui.shell->blocksGame());
    pad.held(ui,SDL_GAMEPAD_BUTTON_SOUTH,false);ui.frame();CHECK_FALSE(ui.shell->blocksGame());
    SDL_Event captured{};captured.type=SDL_EVENT_GAMEPAD_BUTTON_DOWN;captured.gbutton.which=pad.id;captured.gbutton.button=SDL_GAMEPAD_BUTTON_GUIDE;
    CHECK_FALSE(ui.shell->event(captured,true));CHECK_FALSE(ui.shell->blocksGame());
    captured.type=SDL_EVENT_GAMEPAD_BUTTON_UP;ui.shell->event(captured,true);
    pad.press(ui,SDL_GAMEPAD_BUTTON_GUIDE);CHECK(ui.shell->blocksGame());REQUIRE(ui.focus()=="action.return");
    pad.press(ui,SDL_GAMEPAD_BUTTON_DPAD_RIGHT);REQUIRE(ui.focus()=="menu.settings");
    pad.press(ui,SDL_GAMEPAD_BUTTON_SOUTH);REQUIRE(ui.focus()=="action.apply");
    pad.press(ui,SDL_GAMEPAD_BUTTON_EAST);REQUIRE(ui.focus()=="action.return");
    ui.shell->mappingCapture(true);ui.frame();
    CHECK((ImGui::GetIO().ConfigFlags&ImGuiConfigFlags_NavEnableGamepad)==0);
    pad.held(ui,SDL_GAMEPAD_BUTTON_SOUTH,true);REQUIRE(ui.focus()=="action.return");
    ui.shell->mappingCapture(false);ui.frame();CHECK(ui.shell->blocksGame());
    CHECK((ImGui::GetIO().ConfigFlags&ImGuiConfigFlags_NavEnableGamepad)==0);
    pad.held(ui,SDL_GAMEPAD_BUTTON_SOUTH,false);ui.frame();REQUIRE(ui.focus()=="action.return");
    for(int button=0;button<SDL_GAMEPAD_BUTTON_COUNT;++button)CHECK_FALSE(SDL_GetGamepadButton(pad.pad,SDL_GamepadButton(button)));
    for(int axis=0;axis<SDL_GAMEPAD_AXIS_COUNT;++axis)CHECK(std::abs(int(SDL_GetGamepadAxis(pad.pad,SDL_GamepadAxis(axis))))<=6500);
    CHECK((ImGui::GetIO().ConfigFlags&ImGuiConfigFlags_NavEnableGamepad)!=0);
}
TEST_CASE("UI releases disconnected held buttons and waits for a reconnected held axis") {
    Preferences p;p.gamepadMenu=true;UiFixture ui(p);
    auto pad=std::make_unique<OwnedGamepad>();ui.frame();ui.frame();
    const auto removed=pad->id;
    // ImGui activates the focused Return button on the South press. Do not
    // press Guide after that: it would reopen Home instead of testing return.
    pad->held(ui,SDL_GAMEPAD_BUTTON_SOUTH,true);
    REQUIRE(ui.find("action.return")==nullptr);
    REQUIRE(ui.shell->blocksGame()); // Return must still await the held South button.
    pad.reset();ui.frame();ui.frame();
    CHECK(SDL_GetGamepadFromID(removed)==nullptr);
    CHECK_FALSE(ui.shell->blocksGame()); // Removed devices cannot leave a permanent latch.
    pad=std::make_unique<OwnedGamepad>();ui.frame();ui.frame();
    REQUIRE(pad->id!=removed);
    REQUIRE(SDL_SetJoystickVirtualAxis(pad->joystick,SDL_GAMEPAD_AXIS_LEFTX,24000));
    SDL_UpdateJoysticks();ui.frame();ui.frame();
    CHECK_FALSE(ui.shell->blocksGame());
    pad->press(ui,SDL_GAMEPAD_BUTTON_GUIDE);REQUIRE(ui.find("action.return")!=nullptr);
    pad->press(ui,SDL_GAMEPAD_BUTTON_GUIDE);REQUIRE(ui.find("action.return")==nullptr);
    CHECK(ui.shell->blocksGame()); // The current device's held axis still owns the release boundary.
    REQUIRE(SDL_SetJoystickVirtualAxis(pad->joystick,SDL_GAMEPAD_AXIS_LEFTX,0));
    SDL_UpdateJoysticks();ui.frame();ui.frame();
    CHECK_FALSE(ui.shell->blocksGame());
    pad->press(ui,SDL_GAMEPAD_BUTTON_GUIDE);
    CHECK(ui.focus()=="action.return");
}
TEST_CASE("Onboarding preserves drafts on cancel and records only explicit progress or completion") {
    Preferences original;original.scale=1.5F;original.libraryDirectory="C:/Synthetic/Original";
    UiFixture ui(original,false);INFO(ui.root.string());
    REQUIRE(ui.focus()=="action.cancel");
    ui.press(SDL_SCANCODE_TAB);REQUIRE(ui.focus()=="action.next");ui.press(SDL_SCANCODE_RETURN);
    PreferenceStore stored(ui.root/"preferences");auto progress=stored.load();
    CHECK(progress.setupStep==1);CHECK_FALSE(progress.setupComplete);CHECK(progress.scale==original.scale);
    CHECK(progress.libraryDirectory==original.libraryDirectory);
    ui.press(SDL_SCANCODE_TAB);REQUIRE(ui.focus()=="action.back");ui.press(SDL_SCANCODE_RETURN);
    CHECK(stored.load().setupStep==0);
    ui.press(SDL_SCANCODE_TAB);REQUIRE(ui.focus()=="action.next");ui.press(SDL_SCANCODE_RETURN);
    CHECK(stored.load().setupStep==1);
    // Cancel keeps the pre-existing settings; reopening resumes recorded progress.
    ui.press(SDL_SCANCODE_RETURN);REQUIRE(ui.focus()=="action.return");
    ui.press(SDL_SCANCODE_TAB);ui.press(SDL_SCANCODE_TAB);REQUIRE(ui.focus()=="setup.title");
    ui.press(SDL_SCANCODE_RETURN);REQUIRE(ui.focus()=="action.cancel");
    for(unsigned step=1;step<=9;++step) {
        ui.press(SDL_SCANCODE_TAB);REQUIRE(ui.focus()=="action.back");ui.press(SDL_SCANCODE_TAB);
        REQUIRE(ui.focus()==(step==9?"action.finish":"action.next"));ui.press(SDL_SCANCODE_RETURN);
    }
    CHECK(stored.load().setupComplete);CHECK(stored.load().setupStep==9);
    CHECK(stored.load().libraryDirectory==original.libraryDirectory);
}
TEST_CASE("Diagnostic UI exports only an explicitly reviewed preview through keyboard controls") {
    UiFixture ui;INFO(ui.root.string());mrr::diagnostics::Summary summary;summary.buildSha256=std::string(64,'d');summary.applicationVersion="0.14.0";
    ui.shell->diagnosticSummary(summary);
    ui.press(SDL_SCANCODE_TAB);ui.press(SDL_SCANCODE_TAB);ui.press(SDL_SCANCODE_TAB);
    REQUIRE(ui.focus()=="diagnostics.title");ui.press(SDL_SCANCODE_RETURN);REQUIRE(ui.focus()=="action.cancel");
    ui.press(SDL_SCANCODE_TAB);REQUIRE(ui.focus()=="diagnostics.preview");ui.press(SDL_SCANCODE_RETURN);
    ui.press(SDL_SCANCODE_TAB);REQUIRE(ui.focus()=="diagnostics.consent");ui.press(SDL_SCANCODE_SPACE);
    ui.press(SDL_SCANCODE_TAB);REQUIRE(ui.focus()=="diagnostics.destination");
    const auto destination=ui.root/"reviewed-report.json";ui.text(destination.generic_string());
    ui.press(SDL_SCANCODE_TAB);REQUIRE(ui.focus()=="diagnostics.export");ui.press(SDL_SCANCODE_RETURN);
    REQUIRE(std::filesystem::is_regular_file(destination));
    const auto bytes=mrr::project::readFile(destination,16384);
    CHECK_NOTHROW(mrr::diagnostics::validatePreview({bytes,mrr::project::sha256(bytes)}));
    const auto* exportButton=ui.find("diagnostics.export");REQUIRE(exportButton);CHECK_FALSE(exportButton->enabled);
}
TEST_CASE("A settings reload failure records a typed error and preserves the invalid owned file") {
    UiFixture ui;INFO(ui.root.string());ui.settings();
    mrr::diagnostics::Summary info;info.buildSha256=std::string(64,'a');info.applicationVersion="0.14.0";
    ui.shell->diagnosticSummary(info);
    CHECK(ui.shell->diagnosticSnapshot().error==mrr::diagnostics::Error::none);
    const std::string invalid="{\"format\":\"mrr-ui-preferences\",\"version\":999}";
    mrr::project::atomicJson(ui.root/"preferences","ui.json",nlohmann::json::parse(invalid));
    const auto before=mrr::project::fileSha256(ui.root/"preferences/ui.json",16384);
    ui.press(SDL_SCANCODE_TAB);ui.press(SDL_SCANCODE_TAB);REQUIRE(ui.focus()=="action.reload");ui.press(SDL_SCANCODE_RETURN);
    CHECK(ui.shell->diagnosticSnapshot().error==mrr::diagnostics::Error::settingsUnavailable);
    CHECK(mrr::project::fileSha256(ui.root/"preferences/ui.json",16384)==before);
    // Refreshing independent renderer metadata must not erase a known UI error.
    ui.shell->diagnosticSummary(info);
    CHECK(ui.shell->diagnosticSnapshot().error==mrr::diagnostics::Error::settingsUnavailable);
    const auto report=mrr::diagnostics::preview(ui.shell->diagnosticSnapshot());
    CHECK(nlohmann::json::parse(report.document)["summary"]["error"]=="settings-unavailable");
}
TEST_CASE("Application menu preserves existing performance and game Start shortcuts") {
    Preferences p;SDL_Event e{};e.type=SDL_EVENT_KEY_DOWN;e.key.scancode=SDL_SCANCODE_F12;
    CHECK_FALSE(applicationMenuShortcut(e,p));e.key.mod=SDL_KMOD_CTRL;CHECK_FALSE(applicationMenuShortcut(e,p));
    e.key.scancode=SDL_SCANCODE_F1;CHECK(applicationMenuShortcut(e,p));
    e.key.mod=0;CHECK_FALSE(applicationMenuShortcut(e,p));
    e.key.mod=SDL_KMOD_CTRL|SDL_KMOD_ALT;CHECK_FALSE(applicationMenuShortcut(e,p));
    e.key.mod=SDL_KMOD_CTRL;e.key.repeat=true;CHECK_FALSE(applicationMenuShortcut(e,p));
    e={};e.type=SDL_EVENT_GAMEPAD_BUTTON_DOWN;e.gbutton.button=SDL_GAMEPAD_BUTTON_START;
    CHECK_FALSE(applicationMenuShortcut(e,p));p.gamepadMenu=true;CHECK_FALSE(applicationMenuShortcut(e,p));
    e.gbutton.button=SDL_GAMEPAD_BUTTON_GUIDE;CHECK(applicationMenuShortcut(e,p));
    p.gamepadMenu=false;CHECK_FALSE(applicationMenuShortcut(e,p));
    p.gamepadMenu=true;e.type=SDL_EVENT_GAMEPAD_BUTTON_UP;CHECK_FALSE(applicationMenuShortcut(e,p));
}
TEST_CASE("One menu shortcut returns from an authoring workspace without releasing input to gameplay") {
    UiFixture ui;ui.shell->actions({Action::library});ui.frame();
    for(const auto* key:{"menu.settings","setup.title","diagnostics.title","menu.library"}) {
        ui.press(SDL_SCANCODE_TAB);REQUIRE(ui.focus()==key);
    }
    ui.press(SDL_SCANCODE_RETURN);REQUIRE(ui.shell->takeAction()==Action::library);
    CHECK(ui.shell->blocksGame());CHECK(ui.find("action.return")==nullptr);
    ui.press(SDL_SCANCODE_F1,SDL_KMOD_CTRL);
    CHECK(ui.shell->blocksGame());CHECK(ui.focus()=="action.return");
}
TEST_CASE("Local recording is an actual queued primary action with gameplay input withheld") {
    UiFixture ui;ui.shell->actions({Action::recording});ui.frame();
    for(const auto* key:{"menu.settings","setup.title","diagnostics.title","menu.recording"}) {
        ui.press(SDL_SCANCODE_TAB);REQUIRE(ui.focus()==key);
    }
    ui.press(SDL_SCANCODE_RETURN);CHECK(ui.shell->takeAction()==Action::recording);
    CHECK(ui.shell->blocksGame());CHECK(ui.find("action.return")==nullptr);
    ui.press(SDL_SCANCODE_F1,SDL_KMOD_CTRL);CHECK(ui.focus()=="action.return");
}
TEST_CASE("Typed runtime errors survive renderer metadata refresh without collecting exception text") {
    UiFixture ui;mrr::diagnostics::Summary info;info.buildSha256=std::string(64,'a');info.applicationVersion="0.14.0";
    info.stage=mrr::diagnostics::Stage::interfaceReady;ui.shell->diagnosticSummary(info);
    applicationDiagnosticEvent(mrr::diagnostics::Stage::recording,mrr::diagnostics::Error::recordingFailed);
    info.gpuVendor=123;ui.shell->diagnosticSummary(info);
    const auto observed=ui.shell->diagnosticSnapshot();
    CHECK(observed.stage==mrr::diagnostics::Stage::recording);
    CHECK(observed.error==mrr::diagnostics::Error::recordingFailed);CHECK(observed.gpuVendor==123);
    const auto preview=mrr::diagnostics::preview(observed);CHECK_NOTHROW(mrr::diagnostics::validatePreview(preview));
    CHECK(preview.document.find("recording-failed")!=std::string::npos);
    // A later successful activity does not erase the last known runtime error.
    applicationDiagnosticEvent(mrr::diagnostics::Stage::interfaceReady);
    CHECK(ui.shell->diagnosticSnapshot().error==mrr::diagnostics::Error::recordingFailed);
}
TEST_CASE("Primary ImGui fields participate in tab order and keyboard changes persist") {
    UiFixture ui;INFO("Owned preference fixture retained at "<<ui.root.string());ui.settings();
    for(const auto* key:{"action.cancel","action.reload","settings.scale","settings.theme",
        "settings.targets","settings.motion","settings.gamepad_menu","settings.language","privacy.local"}) {
        ui.press(SDL_SCANCODE_TAB);REQUIRE(ui.focus()==key);
        const auto* item=ui.find(key);REQUIRE(item);CHECK(item->visible);CHECK(item->enabled);
    }
    // Escape returns to the home view and restores its first control.
    ui.press(SDL_SCANCODE_ESCAPE);CHECK(ui.focus()=="action.return");ui.settings();
    ui.press(SDL_SCANCODE_TAB);ui.press(SDL_SCANCODE_TAB);ui.press(SDL_SCANCODE_TAB);
    REQUIRE(ui.focus()=="settings.scale");
    // Pinned ImGui enters a slider's text editor when reached by Tab. Cancel
    // that editor, then use its documented Space/arrow tweak interaction.
    REQUIRE(ImGui::GetIO().WantTextInput);
    ui.press(SDL_SCANCODE_ESCAPE);
    ui.press(SDL_SCANCODE_SPACE);
    ui.press(SDL_SCANCODE_RIGHT);
    ui.press(SDL_SCANCODE_SPACE);
    const auto* scale=ui.find("settings.scale");REQUIRE(scale);CHECK(std::stof(scale->value)>1);
    // Return to Apply without a mouse and persist the changed value.
    ui.press(SDL_SCANCODE_TAB,SDL_KMOD_SHIFT);ui.press(SDL_SCANCODE_TAB,SDL_KMOD_SHIFT);ui.press(SDL_SCANCODE_TAB,SDL_KMOD_SHIFT);
    REQUIRE(ui.focus()=="action.apply");ui.press(SDL_SCANCODE_RETURN);
    PreferenceStore restored(ui.root/"preferences");CHECK(restored.load().scale>1);
}
TEST_CASE("Common scale preferences preserve visible confirmation controls and reuse one font atlas") {
    for(const float scale:{1.F,1.25F,1.5F,2.F})for(auto theme:{Theme::standard,Theme::highContrastDark,Theme::highContrastLight}) {
        Preferences p;p.scale=scale;p.theme=theme;p.largeTargets=true;p.reducedMotion=true;p.locale="es";
        UiFixture ui(p);INFO("Requested scale="<<scale<<", effective="<<ui.shell->scale()<<", fixture="<<ui.root.string());
        const auto width=ImGui::GetIO().Fonts->TexWidth,height=ImGui::GetIO().Fonts->TexHeight;
        ui.settings();
        std::string confirmationBounds;
        for(const auto* key:{"action.apply","action.cancel","action.reload"})if(const auto* item=ui.find(key)) {
            confirmationBounds+=std::string(key)+":";
            for(float n:item->rectangle)confirmationBounds+=std::to_string(n)+",";
            confirmationBounds+=" ";
        }
        INFO(confirmationBounds);
        for(const auto* key:{"action.apply","action.cancel","action.reload"}) {
            const auto* item=ui.find(key);REQUIRE(item);CHECK(item->visible);
            CHECK(item->rectangle[0]>=0);CHECK(item->rectangle[1]>=0);
            CHECK(item->rectangle[2]<=1100);CHECK(item->rectangle[3]<=760);
        }
        ui.frame();CHECK(ImGui::GetIO().Fonts->TexWidth==width);CHECK(ImGui::GetIO().Fonts->TexHeight==height);
        CHECK(ImGui::GetIO().Fonts->Fonts.Size==1);CHECK_FALSE(ImGui::GetIO().ConfigInputTextCursorBlink);
    }
}
TEST_CASE("Bundled primary catalogs have actual atlas glyphs without fallback substitution") {
    UiFixture ui;auto catalogs=bundledLocalization();
    for(const auto* locale:{"en","es"}) {
        catalogs.language(locale);
        for(const auto& [key,value]:catalogs.current().strings) {
            INFO(locale<<":"<<key);
            for(std::size_t i=0;i<value.size();++i) {
                unsigned cp=static_cast<unsigned char>(value[i]);
                if(cp>=128) {
                    REQUIRE((cp&0xE0)==0xC0);REQUIRE(i+1<value.size());
                    const auto next=static_cast<unsigned char>(value[++i]);REQUIRE((next&0xC0)==0x80);
                    cp=((cp&31)<<6)|(next&63);
                }
                REQUIRE(cp<=255);CHECK(ImGui::GetIO().Fonts->Fonts[0]->FindGlyphNoFallback(ImWchar(cp))!=nullptr);
            }
        }
    }
}
