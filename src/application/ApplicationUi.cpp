// SPDX-License-Identifier: MIT
#include "ApplicationUi.hpp"
#include <ModernRetro3dRenderer/Localization.hpp>
#include <backends/imgui_impl_sdl3.h>
#include <imgui.h>
#include <algorithm>
#include <array>
#include <bitset>
#include <cmath>
#include <set>
#include <stdexcept>
#include <vector>
#include <utility>
#include <sstream>
#include <cstdio>
#include <exception>
#include <atomic>
#include <cctype>
#include <mutex>
#include <SDL3/SDL_process.h>

namespace mrr::ui {
namespace {
Shell* active{};
struct FileInbox {
    std::mutex mutex;
    std::optional<RecentFile> selected;
    std::string error;
    std::atomic_bool pending{},complete{},failed{};
};
struct FileContext {std::shared_ptr<FileInbox> inbox;FileKind kind;};
void SDLCALL selectedFile(void* data,const char* const* files,int) {
    std::unique_ptr<FileContext> context(static_cast<FileContext*>(data));
    const auto inbox=context->inbox;
    try {
        if(!files){std::lock_guard lock(inbox->mutex);inbox->error=std::string(SDL_GetError()).substr(0,512);inbox->failed=true;}
        else if(files[0]) {
            std::size_t size{};while(files[0][size]&&size<=2048)++size;
            if(size>2048)throw std::runtime_error("Selected path exceeds bound");
            const std::string text(files[0],size);
            RecentFile chosen;chosen.kind=context->kind;chosen.path=std::filesystem::path(std::u8string(text.begin(),text.end()));
            validateLocalReference(chosen.path);
            std::lock_guard lock(inbox->mutex);inbox->selected=std::move(chosen);
        }
    }catch(...){inbox->failed=true;} // Never throw across the native callback ABI.
    inbox->pending=false;inbox->complete=true;
}
}
struct Shell::State {
    SDL_Window& window;
    bool enabled{},visible=true,focus=true,focusFirstItem{};
    enum class Page {home,tools,settings,help,setup,diagnostics};Page page=Page::home;
    InputOwnership ownership;
    Preferences prefs,draft;
    std::unique_ptr<PreferenceStore> store;
    Localization language=bundledLocalization();
    float scale=1,applied=-1;
    Theme appliedTheme=Theme::standard;
    bool appliedTargets{};
    std::string message;
    std::string pendingWorkspaceFocus;
    std::set<Action> available;
    std::optional<Action> requested;
    std::shared_ptr<FileInbox> fileInbox=std::make_shared<FileInbox>();
    std::optional<RecentFile> selected;
    std::unique_ptr<RecentStore> recentStore;
    std::vector<RecentFile> recent;
    std::vector<std::filesystem::path> dropped;
    bool dropping{},gameActive{};
    FileKind dialogKind=FileKind::game;
    std::vector<SDL_JoystickID> gamepads;
    std::bitset<SDL_SCANCODE_COUNT> heldKeys;
    std::map<SDL_JoystickID,std::bitset<SDL_GAMEPAD_BUTTON_COUNT>> heldButtons;
    std::vector<ControlObservation> controls;
    bool controlsComplete=true;
    bool mapping{},mappingRelease{};
    std::array<char,2049> libraryPath{},projectPath{};
    std::unique_ptr<diagnostics::Session> diagnosticSession;
    diagnostics::Summary diagnosticInfo;
    std::optional<diagnostics::Stage> diagnosticStage;
    std::optional<diagnostics::Preview> diagnosticPreview;
    diagnostics::Outcome previousSession=diagnostics::Outcome::unavailable;
    bool diagnosticReady{},diagnosticConsent{},abnormalNotice{},settingsReady{};
    std::array<char,2049> exportPath{};
    void diagnosticsPreference() {
        if(!prefs.localDiagnostics){if(diagnosticSession)diagnosticSession->finish();diagnosticSession.reset();return;}
        if(diagnosticSession||!store||!settingsReady)return;
        try {
            diagnosticSession=std::make_unique<diagnostics::Session>(store->root()/"diagnostics");
            previousSession=diagnosticSession->previous();abnormalNotice=previousSession==diagnostics::Outcome::unclean;
            if(!diagnosticSession->capacityAvailable())message=language.text("diagnostics.capacity");
        }catch(const std::exception&){diagnosticInfo.error=diagnostics::Error::journalUnavailable;message=language.text("diagnostics.unavailable");}
    }
    explicit State(SDL_Window& w,bool on):window(w),enabled(on){controls.reserve(64);}
    std::string label(std::string_view key){return language.text(key)+"###"+std::string(key);}
    std::string wrappedLabel(std::string_view key,float width) {
        const auto text=language.text(key);std::istringstream words(text);std::string word,line,result;
        while(words>>word) {
            const auto next=line.empty()?word:line+" "+word;
            if(!line.empty()&&ImGui::CalcTextSize(next.c_str()).x>width){result+=line+"\n";line=word;}
            else line=next;
        }
        return result+line+"###"+std::string(key);
    }
    void besideIfFits(std::string_view next) {
        const float right=ImGui::GetCursorScreenPos().x+ImGui::GetContentRegionAvail().x;
        const auto& style=ImGui::GetStyle();
        const float required=ImGui::CalcTextSize(language.text(next).c_str()).x+style.FramePadding.x*2;
        if(ImGui::GetItemRectMax().x+style.ItemSpacing.x+required<=right)ImGui::SameLine();
    }
    void devices() {
        int count=0;SDL_JoystickID* ids=SDL_GetGamepads(&count);
        gamepads.clear();if(ids){gamepads.assign(ids,ids+count);SDL_free(ids);}
    }
    bool neutral()const {
        if(heldKeys.any())return false;
        for(const auto& [id,buttons]:heldButtons){static_cast<void>(id);if(buttons.any())return false;}
        int count=0;const auto* keys=SDL_GetKeyboardState(&count);
        for(int i=0;keys&&i<count;++i)if(keys[i])return false;
        for(const auto id:gamepads)if(auto* pad=SDL_GetGamepadFromID(id)) {
            for(int i=0;i<SDL_GAMEPAD_BUTTON_COUNT;++i)if(SDL_GetGamepadButton(pad,SDL_GamepadButton(i)))return false;
            for(int i=0;i<SDL_GAMEPAD_AXIS_COUNT;++i) {
                const int value=SDL_GetGamepadAxis(pad,SDL_GamepadAxis(i));
                if(i<4?std::abs(value)>6500:value>6500)return false;
            }
        }
        return true;
    }
    void open(Page next) {
        page=next;visible=true;focus=true;ownership.open();draft=prefs;language.language(prefs.locale);
        std::snprintf(libraryPath.data(),libraryPath.size(),"%s",draft.libraryDirectory.c_str());
        std::snprintf(projectPath.data(),projectPath.size(),"%s",draft.projectDirectory.c_str());
    }
    void resume() {if(!gameActive){open(Page::home);return;}visible=false;ownership.resume();focus=false;focusFirstItem=false;ImGui::SetWindowFocus(nullptr);}
    void track(std::string_view key,ControlRole role,std::string value={},bool controlEnabled=true) {
        if(controls.size()>=64){controlsComplete=false;return;}
        const auto a=ImGui::GetItemRectMin(),b=ImGui::GetItemRectMax();
        controls.push_back({std::string(key),language.text(key),std::move(value),role,{a.x,a.y,b.x,b.y},
            ImGui::IsItemFocused(),ImGui::IsItemVisible(),controlEnabled,ImGui::IsItemActive()});
    }
    bool button(std::string_view key,bool controlEnabled=true,float width=0,float height=0) {
        if(focusFirstItem){ImGui::SetKeyboardFocusHere();focusFirstItem=false;}
        const auto caption=wrappedLabel(key,std::max(1.F,(width>0?width:ImGui::GetContentRegionAvail().x)-ImGui::GetStyle().FramePadding.x*2));
        const bool pressed=ImGui::Button(caption.c_str(),{width,height});track(key,ControlRole::button,{},controlEnabled);return pressed;
    }
    void checkbox(std::string_view key,bool& value) {
        const auto caption=wrappedLabel(key,std::max(1.F,ImGui::GetContentRegionAvail().x-ImGui::GetFrameHeight()-ImGui::GetStyle().ItemInnerSpacing.x));
        ImGui::Checkbox(caption.c_str(),&value);track(key,ControlRole::checkbox,value?"true":"false");
    }
    void captureRequested() {
        requested=Action::capture;open(Page::home);
        // The native host opens a separate editor process. Keep a navigable
        // parent behind it; an in-process viewer can transfer focus explicitly.
    }
    void action(std::string_view key,Action action,float width=0,float height=0) {
        const bool can=available.contains(action);ImGui::BeginDisabled(!can);
        if(button(key,can,width,height)) {
            if(action==Action::capture)captureRequested();
            else {requested=action;visible=false;focus=false;ImGui::SetWindowFocus(nullptr);}
        }
        ImGui::EndDisabled();
    }
    void settings() {
        const auto& style=ImGui::GetStyle();const auto available=ImGui::GetContentRegionAvail().x;
        const float firstPair=ImGui::CalcTextSize(language.text("action.apply").c_str()).x+
            ImGui::CalcTextSize(language.text("action.cancel").c_str()).x+style.FramePadding.x*4+style.ItemSpacing.x;
        // When long translated labels do not fit side by side naturally, wrap
        // Apply within half the row so Cancel need not consume a third row.
        const float applyWidth=firstPair>available?std::max(1.F,(available-style.ItemSpacing.x)*.5F):0;
        if(button("action.apply",true,applyWidth)) {
            try {if(!store)throw std::runtime_error("Settings directory unavailable");store->save(draft);prefs=draft;diagnosticsPreference();message=language.text("settings.saved");}
            catch(const std::exception&){diagnosticInfo.error=diagnostics::Error::settingsUnavailable;message=language.text("settings.failed");}
        }
        if(applyWidth>0)ImGui::SameLine();else besideIfFits("action.cancel");
        if(button("action.cancel"))open(Page::home);
        besideIfFits("action.reload");if(button("action.reload")) {
            try {prefs=store->load();settingsReady=true;draft=prefs;language.language(prefs.locale);message.clear();diagnosticsPreference();}
            catch(const std::exception&){diagnosticInfo.error=diagnostics::Error::settingsUnavailable;message=language.text("settings.invalid");}
        }
        if(!message.empty())ImGui::TextWrapped("%s",message.c_str());
        ImGui::Separator();
        ImGui::TextWrapped("%s",language.text("settings.scale").c_str());ImGui::SetNextItemWidth(-1);
        ImGui::SliderFloat("###settings.scale",&draft.scale,.75F,3.F,"%.2fx");
        track("settings.scale",ControlRole::slider,std::to_string(draft.scale));
        const auto currentTheme=unsigned(draft.theme);
        const std::array keys{"settings.theme.default","settings.theme.dark","settings.theme.light"};
        ImGui::TextWrapped("%s",language.text("settings.theme").c_str());ImGui::SetNextItemWidth(-1);
        const bool themes=ImGui::BeginCombo("###settings.theme",language.text(keys.at(currentTheme)).c_str());
        track("settings.theme",ControlRole::choice,language.text(keys.at(currentTheme)));
        if(themes) {
            for(unsigned n=0;n<keys.size();++n)if(ImGui::Selectable(label(keys[n]).c_str(),n==currentTheme))draft.theme=Theme(n);
            ImGui::EndCombo();
        }
        checkbox("settings.targets",draft.largeTargets);
        checkbox("settings.motion",draft.reducedMotion);
        checkbox("settings.gamepad_menu",draft.gamepadMenu);
        ImGui::TextWrapped("%s",language.text("settings.motion.scope").c_str());
        ImGui::TextWrapped("%s",language.text("settings.language").c_str());ImGui::SetNextItemWidth(-1);
        const bool locales=ImGui::BeginCombo("###settings.language",language.text(draft.locale=="en"?"language.en":"language.es").c_str());
        track("settings.language",ControlRole::choice,draft.locale);
        if(locales) {
            for(const auto* locale:{"en","es"})if(ImGui::Selectable(label(locale==std::string_view("en")?"language.en":"language.es").c_str(),draft.locale==locale)) {
                draft.locale=locale;language.language(locale);
            }
            ImGui::EndCombo();
        }
        ImGui::TextWrapped("%s",language.text("language.review").c_str());
        checkbox("privacy.local",draft.localDiagnostics);
        ImGui::TextWrapped("%s",language.text("help.screenreader").c_str());
    }
    void setup() {
        const std::array stages{"setup.welcome","setup.graphics","setup.display","setup.audio","setup.input",
            "setup.library","setup.projects","setup.privacy","setup.presentation","setup.summary"};
        ImGui::TextWrapped("%s",language.text("setup.progress",{{"current",std::to_string(draft.setupStep+1)},{"total","10"}}).c_str());
        if(button("action.cancel")){message=language.text("setup.cancelled");open(Page::home);return;}
        besideIfFits("action.back");ImGui::BeginDisabled(draft.setupStep==0);
        if(button("action.back",draft.setupStep>0)) {
            try {
                if(!store)throw std::runtime_error("Settings unavailable");
                auto progress=prefs;progress.setupStep=draft.setupStep-1;store->save(progress);prefs=progress;
                --draft.setupStep;focus=true;
            }catch(const std::exception&){diagnosticInfo.error=diagnostics::Error::settingsUnavailable;message=language.text("settings.failed");}
        }ImGui::EndDisabled();
        const auto advance=[&] {
            try {
                if(!store)throw std::runtime_error("Settings unavailable");
                if(draft.setupStep==9) {
                    draft.libraryDirectory=libraryPath.data();draft.projectDirectory=projectPath.data();
                    draft.setupComplete=true;store->save(draft);prefs=draft;diagnosticsPreference();open(Page::home);message=language.text("settings.saved");
                } else {
                    // Only progress is committed here. Other draft settings and
                    // paths are applied solely by the explicit final action.
                    auto progress=prefs;progress.setupStep=draft.setupStep+1;store->save(progress);prefs=progress;
                    ++draft.setupStep;focus=true;
                }
            }catch(const std::exception&){diagnosticInfo.error=diagnostics::Error::settingsUnavailable;message=language.text("settings.failed");}
        };
        besideIfFits(draft.setupStep==9?"action.finish":"action.next");
        if(button(draft.setupStep==9?"action.finish":"action.next"))advance();
        if(draft.setupStep>0&&draft.setupStep<9){besideIfFits("action.skip");if(button("action.skip"))advance();}
        ImGui::Separator();
        ImGui::TextWrapped("%s",language.text(stages.at(draft.setupStep)).c_str());
        if(!message.empty())ImGui::TextWrapped("%s",message.c_str());
        switch(draft.setupStep) {
        case 1:ImGui::TextWrapped("%s",language.text("setup.graphics.scope").c_str());break;
        case 2:ImGui::TextWrapped("%s",language.text("setup.display.scope").c_str());break;
        case 3:ImGui::TextWrapped("%s",language.text("setup.audio.scope").c_str());break;
        case 4:ImGui::TextWrapped("%s",language.text("help.isolation").c_str());action("menu.controllers",Action::controllers);break;
        case 5:case 6:{
            const bool library=draft.setupStep==5;const auto key=library?"path.library":"path.projects";
            ImGui::TextWrapped("%s",language.text(key).c_str());ImGui::SetNextItemWidth(-1);
            auto& path=library?libraryPath:projectPath;
            ImGui::InputText((std::string("###")+key).c_str(),path.data(),path.size());track(key,ControlRole::text);
            ImGui::TextWrapped("%s",language.text("setup.paths.scope").c_str());break;
        }
        case 7:checkbox("privacy.local",draft.localDiagnostics);ImGui::TextWrapped("%s",language.text("privacy.offline").c_str());break;
        case 8:ImGui::TextWrapped("%s",language.text("setup.presentation.scope").c_str());break;
        case 9:
            ImGui::TextWrapped("%s",language.text("setup.summary.scope").c_str());
            ImGui::TextWrapped("%s: %s",language.text("path.library").c_str(),libraryPath.data());
            ImGui::TextWrapped("%s: %s",language.text("path.projects").c_str(),projectPath.data());break;
        default:break;
        }
    }
    void diagnosticsPage() {
        if(button("action.cancel")){diagnosticPreview.reset();diagnosticConsent=false;open(Page::home);return;}
        besideIfFits("diagnostics.preview");ImGui::BeginDisabled(!diagnosticReady);
        if(button("diagnostics.preview",diagnosticReady)) {
            try{diagnosticPreview=diagnostics::preview(diagnosticInfo,previousSession);diagnosticConsent=false;message.clear();}
            catch(const std::exception&){diagnosticInfo.error=diagnostics::Error::publicationFailed;message=language.text("diagnostics.failed");}
        }ImGui::EndDisabled();
        ImGui::TextWrapped("%s",language.text("diagnostics.excluded").c_str());
        ImGui::TextWrapped("%s",language.text("diagnostics.retention").c_str());
        if(!message.empty())ImGui::TextWrapped("%s",message.c_str());
        if(!diagnosticPreview)return;
        checkbox("diagnostics.consent",diagnosticConsent);
        ImGui::TextWrapped("%s",language.text("diagnostics.destination").c_str());ImGui::SetNextItemWidth(-1);
        ImGui::InputText("###diagnostics.destination",exportPath.data(),exportPath.size());track("diagnostics.destination",ControlRole::text);
        ImGui::BeginDisabled(!diagnosticConsent||!exportPath[0]);
        if(button("diagnostics.export",diagnosticConsent&&exportPath[0])) {
            try {
                std::u8string utf8;for(const unsigned char byte:std::string_view(exportPath.data()))utf8.push_back(char8_t(byte));
                diagnostics::exportReviewed(*diagnosticPreview,diagnosticPreview->sha256,std::filesystem::path(utf8));
                diagnosticConsent=false;message=language.text("diagnostics.exported");
            }catch(const std::exception&){diagnosticInfo.error=diagnostics::Error::publicationFailed;message=language.text("diagnostics.failed");}
        }ImGui::EndDisabled();
        ImGui::BeginChild("Exact diagnostic preview",{0,ImGui::GetTextLineHeight()*8},ImGuiChildFlags_NavFlattened,ImGuiWindowFlags_HorizontalScrollbar);
        ImGui::TextUnformatted(diagnosticPreview->document.c_str());ImGui::EndChild();
    }
};
Shell::Shell(SDL_Window& window,bool enabled,std::filesystem::path preferenceRoot):state_(std::make_unique<State>(window,enabled)) {
    auto& s=*state_;if(!enabled)return;
    if(active)throw std::runtime_error("Only one active application UI context is supported");
    try {
        if(preferenceRoot.empty()) {
            std::unique_ptr<char,decltype(&SDL_free)> root(SDL_GetPrefPath("ModernRetro3dRenderer","ModernRetro3dRenderer"),SDL_free);
            if(!root)throw std::runtime_error("Private preference directory unavailable");
            std::u8string utf8;
            for(const unsigned char byte:std::string_view(root.get()))utf8.push_back(static_cast<char8_t>(byte));
            preferenceRoot=std::filesystem::path(utf8)/"interface";
        }
        s.store=std::make_unique<PreferenceStore>(preferenceRoot);s.prefs=s.store->load();s.settingsReady=true;
    } catch(const std::exception&) {s.diagnosticInfo.error=diagnostics::Error::settingsUnavailable;s.message=s.language.text("settings.invalid");}
    s.draft=s.prefs;s.language.language(s.prefs.locale);s.ownership.open();s.devices();
    // Setup remains optional and reopenable. A new user can open a file first.
    try {if(s.store){s.recentStore=std::make_unique<RecentStore>(s.store->root());s.recent=s.recentStore->load();}}
    catch(const std::exception&){s.message=s.language.text("recent.unavailable");}
    s.diagnosticsPreference();
    auto& io=ImGui::GetIO();
    // One bounded Latin-1 atlas covers common high-DPI settings without font
    // rebuilds. The extreme scale bound may upscale it; no proprietary font.
    ImFontConfig font;font.SizePixels=104;io.Fonts->Clear();io.Fonts->AddFontDefault(&font);
    ImGui_ImplSDL3_SetGamepadMode(ImGui_ImplSDL3_GamepadMode_AutoAll);
    active=this;
}
Shell::~Shell(){
    if(std::uncaught_exceptions()==0&&state_->diagnosticSession) {
        try{state_->diagnosticSession->finish();}catch(const std::exception&){/* Keep unconfirmed exit evidence. */}
    }
    if(active==this)active=nullptr;
}
void Shell::frame() {
    auto& s=*state_;if(!s.enabled)return;
    if(s.fileInbox->complete.exchange(false)) {
        std::lock_guard lock(s.fileInbox->mutex);
        if(s.fileInbox->failed.exchange(false)) {
            s.message=s.language.text("file.failed");
            if(!s.fileInbox->error.empty())s.message+=" ("+std::exchange(s.fileInbox->error,{})+")";
        }
        if(s.fileInbox->selected)s.selected=std::exchange(s.fileInbox->selected,{});
        else if(s.dialogKind==FileKind::firmware){s.visible=false;s.focus=false;s.pendingWorkspaceFocus="Launch preflight";}
        else s.open(State::Page::home); // Native dialog cancellation changes no game/project.
    }
    s.ownership.neutral(s.neutral());
    if(!s.mapping&&s.neutral())s.mappingRelease=false;
    const auto& preference=s.visible&&(s.page==State::Page::settings||s.page==State::Page::setup)?s.draft:s.prefs;
    s.scale=effectiveScale(preference.scale,SDL_GetWindowDisplayScale(&s.window));
    auto& io=ImGui::GetIO();io.FontGlobalScale=s.scale/8;
    io.ConfigNavCursorVisibleAlways=true;
    io.ConfigInputTextCursorBlink=!preference.reducedMotion;
    const bool navigation=!(s.mapping||s.mappingRelease)&&(s.ownership.blocksGame()||io.WantCaptureKeyboard||io.WantTextInput);
    if(navigation)io.ConfigFlags|=ImGuiConfigFlags_NavEnableKeyboard|ImGuiConfigFlags_NavEnableGamepad;
    else io.ConfigFlags&=~(ImGuiConfigFlags_NavEnableKeyboard|ImGuiConfigFlags_NavEnableGamepad);
    if(s.applied==s.scale&&s.appliedTheme==preference.theme&&s.appliedTargets==preference.largeTargets)return;
    ImGui::GetStyle()=ImGuiStyle();ImGui::StyleColorsDark();auto& style=ImGui::GetStyle();
    if(preference.theme!=Theme::standard) {
        const auto p=palette(preference.theme);const auto color=[](Color c){return ImVec4{c.r,c.g,c.b,1};};
        for(auto& value:style.Colors)value=color(p.surface);
        for(const auto i:{ImGuiCol_WindowBg,ImGuiCol_ChildBg,ImGuiCol_PopupBg,ImGuiCol_TitleBg,ImGuiCol_TitleBgActive})style.Colors[i]=color(p.background);
        for(const auto i:{ImGuiCol_FrameBg,ImGuiCol_Button,ImGuiCol_Header,ImGuiCol_Tab,ImGuiCol_MenuBarBg})style.Colors[i]=color(p.surface);
        for(const auto i:{ImGuiCol_FrameBgHovered,ImGuiCol_FrameBgActive,ImGuiCol_ButtonHovered,ImGuiCol_ButtonActive,ImGuiCol_HeaderHovered,ImGuiCol_HeaderActive})style.Colors[i]=color(p.selected);
        style.Colors[ImGuiCol_Text]=color(p.text);style.Colors[ImGuiCol_TextDisabled]=color(p.disabled);
        style.Colors[ImGuiCol_Border]=color(p.disabled);style.Colors[ImGuiCol_NavCursor]=color(p.focus);
        style.Colors[ImGuiCol_CheckMark]=color(p.text);style.Colors[ImGuiCol_SliderGrab]=color(p.disabled);
        style.Colors[ImGuiCol_SliderGrabActive]=color(p.text);style.DisabledAlpha=1;
        style.Colors[ImGuiCol_TextSelectedBg]=color(p.selected);
        for(const auto i:{ImGuiCol_TabHovered,ImGuiCol_TabSelected,ImGuiCol_TabDimmedSelected})style.Colors[i]=color(p.selected);
        for(const auto i:{ImGuiCol_Separator,ImGuiCol_ScrollbarGrab,ImGuiCol_ResizeGrip})style.Colors[i]=color(p.disabled);
        for(const auto i:{ImGuiCol_SeparatorHovered,ImGuiCol_SeparatorActive,ImGuiCol_ResizeGripHovered,ImGuiCol_ResizeGripActive})style.Colors[i]=color(p.focus);
        style.Colors[ImGuiCol_TitleBgCollapsed]=color(p.background);
        style.Colors[ImGuiCol_ModalWindowDimBg]={0,0,0,.65F};
        style.FrameBorderSize=1;style.WindowBorderSize=2;
    }
    if(preference.largeTargets){style.FramePadding={8,8};style.ItemSpacing={10,10};}
    style.ScaleAllSizes(s.scale);style.MouseCursorScale=s.scale;
    s.applied=s.scale;s.appliedTheme=preference.theme;s.appliedTargets=preference.largeTargets;
}
void Shell::draw() {
    auto& s=*state_;if(!s.enabled)return;
    s.controls.clear();s.controlsComplete=true;
    const auto padding=ImGui::GetStyle().FramePadding;
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,ImVec2{std::min(padding.x,8.F),std::min(padding.y,8.F)});
    if(ImGui::BeginMainMenuBar()) {
        if(ImGui::BeginMenu(s.label("menu.file").c_str())) {
            if(ImGui::MenuItem(s.label("open.game").c_str(),"Ctrl+O",false,s.available.contains(Action::openGame)))s.requested=Action::openGame;
            if(ImGui::MenuItem(s.label("open.project").c_str(),nullptr,false,s.available.contains(Action::openProject)))s.requested=Action::openProject;
            ImGui::EndMenu();
        }
        if(ImGui::BeginMenu(s.label("section.play").c_str())) {
            for(auto [key,action]:{std::pair{"open.game",Action::openGame},{"menu.graphics",Action::graphics},{"menu.projects",Action::projects},{"menu.controllers",Action::controllers}})
                if(ImGui::MenuItem(s.label(key).c_str(),nullptr,false,s.available.contains(action)))s.requested=action;
            ImGui::EndMenu();
        }
        if(ImGui::BeginMenu(s.label("section.remaster").c_str())) {
            for(auto [key,action]:{std::pair{"open.project",Action::openProject},{"menu.projects",Action::projects},{"menu.profiles",Action::profiles},{"menu.reconstruction",Action::reconstruction},{"menu.audio",Action::audio},{"menu.cinematics",Action::cinematics},{"menu.environment",Action::environment},{"menu.art",Action::art}})
                if(ImGui::MenuItem(s.label(key).c_str(),nullptr,false,s.available.contains(action)))s.requested=action;
            ImGui::EndMenu();
        }
        if(ImGui::MenuItem(s.label("section.scene").c_str(),nullptr,false,s.available.contains(Action::capture)))s.captureRequested();
        if(ImGui::MenuItem(s.label("menu.tools").c_str()))s.open(State::Page::tools);
        for(auto [key,page]:{std::pair{"menu.home",State::Page::home},{"menu.settings",State::Page::settings},{"menu.help",State::Page::help}}) {
            const bool selected=ImGui::MenuItem(s.label(key).c_str());
            s.track(key,ControlRole::menuItem);
            if(selected)s.open(page);
        }
        ImGui::EndMainMenuBar();
    }
    ImGui::PopStyleVar();
    if(!s.pendingWorkspaceFocus.empty())ImGui::SetWindowFocus(std::exchange(s.pendingWorkspaceFocus,{}).c_str());
    if(!s.visible)return;
    if(s.focus){s.focus=false;s.focusFirstItem=true;ImGui::SetNextWindowFocus();}
    const auto* viewport=ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->GetWorkCenter(),ImGuiCond_Appearing,{.5F,.5F});
    ImGui::SetNextWindowSize({std::min(viewport->WorkSize.x*.94F,780*s.scale),std::min(viewport->WorkSize.y*.94F,620*s.scale)},ImGuiCond_Appearing);
    ImGui::SetNextWindowSizeConstraints({std::min(320.F,viewport->WorkSize.x),std::min(240.F,viewport->WorkSize.y)},viewport->WorkSize);
    const auto windowPadding=ImGui::GetStyle().WindowPadding;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,ImVec2{std::min(windowPadding.x,24.F),std::min(windowPadding.y,20.F)});
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,ImVec2{std::min(padding.x,8.F),std::min(padding.y,8.F)});
    const bool visible=ImGui::Begin(s.label("app.title").c_str(),nullptr,ImGuiWindowFlags_NoCollapse);
    ImGui::PopStyleVar(2);
    if(visible) {
        // A single page scrolls controls and content together. A nested
        // fill-remaining child can otherwise collapse beneath a large toolbar.
        ImGui::BeginChild("Application page",{0,0},ImGuiChildFlags_NavFlattened,ImGuiWindowFlags_AlwaysVerticalScrollbar);
        if(s.page==State::Page::settings)s.settings();
        else if(s.page==State::Page::setup)s.setup();
        else if(s.page==State::Page::diagnostics)s.diagnosticsPage();
        else {
            if(s.page==State::Page::home) {
                if(s.gameActive&&s.button("action.return"))s.resume();
                const float primaryWidth=ImGui::GetContentRegionAvail().x;
                const float primaryHeight=std::max(ImGui::GetFrameHeight(),44.F*s.scale);
                s.action("open.game",Action::openGame,primaryWidth,primaryHeight);
                s.action("open.project",Action::openProject,primaryWidth,primaryHeight);
                s.action("section.scene",Action::capture,primaryWidth,primaryHeight);
                if(s.button("menu.settings"))s.open(State::Page::settings);
                if(s.button("menu.tools"))s.open(State::Page::tools);
                ImGui::TextWrapped("%s",s.language.text("open.hint").c_str());
                if(!s.message.empty())ImGui::TextWrapped("%s",s.message.c_str());
                if(s.abnormalNotice) {
                    ImGui::TextWrapped("%s",s.language.text("diagnostics.abnormal").c_str());
                    if(s.button("diagnostics.title"))s.open(State::Page::diagnostics);
                    if(s.button("diagnostics.dismiss"))s.abnormalNotice=false;
                }
                if(!s.recent.empty()) {
                    ImGui::SeparatorText(s.language.text("recent.title").c_str());
                    for(std::size_t n=0;n<s.recent.size();++n) {
                        const auto& entry=s.recent[n];const auto path=entry.path.u8string();const std::string text(path.begin(),path.end());
                        const auto filename=entry.path.filename().u8string();std::string caption(filename.begin(),filename.end());
                        if(!entry.system.empty())caption+=" ("+entry.system+")";
                        const bool enabled=s.available.contains(entry.kind==FileKind::game?Action::openGame:Action::openProject);
                        ImGui::PushID(int(n));ImGui::BeginDisabled(!enabled);
                        if(ImGui::Button((caption+"###recent-entry").c_str(),{ImGui::GetContentRegionAvail().x,0})){s.selected=entry;s.ownership.open();}
                        const auto a=ImGui::GetItemRectMin(),b=ImGui::GetItemRectMax();
                        s.controls.push_back({"recent."+std::to_string(n),caption,text,ControlRole::button,{a.x,a.y,b.x,b.y},ImGui::IsItemFocused(),ImGui::IsItemVisible(),enabled,ImGui::IsItemActive()});
                        if(ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))ImGui::SetTooltip("%s",text.c_str());
                        ImGui::EndDisabled();ImGui::PopID();
                    }
                }
            } else {
            if(s.button("action.return"))s.resume();
            s.besideIfFits("menu.settings");if(s.button("menu.settings"))s.open(State::Page::settings);
            s.besideIfFits("setup.title");if(s.button("setup.title"))s.open(State::Page::setup);
            s.besideIfFits("diagnostics.title");if(s.button("diagnostics.title"))s.open(State::Page::diagnostics);
            ImGui::Separator();
            ImGui::TextWrapped("%s",s.language.text("help.navigation").c_str());
            ImGui::TextWrapped("%s",s.language.text("help.isolation").c_str());
            if(!s.message.empty())ImGui::TextWrapped("%s",s.message.c_str());
            if(s.abnormalNotice) {
                ImGui::TextWrapped("%s",s.language.text("diagnostics.abnormal").c_str());
                if(s.button("diagnostics.dismiss"))s.abnormalNotice=false;
            }
            if(s.page==State::Page::tools) {
                for(auto [key,action]:{std::pair{"menu.library",Action::library},{"menu.projects",Action::projects},
                    {"menu.graphics",Action::graphics},{"menu.recording",Action::recording},{"menu.controllers",Action::controllers},{"menu.profiles",Action::profiles},
                    {"menu.analysis",Action::analysis},{"menu.preflight",Action::preflight},{"menu.reconstruction",Action::reconstruction},{"menu.audio",Action::audio},
                    {"menu.cinematics",Action::cinematics},{"menu.environment",Action::environment},{"menu.art",Action::art},{"menu.capture",Action::capture}})s.action(key,action);
            }
            ImGui::TextWrapped("%s",s.language.text("capabilities.preflight").c_str());
            ImGui::TextWrapped("%s",s.language.text("capabilities.n64").c_str());
            ImGui::TextWrapped("%s",s.language.text("capabilities.ps1").c_str());
            ImGui::TextWrapped("%s",s.language.text("help.screenreader").c_str());
            ImGui::TextWrapped("%s",s.language.text("language.review").c_str());
            }
        }
        ImGui::EndChild();
    }ImGui::End();
}
bool Shell::event(const SDL_Event& e,bool mappingOwnsEvent) {
    auto& s=*state_;if(!s.enabled)return false;
    if(e.type==SDL_EVENT_GAMEPAD_ADDED||e.type==SDL_EVENT_GAMEPAD_REMOVED){s.heldButtons.erase(e.gdevice.which);s.devices();return false;}
    if(e.type==SDL_EVENT_WINDOW_FOCUS_LOST){s.heldKeys.reset();s.heldButtons.clear();s.ownership.awaitNeutral=true;return false;}
    if((e.type==SDL_EVENT_KEY_DOWN||e.type==SDL_EVENT_KEY_UP)&&e.key.scancode<SDL_SCANCODE_COUNT&&e.key.scancode>=0)
        s.heldKeys.set(std::size_t(e.key.scancode),e.type==SDL_EVENT_KEY_DOWN);
    if((e.type==SDL_EVENT_GAMEPAD_BUTTON_DOWN||e.type==SDL_EVENT_GAMEPAD_BUTTON_UP)&&e.gbutton.button<SDL_GAMEPAD_BUTTON_COUNT&&
       std::ranges::find(s.gamepads,e.gbutton.which)!=s.gamepads.end())
        s.heldButtons[e.gbutton.which].set(e.gbutton.button,e.type==SDL_EVENT_GAMEPAD_BUTTON_DOWN);
    if(mappingOwnsEvent)return false;
    if(!s.available.contains(Action::openGame)&&
       (e.type==SDL_EVENT_DROP_BEGIN||e.type==SDL_EVENT_DROP_FILE||e.type==SDL_EVENT_DROP_COMPLETE))return false;
    if((s.mapping||s.mappingRelease||s.fileInbox->pending)&&
       (e.type==SDL_EVENT_DROP_BEGIN||e.type==SDL_EVENT_DROP_FILE||e.type==SDL_EVENT_DROP_COMPLETE))return true;
    if(e.type==SDL_EVENT_KEY_DOWN&&!e.key.repeat&&e.key.scancode==SDL_SCANCODE_O&&(e.key.mod&SDL_KMOD_CTRL)&&!(e.key.mod&SDL_KMOD_ALT)) {
        s.open(State::Page::home);
        if(s.available.contains(Action::openGame))s.requested=Action::openGame;
        else s.message=s.language.text("open.unavailable");
        return true;
    }
    if(e.type==SDL_EVENT_DROP_BEGIN){s.dropped.clear();s.dropping=true;s.open(State::Page::home);return true;}
    if(e.type==SDL_EVENT_DROP_FILE&&e.drop.data) {
        try {
            if(!s.available.contains(Action::openGame)){s.message=s.language.text("open.unavailable");return true;}
            std::size_t size{};while(e.drop.data[size]&&size<=2048)++size;
            if(size>2048||s.dropped.size()>=16)throw std::runtime_error("Drop bound exceeded");
            const std::string text(e.drop.data,size);const std::filesystem::path path(std::u8string(text.begin(),text.end()));validateLocalReference(path);
            if(s.dropping)s.dropped.push_back(path);
            else {RecentFile file;file.path=path;s.selected=std::move(file);s.open(State::Page::home);}
        }catch(const std::exception&){s.message=s.language.text("file.failed");}
        return true;
    }
    if(e.type==SDL_EVENT_DROP_COMPLETE) {
        s.dropping=false;
        if(!s.dropped.empty()) {
            auto paths=s.dropped;
            if(paths.size()>1)std::erase_if(paths,[](const auto& p){auto e=p.extension().string();std::ranges::transform(e,e.begin(),[](unsigned char c){return char(std::tolower(c));});return e!=".cue";});
            if(paths.size()==1&&s.available.contains(Action::openGame)){RecentFile file;file.path=paths.front();s.selected=std::move(file);}
            else s.message=s.language.text("drop.one");
        }s.dropped.clear();return true;
    }
    const bool toggle=applicationMenuShortcut(e,s.prefs);
    if(toggle){if(s.visible)s.resume();else s.open(State::Page::home);return true;}
    // Escape belongs to interactive navigation, including when the panel is
    // closed. Never let it fall through to a legacy host's quit shortcut.
    // The ImGui backend has already received it, so an active field or popup
    // can cancel first without leaving the application.
    const bool escape=(e.type==SDL_EVENT_KEY_DOWN||e.type==SDL_EVENT_KEY_UP)&&e.key.scancode==SDL_SCANCODE_ESCAPE;
    if(escape) {
        if(e.type==SDL_EVENT_KEY_DOWN&&!e.key.repeat&&!ImGui::GetIO().WantTextInput&&!ImGui::IsAnyItemActive()&&
           !ImGui::IsPopupOpen(nullptr,ImGuiPopupFlags_AnyPopupId|ImGuiPopupFlags_AnyPopupLevel)) {
            if(s.visible&&s.page==State::Page::home)s.resume();else s.open(State::Page::home);
        }
        return true;
    }
    const bool back=e.type==SDL_EVENT_GAMEPAD_BUTTON_DOWN&&e.gbutton.button==SDL_GAMEPAD_BUTTON_EAST;
    if(back&&s.ownership.menu&&!ImGui::GetIO().WantTextInput&&!ImGui::IsAnyItemActive()&&
       !ImGui::IsPopupOpen(nullptr,ImGuiPopupFlags_AnyPopupId|ImGuiPopupFlags_AnyPopupLevel)) {
        if(s.page==State::Page::home)s.resume();else s.open(State::Page::home);return true;
    }
    return s.ownership.blocksGame()&&(e.type==SDL_EVENT_KEY_DOWN||e.type==SDL_EVENT_KEY_UP||
        e.type==SDL_EVENT_GAMEPAD_BUTTON_DOWN||e.type==SDL_EVENT_GAMEPAD_BUTTON_UP||e.type==SDL_EVENT_GAMEPAD_AXIS_MOTION);
}
bool Shell::blocksGame()const noexcept{return state_->enabled&&(state_->ownership.blocksGame()||state_->mapping||state_->mappingRelease);}
void Shell::actions(std::initializer_list<Action> actions){state_->available=std::set<Action>(actions);}
void Shell::actionAvailable(Action action,bool enabled){if(enabled)state_->available.insert(action);else state_->available.erase(action);}
std::optional<Action> Shell::takeAction(){return std::exchange(state_->requested,{});}
void Shell::chooseFile(FileKind kind) {
    auto& s=*state_;if(!s.enabled||s.mapping||s.mappingRelease||s.fileInbox->pending.exchange(true))return;
    s.dialogKind=kind;
    if(kind==FileKind::firmware){s.visible=false;s.focus=false;s.ownership.open();}else s.open(State::Page::home);
    static constexpr SDL_DialogFileFilter games[]{{"Game files","gb;gbc;nes;sms;md;gen;sfc;smc;gba;z64;n64;v64;cue;exe"},{"All files","*"}};
    static constexpr SDL_DialogFileFilter firmware[]{{"BIOS files","bin;rom"},{"All files","*"}};
    try {
        auto context=std::make_unique<FileContext>(FileContext{s.fileInbox,kind});
        if(kind==FileKind::project)SDL_ShowOpenFolderDialog(selectedFile,context.release(),&s.window,nullptr,false);
        else SDL_ShowOpenFileDialog(selectedFile,context.release(),&s.window,kind==FileKind::firmware?firmware:games,2,nullptr,false);
    }catch(const std::exception&){s.fileInbox->pending=false;s.message=s.language.text("file.failed");}
}
std::optional<RecentFile> Shell::takeSelectedFile(){
    auto selected=std::exchange(state_->selected,{});
    try{if(selected){validateLocalSelection(selected->path);if(!selected->firmware.empty())validateLocalSelection(selected->firmware);}}
    catch(const std::exception&){home(state_->language.text("file.failed"));return std::nullopt;}
    return selected;
}
void Shell::openedFile(const RecentFile& file) {
    auto& s=*state_;
    try{if(s.recentStore){s.recentStore->remember(file);s.recent=s.recentStore->load();}}
    catch(const std::exception&){s.message=s.language.text("recent.unavailable");}
    if(file.kind==FileKind::game){s.gameActive=true;s.resume();}
}
void Shell::gameActive(bool value){state_->gameActive=value;}
void Shell::home(std::string message){state_->open(State::Page::home);state_->message=std::move(message);}
void Shell::focusWorkspace(std::string name){state_->visible=false;state_->focus=false;state_->pendingWorkspaceFocus=std::move(name);}
void Shell::diagnosticSummary(diagnostics::Summary info){
    if(state_->diagnosticInfo.error!=diagnostics::Error::none)info.error=state_->diagnosticInfo.error;
    if(state_->diagnosticStage)info.stage=*state_->diagnosticStage;
    state_->diagnosticInfo=std::move(info);state_->diagnosticReady=true;
}
void Shell::diagnosticEvent(diagnostics::Stage stage,diagnostics::Error error){
    state_->diagnosticStage=stage;state_->diagnosticInfo.stage=stage;
    if(error!=diagnostics::Error::none)state_->diagnosticInfo.error=error;
}
diagnostics::Summary Shell::diagnosticSnapshot()const{return state_->diagnosticInfo;}
void Shell::diagnosticDisplay(bool hdrEnabled){state_->diagnosticInfo.hdrEnabled=hdrEnabled;}
void Shell::mappingCapture(bool capture){if(state_->mapping&&!capture)state_->mappingRelease=true;state_->mapping=capture;}
float Shell::scale()const noexcept{return state_->enabled?state_->scale:1;}
const Preferences& Shell::preferences()const noexcept{return state_->prefs;}
std::filesystem::path Shell::preferenceRoot()const{return state_->store?state_->store->root():std::filesystem::path{};}
std::span<const ControlObservation> Shell::controls()const noexcept{return state_->controls;}
bool Shell::completeControlObservation()const noexcept{return state_->controlsComplete;}
bool routeApplicationUi(const SDL_Event& e,bool mapping){return active&&active->event(e,mapping);}
bool applicationMenuShortcut(const SDL_Event& e,const Preferences& p) {
    if(e.type==SDL_EVENT_KEY_DOWN&&!e.key.repeat&&e.key.scancode==SDL_SCANCODE_F1)
        return (e.key.mod&SDL_KMOD_CTRL)&&!(e.key.mod&(SDL_KMOD_ALT|SDL_KMOD_SHIFT|SDL_KMOD_GUI));
    return p.gamepadMenu&&e.type==SDL_EVENT_GAMEPAD_BUTTON_DOWN&&e.gbutton.button==SDL_GAMEPAD_BUTTON_GUIDE;
}
void focusApplicationWorkspace(std::string name){if(active)active->focusWorkspace(std::move(name));}
void applicationDiagnosticEvent(diagnostics::Stage stage,diagnostics::Error error){if(active)active->diagnosticEvent(stage,error);}
bool applicationUiOwnsInput()noexcept{return active&&active->blocksGame();}
void applicationMappingCapture(bool value){if(active)active->mappingCapture(value);}
void applicationActions(std::initializer_list<Action> a){if(active)active->actions(a);}
void applicationActionAvailable(Action action,bool enabled){if(active)active->actionAvailable(action,enabled);}
std::optional<Action> takeApplicationAction(){return active?active->takeAction():std::nullopt;}
void chooseApplicationFile(FileKind kind){if(active)active->chooseFile(kind);}
std::optional<RecentFile> takeApplicationFile(){return active?active->takeSelectedFile():std::nullopt;}
void applicationOpenedFile(const RecentFile& file){if(active)active->openedFile(file);}
void applicationGameActive(bool value){if(active)active->gameActive(value);}
void applicationHome(std::string message){if(active)active->home(std::move(message));}
std::optional<Preferences> applicationPreferences(){return active?std::optional<Preferences>(active->preferences()):std::nullopt;}
std::span<const ControlObservation> applicationControls()noexcept{return active?active->controls():std::span<const ControlObservation>{};}
float applicationUiScale()noexcept{return active?active->scale():1;}
bool applicationUiEnabled()noexcept{return active!=nullptr;}
bool reducedUiMotion()noexcept{return active&&active->preferences().reducedMotion;}
bool launchOfflineInspector() {
    try {
        const auto* base=SDL_GetBasePath();if(!base)return false;
        std::u8string utf8;for(const unsigned char c:std::string_view(base))utf8.push_back(char8_t(c));
#ifdef _WIN32
        const auto file=std::filesystem::path(utf8)/"mrr_scene_viewer.exe";
#else
        const auto file=std::filesystem::path(utf8)/"mrr_scene_viewer";
#endif
        if(!std::filesystem::is_regular_file(file)||std::filesystem::is_symlink(std::filesystem::symlink_status(file)))return false;
        const auto path=file.u8string();const std::string bytes(path.begin(),path.end());
        const auto preferenceRoot=active?active->preferenceRoot():std::filesystem::path{};
        const auto preferenceUtf8=preferenceRoot.u8string();const std::string preference(preferenceUtf8.begin(),preferenceUtf8.end());
        const char* args[]{bytes.c_str(),preference.empty()?nullptr:"--ui-preferences",preference.empty()?nullptr:preference.c_str(),nullptr};
        const auto properties=SDL_CreateProperties();if(!properties)return false;
        const bool configured=SDL_SetPointerProperty(properties,SDL_PROP_PROCESS_CREATE_ARGS_POINTER,args)&&
            SDL_SetBooleanProperty(properties,SDL_PROP_PROCESS_CREATE_BACKGROUND_BOOLEAN,true);
        auto* process=configured?SDL_CreateProcessWithProperties(properties):nullptr;SDL_DestroyProperties(properties);
        if(!process)return false;
        SDL_DestroyProcess(process);return true;
    }catch(const std::exception&){return false;}
}
}
