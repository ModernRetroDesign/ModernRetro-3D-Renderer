// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/StateStore.hpp>
#include <SDL3/SDL.h>
#include <array>

namespace mrr {
class ConsoleStates {
  public:
    enum class Action {save,load,remove,refresh,rewind};
    struct Update {bool timelineChanged{},saved{},blocked{};std::vector<float> boundaryAudio;};
    explicit ConsoleStates(std::filesystem::path profileRoot);
    ~ConsoleStates();
    void bind(ICartridgeBackend &,std::string_view backend,std::string_view version);
    void unbind();
    void cancelPending(){++content_;pending_.reset();modifierHeld_=false;}
    bool event(const SDL_Event &,bool accept);
    bool blocksInput()const{return modifierHeld_;}
    bool wantsPanel()const{return expand_;}
    void panel();
    bool request(Action,unsigned slot=0);
    Update update(std::string_view presentationProfile={});
    void nativeReset();
    std::vector<float> historyFrame();
    bool blocked()const{return transaction_&&transaction_->blocked();}
    std::uint64_t generation()const{return transaction_?transaction_->generation():0;}
    void root(std::filesystem::path);
    const std::string& diagnostic()const{return message_;}
    const savestate::Capabilities& capabilities()const{return capabilities_;}
    const std::vector<savestate::SlotInfo>& slots()const{return slots_;}
  private:
    struct Request {Action action{};unsigned slot{};std::uint64_t content{};};
    savestate::Packet packet(savestate::Image,std::string_view profile);
    void store();
    void refresh();
    std::filesystem::path root_,sourceRoot_;
    ICartridgeBackend* backend_{};
    std::unique_ptr<savestate::Store> store_;
    std::unique_ptr<savestate::Transaction> transaction_;
    savestate::Identity identity_;
    savestate::Capabilities capabilities_;
    std::vector<savestate::SlotInfo> slots_;
    std::optional<Request> pending_;
    savestate::History history_;
    std::uint64_t content_{},lastHistory_{};
    std::string title_,message_;
    std::array<char,513> description_{};
    int slot_{},saveKey_=SDL_SCANCODE_F2,loadKey_=SDL_SCANCODE_F3,panelKey_=SDL_SCANCODE_F4;
    int modifier_=SDL_GAMEPAD_BUTTON_MISC1,saveButton_=SDL_GAMEPAD_BUTTON_LEFT_SHOULDER,loadButton_=SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER;
    bool expand_{},panelChanged_{},controller_{},modifierHeld_{},historyEnabled_{};
};
} // namespace mrr
