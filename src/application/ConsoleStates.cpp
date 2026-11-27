// SPDX-License-Identifier: MIT
#include "ConsoleStates.hpp"
#include <ModernRetro3dRenderer/GameLibrary.hpp>
#include <imgui.h>
#include <chrono>
#include <cstdio>
#include <stdexcept>
#include <utility>

namespace mrr {
namespace {
using namespace savestate;
template<class T>T value(Result<T> result){if(auto* e=std::get_if<Error>(&result))throw std::runtime_error(e->message);return std::get<T>(std::move(result));}
std::filesystem::path repository(std::filesystem::path path){
    path=std::filesystem::absolute(path).lexically_normal();
    for(;;){if(std::filesystem::exists(path/".git")||(std::filesystem::exists(path/"AGENTS.md")&&std::filesystem::exists(path/"CMakeLists.txt")))return path;auto parent=path.parent_path();if(parent==path)return {};path=std::move(parent);}
}
std::string configuration(ICartridgeBackend& core){
    auto result=core.configurationIdentity();const auto start=result.find("; initial-save=");
    if(start!=std::string::npos){const auto end=result.find(';',start+2);result.erase(start,end==std::string::npos?std::string::npos:end-start);}
    return result;
}
}
ConsoleStates::ConsoleStates(std::filesystem::path profiles):sourceRoot_(repository(std::move(profiles))){
    if(char* path=SDL_GetPrefPath("ModernRetro3dRenderer","ModernRetro3dRenderer")){
        root_=std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(path)))/"states";SDL_free(path);
    }
}
ConsoleStates::~ConsoleStates(){unbind();}
void ConsoleStates::unbind(){
    ++content_;pending_.reset();store_.reset();transaction_.reset();backend_=nullptr;history_.clear();slots_.clear();capabilities_={};identity_={};title_.clear();modifierHeld_=false;historyEnabled_=false;lastHistory_=0;
}
void ConsoleStates::root(std::filesystem::path path){store_.reset();pending_.reset();history_.clear();root_=std::move(path);slots_.clear();}
void ConsoleStates::bind(ICartridgeBackend& core,std::string_view backend,std::string_view version){
    unbind();backend_=&core;transaction_=std::make_unique<Transaction>(core);title_=core.cartridge()?core.cartridge()->title:"";
    const auto* native=dynamic_cast<IEmulatorSaveState*>(&core);capabilities_=native?native->stateCapabilities():Capabilities{false,false,{},"This backend has no native save-state capability"};
    if(!core.cartridge())return;
    identity_.backend=backend;identity_.version=version;identity_.revision=backend=="ares"?"0aafd85789215e84e1e43415c07d4c88461b7899":"ea667ad79aa28409f034b1fd6da7304e1844750d";
    identity_.system=core.systemInformation().systemId;identity_.gameSha256=core.cartridge()->sha256;identity_.compatibility=capabilities_.compatibility;identity_.configuration=configuration(core);
    try{identity_.coreBinarySha256=compatibility::fileSha256(std::filesystem::path(SDL_GetBasePath())/(backend=="ares"?"mrr_ares_native.dll":"libsameboy.dll"),128*1024*1024);message_.clear();}
    catch(const std::exception& e){capabilities_.save=capabilities_.load=false;message_=e.what();}
}
bool ConsoleStates::request(Action action,unsigned slot){
    if(pending_||!backend_||slot>maxSlot)return false;pending_=Request{action,slot,content_};return true;
}
void ConsoleStates::store(){if(!store_)store_=std::make_unique<Store>(root_,identity_,sourceRoot_);}
void ConsoleStates::refresh(){store();slots_=value(store_->list());}
savestate::Packet ConsoleStates::packet(Image image,std::string_view profile){
    Metadata metadata;metadata.identity=identity_;metadata.timestampUnixMs=std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    metadata.frame=image.frame;metadata.slotName=slot_?"Slot "+std::to_string(slot_):"Quick";metadata.description=description_.data();metadata.presentationProfile=profile;
    return {std::move(metadata),std::move(image)};
}
ConsoleStates::Update ConsoleStates::update(std::string_view profile){
    if(!pending_)return {false,false,blocked()};const auto request=std::exchange(pending_,{}).value();
    if(!backend_||request.content!=content_)return {};
    Update result;
    try{
        auto* native=dynamic_cast<IEmulatorSaveState*>(backend_);
        if(request.action==Action::refresh){refresh();message_="Slots refreshed; integrity and compatibility checked";return {};}
        if(request.action==Action::remove){store();value(store_->remove(request.slot));refresh();message_="State slot and its previous backup deleted";return {};}
        if(!native||!capabilities_.save||(request.action!=Action::save&&!capabilities_.load))throw std::runtime_error(capabilities_.reason);
        if(blocked())throw std::runtime_error("Execution blocked after failed recovery; reset/reload before continuing");
        if(request.action==Action::save){
            store();auto saved=packet(value(native->saveState()),profile);saved.metadata.slotName=request.slot?"Slot "+std::to_string(request.slot):"Quick";
            result.boundaryAudio=std::move(saved.image.boundaryAudio);
            value(store_->write(request.slot,saved));history_.push(std::move(saved));refresh();result.saved=true;message_="Native state saved atomically; battery-save files were not written";
        }else{
            std::optional<Packet> saved;
            if(request.action==Action::rewind){const auto frame=std::get<std::uint64_t>(backend_->frameNumber());saved=history_.before(frame);if(!saved)throw std::runtime_error("No earlier bounded history checkpoint available");}
            else{store();saved=value(store_->read(request.slot));}
            const auto loaded=transaction_->load(saved->image);result.timelineChanged=loaded.loaded||loaded.recovered||loaded.blocked;result.blocked=loaded.blocked;
            if(loaded.loaded||loaded.recovered)lastHistory_=std::get<std::uint64_t>(backend_->frameNumber());
            if(loaded.loaded){message_="Native state restored; presentation is rebuilding from restored observations";if(request.action!=Action::rewind)history_.clear();}
            else if(loaded.recovered)message_="Load failed; native recovery checkpoint restored. Presentation was invalidated.";
            else message_=loaded.error?loaded.error->message:"Native load failed";
        }
    }catch(const std::exception& e){message_=e.what();}
    return result;
}
void ConsoleStates::nativeReset(){pending_.reset();history_.clear();lastHistory_=0;if(transaction_)transaction_->resetAfterNativeReset();}
std::vector<float> ConsoleStates::historyFrame(){
    if(!historyEnabled_||!backend_||blocked()||!capabilities_.save||!capabilities_.load)return {};
    const auto frame=std::get<std::uint64_t>(backend_->frameNumber());if(frame<=lastHistory_||frame-lastHistory_<60)return {};
    lastHistory_=frame;const auto start=std::chrono::steady_clock::now();auto* native=dynamic_cast<IEmulatorSaveState*>(backend_);auto saved=native->saveState();
    if(auto* image=std::get_if<Image>(&saved)){
        auto pcm=std::move(image->boundaryAudio);
        const auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        if(ms>40||!history_.push(packet(std::move(*image),{}))){historyEnabled_=false;history_.clear();message_="History disabled: native capture exceeded the time or memory budget";}
        return pcm;
    }else{historyEnabled_=false;message_=std::get<Error>(saved).message;}
    return {};
}
bool ConsoleStates::event(const SDL_Event& event,bool accept){
    if(event.type==SDL_EVENT_WINDOW_FOCUS_LOST||event.type==SDL_EVENT_GAMEPAD_REMOVED){modifierHeld_=false;return false;}
    if(event.type==SDL_EVENT_KEY_DOWN||event.type==SDL_EVENT_KEY_UP){
        const auto key=event.key.scancode;
        if(key!=saveKey_&&key!=loadKey_&&key!=panelKey_)return false;
        if(!accept||event.type!=SDL_EVENT_KEY_DOWN||event.key.repeat)return accept;
        if(saveKey_==loadKey_||saveKey_==panelKey_||loadKey_==panelKey_){message_="State shortcut keys conflict";return true;}
        if(key==panelKey_){expand_=!expand_;panelChanged_=true;}
        else request(key==saveKey_?Action::save:Action::load,0);return true;
    }
    if(controller_&&(event.type==SDL_EVENT_GAMEPAD_BUTTON_DOWN||event.type==SDL_EVENT_GAMEPAD_BUTTON_UP)){
        if(!SDL_GetGamepadFromID(event.gbutton.which))return false;
        if(event.gbutton.button==modifier_){modifierHeld_=accept&&event.type==SDL_EVENT_GAMEPAD_BUTTON_DOWN;return true;}
        if(modifierHeld_){
            if(accept&&event.type==SDL_EVENT_GAMEPAD_BUTTON_DOWN&&saveButton_!=loadButton_&&saveButton_!=modifier_&&loadButton_!=modifier_){
                if(event.gbutton.button==saveButton_)request(Action::save,0);if(event.gbutton.button==loadButton_)request(Action::load,0);
            }return true;
        }
    }return false;
}
void ConsoleStates::panel(){
    if(panelChanged_){ImGui::SetNextItemOpen(expand_,ImGuiCond_Always);panelChanged_=false;}
    expand_=ImGui::TreeNode("Save states");if(!expand_)return;
    ImGui::TextWrapped("%s | %s %s | %s",title_.c_str(),identity_.backend.c_str(),identity_.version.c_str(),identity_.system.c_str());
    ImGui::TextWrapped("%s: %s",savestate::statusName(capabilities_.status),capabilities_.reason.c_str());ImGui::TextWrapped("Compatibility: %s",identity_.compatibility.c_str());
    ImGui::TextWrapped("Game SHA-256: %s",identity_.gameSha256.c_str());
    ImGui::Text("Native save: %s | load: %s | generation %llu",capabilities_.save?"yes":"no",capabilities_.load?"yes":"no",static_cast<unsigned long long>(generation()));
    static constexpr const char* names[]{"Quick","Slot 1","Slot 2","Slot 3","Slot 4","Slot 5","Slot 6","Slot 7","Slot 8","Slot 9"};
    ImGui::Combo("State slot",&slot_,names,10);ImGui::InputText("State description",description_.data(),description_.size());
    ImGui::BeginDisabled(!capabilities_.save||pending_.has_value()||blocked());if(ImGui::Button("Save state"))request(Action::save,unsigned(slot_));ImGui::SameLine();if(ImGui::Button("Quick Save"))request(Action::save,0);ImGui::EndDisabled();
    ImGui::BeginDisabled(!capabilities_.load||pending_.has_value()||blocked());if(ImGui::Button("Load state"))request(Action::load,unsigned(slot_));ImGui::SameLine();if(ImGui::Button("Quick Load"))request(Action::load,0);ImGui::EndDisabled();
    ImGui::BeginDisabled(pending_.has_value()||!backend_);if(ImGui::Button("Delete state"))request(Action::remove,unsigned(slot_));ImGui::SameLine();if(ImGui::Button("Refresh states"))request(Action::refresh);ImGui::EndDisabled();
    for(const auto& slot:slots_){
        if(slot.metadata){const auto& m=*slot.metadata;ImGui::TextWrapped("%s | frame %llu | UTC Unix ms %lld%s",names[slot.slot],static_cast<unsigned long long>(m.frame),static_cast<long long>(m.timestampUnixMs),slot.backup?" | previous backup retained":"");if(!m.description.empty())ImGui::TextWrapped("%s",m.description.c_str());}
        else ImGui::TextWrapped("%s: %s",names[slot.slot],slot.warning.c_str());
    }
    if(!message_.empty())ImGui::TextWrapped("%s",message_.c_str());
    ImGui::TextWrapped("Native state files are private and separate from battery saves. Current profiles are retained and re-evaluated; stored profile IDs never activate code/assets automatically. Video/audio fallback uses original output until source timing is verified.");
    if(ImGui::TreeNode("State shortcuts and bounded history")){
        const auto key=[&](const char* label,int& selected){const char* labels[]{"F2","F3","F4","F5"};int index=selected-int(SDL_SCANCODE_F2);if(ImGui::Combo(label,&index,labels,4))selected=int(SDL_SCANCODE_F2)+index;};
        key("Quick Save key",saveKey_);key("Quick Load key",loadKey_);key("States panel key",panelKey_);
        if(ImGui::Checkbox("Controller state shortcuts",&controller_))modifierHeld_=false;
        const auto button=[&](const char* label,int& selected){if(ImGui::BeginCombo(label,SDL_GetGamepadStringForButton(SDL_GamepadButton(selected)))){for(int i=0;i<SDL_GAMEPAD_BUTTON_COUNT;++i)if(ImGui::Selectable(SDL_GetGamepadStringForButton(SDL_GamepadButton(i)),selected==i))selected=i;ImGui::EndCombo();}};
        button("Hold modifier",modifier_);button("Quick Save button",saveButton_);button("Quick Load button",loadButton_);
        ImGui::TextWrapped("Modifier-held controller input is reserved for states. Shortcuts are suppressed while the UI captures input. F2-F5 are reserved from gameplay key bindings.");
        ImGui::BeginDisabled(!capabilities_.load||!capabilities_.save||blocked());ImGui::Checkbox("Experimental checkpoint history (every 60 native frames)",&historyEnabled_);if(ImGui::Button("Restore previous history checkpoint"))request(Action::rewind);ImGui::EndDisabled();
        ImGui::Text("History: %zu snapshots | %zu / 67108864 bytes",history_.size(),history_.bytes());ImGui::TextWrapped("Bounded checkpoint restoration foundation, not smooth continuous rewind. Capture disables itself above 40 ms or 64 MiB.");ImGui::TreePop();
    }
    ImGui::TreePop();
}
} // namespace mrr
