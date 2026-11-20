#include "ConsoleSession.hpp"
#include "ConsoleDebugUi.hpp"
#include "GameAnalysisUi.hpp"
#include "ReconstructionWorkspace.hpp"
#include "CompatibilityWorkspace.hpp"
#include <ModernRetro3dRenderer/NesGraphics.hpp>
#include "ProfileUi.hpp"
#include "SpriteAssets.hpp"

#ifdef MRR_HAS_SAMEBOY
#include "HomebrewDecoder.hpp"
#include "SameBoyAdapter.hpp"
#endif
#ifdef MRR_HAS_ARES
#include "AresAdapter.hpp"
#include <ModernRetro3dRenderer/NesDemoDecoder.hpp>
#include <ModernRetro3dRenderer/RelayDecoder.hpp>
#include <ModernRetro3dRenderer/N64Graphics.hpp>
#include <ModernRetro3dRenderer/Ps1Graphics.hpp>
#endif
#include <ModernRetro3dRenderer/CartridgeSession.hpp>
#include <ModernRetro3dRenderer/FixedStep.hpp>
#include <SDL3/SDL.h>
#include <backends/imgui_impl_sdl3.h>
#include <imgui.h>
#include <nlohmann/json.hpp>
#include <set>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <utility>

namespace mrr {
namespace {
using Clock = std::chrono::steady_clock;
constexpr std::array views{"Original", "Replacement", "Side by side"};
enum class Display { original, replacement, split };

double milliseconds(Clock::time_point since) {
    return std::chrono::duration<double, std::milli>(Clock::now() - since).count();
}
std::filesystem::path utf8Path(std::string_view path) { return std::filesystem::path(std::u8string(path.begin(), path.end())); }
std::string utf8(const std::filesystem::path& path) {
    const auto bytes = path.u8string();
    return {bytes.begin(), bytes.end()};
}
bool success(const EmulatorResult<>& result) { return std::holds_alternative<std::monostate>(result); }
void require(bool condition, std::string_view message) { if (!condition) { throw std::runtime_error(std::string(message)); } }

struct FrameCosts {
    double emulator{}, audio{}, graphics{}, decoder{}, scene{}, render{};
    double animationMapping{};
    ProfileApplyCosts profile{};
    std::optional<EmulatorFrameCosts> native;
};

std::span<const CartridgeBackend> consoleBackends() {
#ifdef MRR_HAS_SAMEBOY
    static constexpr std::array<std::string_view, 2> gbSystems{"gameboy", "gameboy-color"};
#endif
    static const std::array backends{
#ifdef MRR_HAS_SAMEBOY
        CartridgeBackend{"sameboy", "SameBoy", SameBoyAdapter::version(), gbSystems, CartridgeFormat::gameBoy,
            []() -> std::unique_ptr<ICartridgeBackend> { return std::make_unique<SameBoyAdapter>(); }},
#endif
#ifdef MRR_HAS_ARES
        CartridgeBackend{"ares", "ares", AresAdapter::version(), AresAdapter::availableSystems(), CartridgeFormat::ines |
            CartridgeFormat::masterSystem | CartridgeFormat::megaDrive | CartridgeFormat::snes | CartridgeFormat::gba | CartridgeFormat::n64 | CartridgeFormat::psxExecutable,
            []() -> std::unique_ptr<ICartridgeBackend> { return std::make_unique<AresAdapter>(); }},
#endif
    };
    return backends;
}

class ConsolePad {
public:
    enum Action : unsigned { left, right, up, down, primary, secondary, select, start, third, faceX, faceY, shoulderL, shoulderR };
private:
    struct Binding {
        const char* label;
        SDL_GamepadButton button;
        SDL_Scancode key, alternate = SDL_SCANCODE_UNKNOWN;
    };
    static constexpr std::array defaults{
        Binding{"Left", SDL_GAMEPAD_BUTTON_DPAD_LEFT, SDL_SCANCODE_LEFT, SDL_SCANCODE_A},
        Binding{"Right", SDL_GAMEPAD_BUTTON_DPAD_RIGHT, SDL_SCANCODE_RIGHT, SDL_SCANCODE_D},
        Binding{"Up", SDL_GAMEPAD_BUTTON_DPAD_UP, SDL_SCANCODE_UP},
        Binding{"Down", SDL_GAMEPAD_BUTTON_DPAD_DOWN, SDL_SCANCODE_DOWN},
        Binding{"Primary", SDL_GAMEPAD_BUTTON_SOUTH, SDL_SCANCODE_Z, SDL_SCANCODE_SPACE},
        Binding{"Secondary", SDL_GAMEPAD_BUTTON_EAST, SDL_SCANCODE_X},
        Binding{"Select", SDL_GAMEPAD_BUTTON_BACK, SDL_SCANCODE_BACKSPACE},
        Binding{"Start", SDL_GAMEPAD_BUTTON_START, SDL_SCANCODE_RETURN},
        Binding{"Genesis C", SDL_GAMEPAD_BUTTON_WEST, SDL_SCANCODE_C},
        Binding{"SNES X", SDL_GAMEPAD_BUTTON_WEST, SDL_SCANCODE_V},
        Binding{"SNES Y", SDL_GAMEPAD_BUTTON_NORTH, SDL_SCANCODE_B},
        Binding{"L shoulder", SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, SDL_SCANCODE_Q},
        Binding{"R shoulder", SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, SDL_SCANCODE_E}
    };
public:
    ~ConsolePad() { SDL_CloseGamepad(gamepad_); }
    void bindKey(Action action) { binding_ = action; clear(); }
    bool capture(const SDL_Event& event) {
        if (!binding_ || event.type != SDL_EVENT_KEY_DOWN) { return false; }
        if (event.key.repeat) { return true; }
        const auto key = event.key.scancode;
        if (key != SDL_SCANCODE_ESCAPE) {
            switch (key) {
            case SDL_SCANCODE_UNKNOWN:
            case SDL_SCANCODE_F1: case SDL_SCANCODE_F6: case SDL_SCANCODE_F7: case SDL_SCANCODE_F8:
            case SDL_SCANCODE_P: case SDL_SCANCODE_PERIOD: case SDL_SCANCODE_R:
                return true;
            default:
                bindings_[*binding_].key = key;
                bindings_[*binding_].alternate = SDL_SCANCODE_UNKNOWN;
            }
        }
        binding_.reset();
        clear();
        return true;
    }
    void panel(ControllerLayout layout) {
        if (!ImGui::TreeNode("Controller bindings")) { return; }
        for (unsigned i = 0; i < bindings_.size(); ++i) {
            if (i == third && layout != ControllerLayout::megaDriveThreeButton) { continue; }
            if ((i == faceX || i == faceY) && layout != ControllerLayout::snes && layout != ControllerLayout::playStation) { continue; }
            if (i >= shoulderL && layout != ControllerLayout::snes && layout != ControllerLayout::gba && layout != ControllerLayout::n64 && layout != ControllerLayout::playStation) { continue; }
            if (i == select && (layout == ControllerLayout::masterSystem || layout == ControllerLayout::megaDriveThreeButton)) { continue; }
            auto& binding = bindings_[i];
            const auto* label = binding.label;
            if(layout==ControllerLayout::playStation) {
                if(i==faceX)label="Square";if(i==faceY)label="Triangle";
                if(i==shoulderL)label="L1";if(i==shoulderR)label="R1";
            }
            if (i == primary || i == secondary) {
                if (layout == ControllerLayout::masterSystem) { label = i == primary ? "Button 1" : "Button 2"; }
                else if (layout == ControllerLayout::snes) { label = i == primary ? "B" : "A"; }
                else if (layout == ControllerLayout::playStation) { label = i == primary ? "Cross" : "Circle"; }
                else { label = i == primary ? "A" : "B"; }
            }
            ImGui::PushID(static_cast<int>(i));
            if (ImGui::Button(binding_ == i ? "Press a key" : SDL_GetScancodeName(binding.key))) {
                bindKey(static_cast<Action>(i));
            }
            ImGui::SameLine();
            ImGui::TextUnformatted(label);
            if (binding.alternate != SDL_SCANCODE_UNKNOWN) {
                ImGui::SameLine();
                ImGui::TextDisabled("also %s", SDL_GetScancodeName(binding.alternate));
            }
            ImGui::SetNextItemWidth(125);
            if (ImGui::BeginCombo("Gamepad", SDL_GetGamepadStringForButton(binding.button))) {
                for (int j = 0; j < SDL_GAMEPAD_BUTTON_COUNT; ++j) {
                    const auto button = static_cast<SDL_GamepadButton>(j);
                    const auto* buttonLabel = SDL_GetGamepadStringForButton(button);
                    if (buttonLabel && ImGui::Selectable(buttonLabel, binding.button == button)) { binding.button = button; }
                }
                ImGui::EndCombo();
            }
            ImGui::PopID();
        }
        if (binding_) { ImGui::TextWrapped("Esc cancels. Console shortcuts keep their assigned keys."); }
        if(layout==ControllerLayout::n64) {
            ImGui::TextWrapped("Left stick: analog movement. Right stick or I/J/K/L: C buttons. Left trigger or Shift: Z. C-Up/Down changes camera distance.");
        }
        if(layout==ControllerLayout::playStation) {
            ImGui::TextWrapped("V/B or West/North: Square/Triangle. Q/E: L1/R1 camera rotation. T/U or analog triggers: L2/R2 camera distance. Left stick resolves to digital D-pad; DualShock analog mode is unavailable.");
        }
        if (ImGui::Button("Restore defaults")) { bindings_ = defaults; cancel(); }
        ImGui::TreePop();
    }
    void cancel() { binding_.reset(); clear(); }
    void event(const SDL_Event& event, bool accept) {
        if (event.type == SDL_EVENT_GAMEPAD_ADDED && !gamepad_) { gamepad_ = SDL_OpenGamepad(event.gdevice.which); }
        if (event.type == SDL_EVENT_GAMEPAD_REMOVED && gamepad_ && SDL_GetGamepadID(gamepad_) == event.gdevice.which) {
            SDL_CloseGamepad(std::exchange(gamepad_, nullptr));
        }
        if (event.type == SDL_EVENT_KEY_UP || (event.type == SDL_EVENT_KEY_DOWN && accept && !event.key.repeat)) {
            if (event.key.scancode >= 0 && event.key.scancode < SDL_SCANCODE_COUNT) {
                keys_[event.key.scancode] = event.type == SDL_EVENT_KEY_DOWN;
            }
            const auto& jump = bindings_[primary];
            if (event.type == SDL_EVENT_KEY_DOWN && event.key.scancode != SDL_SCANCODE_UNKNOWN &&
                (event.key.scancode == jump.key || event.key.scancode == jump.alternate)) { pendingA_ = true; }
        }
    }
    void clear() {
        keys_.fill(false);
        pendingA_ = false;
    }
    InputState consume(bool accept, ControllerLayout layout = ControllerLayout::unavailable) {
        if (!accept || binding_) { clear(); return {}; }
        const auto axis = [&](SDL_GamepadAxis which) { return gamepad_ ? SDL_GetGamepadAxis(gamepad_, which) : 0; };
        const auto x = axis(SDL_GAMEPAD_AXIS_LEFTX), y = axis(SDL_GAMEPAD_AXIS_LEFTY);
        const bool digitalAxes = layout != ControllerLayout::n64;
        return {.left = pressed(left) || (digitalAxes && x < -12'000), .right = pressed(right) || (digitalAxes && x > 12'000),
            .up = pressed(up) || (digitalAxes && y < -12'000), .down = pressed(down) || (digitalAxes && y > 12'000),
            .primary = std::exchange(pendingA_, false) || pressed(primary), .secondary = pressed(secondary),
            .select = pressed(select), .start = pressed(start), .tertiary = pressed(third),
            .faceX = pressed(faceX), .faceY = pressed(faceY), .shoulderL = pressed(shoulderL), .shoulderR = pressed(shoulderR),
            .analogX = std::abs(x) < 5000 ? 0.F : static_cast<float>(x) / 32767.F,
            .analogY = std::abs(y) < 5000 ? 0.F : -static_cast<float>(y) / 32767.F,
            .triggerZ = keys_[SDL_SCANCODE_LSHIFT] || axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > 12000,
            .cameraUp = keys_[SDL_SCANCODE_I] || axis(SDL_GAMEPAD_AXIS_RIGHTY) < -12000,
            .cameraDown = keys_[SDL_SCANCODE_K] || axis(SDL_GAMEPAD_AXIS_RIGHTY) > 12000,
            .cameraLeft = keys_[SDL_SCANCODE_J] || axis(SDL_GAMEPAD_AXIS_RIGHTX) < -12000,
            .cameraRight = keys_[SDL_SCANCODE_L] || axis(SDL_GAMEPAD_AXIS_RIGHTX) > 12000,
            .triggerL2 = keys_[SDL_SCANCODE_T] || axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER)>12000,
            .triggerR2 = keys_[SDL_SCANCODE_U] || axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)>12000};
    }
private:
    bool pressed(Action action) const {
        const auto& binding = bindings_[action];
        return keys_[binding.key] || (binding.alternate != SDL_SCANCODE_UNKNOWN && keys_[binding.alternate]) ||
            (gamepad_ && SDL_GetGamepadButton(gamepad_, binding.button));
    }
    SDL_Gamepad* gamepad_{};
    std::array<Binding, defaults.size()> bindings_ = defaults;
    std::optional<unsigned> binding_;
    std::array<bool, SDL_SCANCODE_COUNT> keys_{};
    bool pendingA_{};
};

class ConsoleAudio {
public:
    explicit ConsoleAudio(bool enabled) {
        if (!enabled || !SDL_InitSubSystem(SDL_INIT_AUDIO)) { return; }
        const SDL_AudioSpec spec{SDL_AUDIO_F32, 2, 48'000};
        stream_ = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
        if (stream_) { SDL_ResumeAudioStreamDevice(stream_); }
    }
    ~ConsoleAudio() { if (stream_) { SDL_DestroyAudioStream(stream_); } }
    void clear() { if (stream_) { SDL_ClearAudioStream(stream_); } }
    void push(const IEmulatorBackend& backend) {
        if (!stream_ || muted_) { return; }
        const auto result = backend.audioSamples();
        const auto* audio = std::get_if<AudioSamples>(&result);
        if (!audio || audio->sampleRate != 48'000 || audio->channels != 2 || audio->interleaved.empty()) { return; }
        constexpr int maxQueue = 48'000 * 2 * sizeof(float) / 10;
        if (SDL_GetAudioStreamQueued(stream_) > maxQueue) { return; }
        SDL_PutAudioStreamData(stream_, audio->interleaved.data(), static_cast<int>(audio->interleaved.size_bytes()));
    }
    void panel() {
        if (!stream_) { ImGui::TextUnformatted("Audio device unavailable"); return; }
        if (ImGui::Checkbox("Mute", &muted_)) { clear(); }
        ImGui::SameLine();
        ImGui::SetNextItemWidth(140);
        if (ImGui::SliderFloat("Volume", &gain_, 0.F, 1.F, "%.2f")) { SDL_SetAudioStreamGain(stream_, gain_); }
    }
private:
    SDL_AudioStream* stream_{};
    float gain_ = 1;
    bool muted_{};
};

class ConsoleSession {
public:
    ConsoleSession(IRenderer& renderer, const std::filesystem::path& root, const SpriteAtlas* atlas,
              TextureId atlasTexture, const ConsoleRunOptions& options)
        : profiles_(root, renderer, atlas, atlasTexture), renderer_(renderer), geometry_(renderer), atlas_(atlas), atlasTexture_(atlasTexture),
          audio_(!options.smoke), requestedGame_(options.gameProfile), backendChoice_(options.backend),
          systemChoice_(options.system), interpolate_(!options.smoke) {
        firmwareRoot_=options.firmwareRoot;
        profileUi_.refresh(profiles_.manager());
        reconstruction_=std::make_unique<ReconstructionWorkspace>(renderer_,root);
        compatibility_=std::make_unique<CompatibilityWorkspace>(renderer_,root,atlas,atlasTexture);
    }
    ~ConsoleSession() {
        profiles_.deactivate();
        try { if (original_) { renderer_.releaseSpriteTexture(original_); } }
        catch (const std::exception& error) { std::cerr << "Releasing console framebuffer: " << error.what() << '\n'; }
    }
    bool load(const std::filesystem::path& path) {
        compatibility_->stop();
        const auto result = consoles_.load(path, backendChoice_, systemChoice_,
            backendChoice_=="sameboy"?std::filesystem::path{}:firmwareRoot_);
        if (const auto* error = std::get_if<EmulatorError>(&result)) {
            message_ = std::string(emulatorErrorName(*error));
            if (!consoles_.active() || !core().cartridge()) { clearContent(); }
            return false;
        }
        clearContent();
        message_.clear();
        const auto* cart = core().cartridge();
        const auto info = core().systemInformation();
        clock_ = FixedStep(info.frameRateNumerator, info.frameRateDenominator);
        std::snprintf(path_.data(), path_.size(), "%s", utf8(cart->path).c_str());
        display_ = Display::original;
        analysis_.bind(analysisContext());
        reconstruction_->bind(analysisContext());
#ifdef MRR_HAS_ARES
        graphicsExtractor_=makeGraphicsExtractor(info.systemId);
        if(info.systemId=="n64") graphics3D_=std::make_unique<N64GraphicsExtractor>();
        if(info.systemId=="ps1") graphics3D_=std::make_unique<Ps1GraphicsExtractor>();
#endif
        try {
            match_ = profiles_.manager().matchRom(info.systemId, backendId(), cart->sha256, requestedGame_);
            if (match_) {
#ifdef MRR_HAS_SAMEBOY
                if (match_->decoder.id == skyDockDecoderId) {
                    decoder_ = std::make_unique<HomebrewDecoder>(core(), cart->sha256, match_->decoder);
                }
#endif
#ifdef MRR_HAS_ARES
                if (match_->decoder.id == signalYardDecoderId) {
                    decoder_ = std::make_unique<NesDemoDecoder>(core(), match_->decoder);
                }
                if (match_->decoder.id == relayDecoderId) {
                    decoder_ = std::make_unique<RelayDecoder>(core(), match_->decoder);
                }
                if (match_->decoder.id == n64DecoderId) {
                    decoder_ = std::make_unique<N64DemoDecoder>(core(), match_->decoder);
                }
                if (match_->decoder.id == ps1DecoderId) {
                    decoder_ = std::make_unique<Ps1DemoDecoder>(core(), match_->decoder);
                }
#endif
            }
            if(match_ && match_->decoder.id==analysis::declarativeDecoderId) decoder_=std::make_unique<analysis::DeclarativeDecoder>(core(),analysisContext(),match_->decoder);
            if (decoder_ && !match_->defaultVisual.empty() && select(match_->defaultVisual)) {
                display_ = Display::split;
            }
        } catch (const std::exception& error) { message_ = error.what(); }
        return true;
    }
    bool select(std::string_view id) {
        if (!match_ || !core().cartridge() || !decoder_ || decoder_->status() == DecodeStatus::incompatible) { return false; }
        const auto hash = std::string_view(core().cartridge()->sha256);
        try {
            const auto catalog = profiles_.manager().matchRom(match_->system, backendId(), hash, match_->id);
            if (!catalog || catalog->decoder != match_->decoder) {
                message_ = "The loaded game profile's ROM or decoder contract changed";
                return false;
            }
        } catch (const std::exception& error) {
            message_ = error.what();
            return false;
        }
        if (!profiles_.activate(id, backendId(), match_->content, hash, match_->id)) { return false; }
        sceneDirty_ = true;
        message_.clear();
        if (state_) { profiles_.active()->advance(*state_, camera()); }
        return true;
    }
    void tick(InputState input, StepMode mode = StepMode::running) {
        const auto start = Clock::now();
        require(success(core().setInput(input)) && success(core().stepFrame(mode)), "Console frame execution failed");
        costs_.emulator = milliseconds(start);
        costs_.native = core().frameCosts();
        const auto audio = Clock::now();
        if (mode == StepMode::running) { audio_.push(core()); }
        costs_.audio = milliseconds(audio);
        const auto decoding = Clock::now();
        if(auto* declarative=dynamic_cast<analysis::DeclarativeDecoder*>(decoder_.get());declarative&&graphics3D_)declarative->graphics(graphics3D_->extract(core()));
        auto decoded = decoder_ ? decoder_->decode() : std::nullopt;
        previous_ = decoded ? std::move(state_) : std::nullopt;
        state_ = std::move(decoded);
        costs_.graphics = state_ && decoder_ ? decoder_->graphicsMilliseconds() : 0;
        costs_.decoder = std::max(0.0, milliseconds(decoding) - costs_.graphics);
        sceneDirty_ = true;
        if(reconstruction_->collecting())reconstruction_->observe(reconstructionObservation());
        analysis_.observed(core(),input,[&]{return analysisGraphics();});
        costs_.animationMapping = 0;
        if (state_ && profiles_.active()) {
            const auto mapping = Clock::now();
            profiles_.active()->advance(*state_, camera());
            costs_.animationMapping = milliseconds(mapping);
            for (const auto& event : state_->events) {
                if (event.id > lastEvent_) {
                    lastEvent_ = event.id;
                    effects_.push_back({event, state_->simulationSeconds});
                    if (effects_.size() > 32) { effects_.erase(effects_.begin()); }
                }
            }
        }
    }
    const RenderScene& scene() {
        if (!std::exchange(sceneDirty_, false)) { return scene_; }
        const auto start = Clock::now();
        const auto video = consoles_.active() ? core().videoFrame() : EmulatorResult<VideoFrame>(EmulatorError::wrongState);
        const auto* frame = std::get_if<VideoFrame>(&video);
        const bool replace = frame && frame->boundary == VideoBoundary::rendered &&
            state_ && profiles_.active() && display_ != Display::original &&
            (!profiles_.active()->profile().reconstruction || !profiles_.active()->profile().reconstruction->requireCamera || state_->camera) &&
            (!state_->geometry || state_->geometry->sourceFrame==frame->frame);
        const bool smooth = replace && display_ == Display::replacement && previous_ && interpolate_;
        scene_.camera = smooth ? profileCamera(interpolateCamera(*previous_, *state_, renderAlpha_)) : camera();
        scene_.clearColor = {.015F, .025F, .045F};
        scene_.pixels = {};
        scene_.meshes.clear();
        scene_.sprites.clear();
        scene_.backgrounds.clear();
        scene_.graphics = {};
        scene_.lights.clear();
        scene_.environment = {};
        scene_.preserveMeshOrder = false;
        scene_.sourceView.reset();
        costs_.profile = {};
        if (replace) {
            const auto& active = *profiles_.active();
            scene_.pixels = active.profile().presentation.pixels;
            if (state_->geometry) { geometry_.append(scene_, *state_->geometry, {}, active.profile().id=="ps1-source-order"); }
            active.apply(scene_, smooth ? *previous_ : *state_, *state_, smooth ? renderAlpha_ : 1.F, false, {}, &costs_.profile);
            appendEffects(active);
            reconstruction_->preview(scene_,*state_,profiles_.active());
        }
        if (frame) {
            if (!original_ || width_ != frame->width || height_ != frame->height) {
                const auto texture = renderer_.uploadSpriteTexture({frame->width, frame->height,
                    std::vector<std::uint8_t>(static_cast<std::size_t>(frame->width) * frame->height * 4)});
                if (original_) { renderer_.releaseSpriteTexture(original_); }
                original_ = texture;
                width_ = frame->width;
                height_ = frame->height;
                textureFrame_.reset();
            }
            if (textureFrame_ != frame->frame) {
                if (frame->boundary != VideoBoundary::repeated || !textureFrame_) {
                    require(frame->rowBytes == frame->width * 4 && renderer_.updateSpriteTexture(original_, frame->rgba8),
                        "Console framebuffer update failed");
                }
                textureFrame_ = frame->frame;
            }
            if (!replace || display_ == Display::split) {
                scene_.sourceView = SourceView{original_, frame->width, frame->height, replace ? SourceViewMode::split : SourceViewMode::original};
            }
        }
        costs_.scene = milliseconds(start);
        return scene_;
    }
    bool keyboard(const SDL_Event& event) {
        const auto& io = ImGui::GetIO();
        if (event.type == SDL_EVENT_WINDOW_FOCUS_LOST) { focused_ = false; pad_.cancel(); }
        if (event.type == SDL_EVENT_WINDOW_FOCUS_GAINED) { focused_ = true; }
        if (pad_.capture(event)) { return true; }
        pad_.event(event, focused_ && !io.WantCaptureKeyboard && !io.WantTextInput);
        if (event.type != SDL_EVENT_KEY_DOWN || event.key.repeat || io.WantCaptureKeyboard || io.WantTextInput) { return false; }
        switch (event.key.scancode) {
        case SDL_SCANCODE_F1: show_ = !show_; break;
        case SDL_SCANCODE_F6: profileUi_.reload = true; break;
        case SDL_SCANCODE_F7: setDisplay(static_cast<Display>((static_cast<unsigned>(display_) + 1) % views.size())); break;
        case SDL_SCANCODE_F8: debug_.graphics = !debug_.graphics; break;
        case SDL_SCANCODE_F9: analysis_.visible = !analysis_.visible; break;
        case SDL_SCANCODE_F10: reconstruction_->visible = !reconstruction_->visible; break;
        case SDL_SCANCODE_F11: compatibility_->visible = !compatibility_->visible; break;
        case SDL_SCANCODE_P: pause_ = true; break;
        case SDL_SCANCODE_PERIOD: step_ = true; break;
        case SDL_SCANCODE_R: reset_ = true; break;
        default: break;
        }
        return false;
    }
    void update(std::chrono::nanoseconds elapsed) {
        compatibility_->update([&]{
            if(consoles_.active()&&core().cartridge())static_cast<void>(core().unloadGame());
            clearContent();audio_.clear();
        });
        if(auto launch=compatibility_->takeAuthoringLaunch()) {
            backendChoice_=launch->backend;systemChoice_=launch->system;requestedGame_.clear();firmwareRoot_=launch->firmware;
            if(load(launch->content)){analysis_.visible=true;compatibility_->visible=false;elapsed={};}
        }
        if (std::exchange(unload_, false) && consoles_.active() && core().cartridge()) {
            static_cast<void>(core().unloadGame());
            clearContent();
            elapsed = {};
        }
        if (std::exchange(load_, false) && path_.front()) {
            if (load(utf8Path(path_.data()))) { elapsed = {}; }
        }
        if (profileUi_.selected) {
            if (select(*profileUi_.selected) && display_ == Display::original) { display_ = Display::split; }
            profileUi_.selected.reset();
        }
        if (std::exchange(profileUi_.reload, false)) {
            if (profiles_.active()) { select(profiles_.active()->profile().id); }
            profileUi_.refresh(profiles_.manager());
        }
        if (std::exchange(profileUi_.deactivate, false)) { profiles_.deactivate(); sceneDirty_ = true; }
        profileUi_.save(profiles_);
        profileUi_.poll(profiles_, std::chrono::duration<double>(Clock::now().time_since_epoch()).count());
        const bool reset = std::exchange(reset_, false);
        const bool pause = std::exchange(pause_, false);
        const bool step = std::exchange(step_, false);
        if (!consoles_.active() || !core().cartridge()) { return; }
        pollReconstruction();
        if(reconstruction_->previewEnabled){display_=Display::split;sceneDirty_=true;}
        const bool analysisPlayback=analysis_.drivesFrames();
        analysis_.update(core(),profiles_.manager().root(),[&]{return analysisGraphics();},[&](const auto& bundle){activateAnalysis(bundle);},[&](InputState input){tick(input,core().paused()?StepMode::singleFrame:StepMode::running);},[&]{return state_&&state_->geometry?state_->geometry:graphics3D_?graphics3D_->extract(core()):std::shared_ptr<const Graphics3DFrame>{};});
        if(std::exchange(analysis_.timelineChanged,false)){if(decoder_)decoder_->reset();clearPlayback();if(auto* d=dynamic_cast<analysis::DeclarativeDecoder*>(decoder_.get());d&&graphics3D_)d->graphics(graphics3D_->extract(core()));state_=decoder_?decoder_->decode():std::nullopt;elapsed={};}
        if(analysisPlayback||analysis_.drivesFrames())return;
        if (reset) {
            static_cast<void>(core().reset());
            if (decoder_) { decoder_->reset(); }
            clearPlayback();
            elapsed = {};
        }
        if (pause) {
            static_cast<void>(core().paused() ? core().resume() : core().pause());
            audio_.clear();
            clock_.clear();
            sceneDirty_ = true;
            elapsed = {};
        }
        const auto& io = ImGui::GetIO();
        const bool input = focused_ && !io.WantTextInput && !io.WantCaptureKeyboard;
        if (core().paused()) {
            renderAlpha_ = 1.F;
            if (step) { tick(pad_.consume(input, core().systemInformation().controller), StepMode::singleFrame); }
        } else {
            for (auto count = clock_.advance(elapsed); count != 0; --count) { tick(pad_.consume(input, core().systemInformation().controller)); }
            if (display_ == Display::replacement && interpolate_ && renderAlpha_ != clock_.alpha()) { sceneDirty_ = true; }
            renderAlpha_ = clock_.alpha();
        }
    }
    void overlay() {
        if (!show_) { return; }
        renderer_.graphicsControls(scene_);
        ImGui::SetNextWindowPos({16, 16}, ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize({400, 485}, ImGuiCond_FirstUseEver);
        if (ImGui::Begin("Console emulation")) {
            const auto* cart = consoles_.active() ? core().cartridge() : nullptr;
            if (cart) {
                const auto* desc = consoles_.descriptor();
                const auto info = core().systemInformation();
                ImGui::Text("%s %s  |  %s", desc->name.data(), desc->version.data(), info.systemId.data());
                ImGui::Text("%s  |  %s  |  Frame %llu", cart->title.c_str(), core().paused() ? "Paused" : "Running",
                    static_cast<unsigned long long>(std::get<std::uint64_t>(core().frameNumber())));
                ImGui::TextWrapped("SHA-256 %s", cart->sha256.c_str());
                ImGui::Text("%.3f Hz emulation  /  %.0f FPS render", static_cast<double>(info.frameRateNumerator) /
                    info.frameRateDenominator, static_cast<double>(ImGui::GetIO().Framerate));
                ImGui::Text("CPU ms  Step %.2f  Decode %.2f  Scene %.2f  Render %.2f",
                    costs_.emulator, costs_.decoder, costs_.scene, costs_.render);
                if (const auto& native = costs_.native) {
                    ImGui::Text("Core %.3f  Snapshot %.3f  Pixels %.3f  Audio %.3f",
                        native->core, native->snapshot, native->pixels, native->audio + costs_.audio);
                }
                ImGui::Text("Graphics %.3f  World %.3f  Mapping %.3f", costs_.graphics, costs_.profile.world,
                    costs_.profile.mapping + costs_.animationMapping);
                if (const auto regions = core().memoryRegions(); const auto* list = std::get_if<std::span<const MemoryRegion>>(&regions)) {
                    ImGui::Text("Frame snapshot  |  %zu memory regions", list->size());
                }
                if (ImGui::TreeNode("Capabilities")) {
                    constexpr std::array flags{
                        std::pair{Capability::input, "Controller"}, std::pair{Capability::video, "Original video"},
                        std::pair{Capability::audio, "Audio"}, std::pair{Capability::singleStep, "Single step"},
                        std::pair{Capability::workRam, "Work RAM"}, std::pair{Capability::videoRam, "Video memory"},
                        std::pair{Capability::spriteMemory, "Sprite attribute memory"}, std::pair{Capability::ioRegisters, "Graphics registers"},
                        std::pair{Capability::paletteMemory, "Palette RAM"},
                        std::pair{Capability::cartridgeRam, "Cartridge RAM"}, std::pair{Capability::batteryData, "Battery buffer"},
                        std::pair{Capability::saveStates, "Save states"}
                    };
                    for (const auto& [flag, name] : flags) {
                        ImGui::BulletText("%s  |  %s", name, supports(info.capabilities, flag) ? "Available" : "Unavailable");
                    }
                    ImGui::TreePop();
                }
            }
            loadChoices();
            ImGui::InputText("ROM path", path_.data(), path_.size());
            load_ |= ImGui::Button("Load ROM");
            ImGui::SameLine();
            ImGui::BeginDisabled(!cart);
            unload_ |= ImGui::Button("Unload");
            ImGui::SameLine();
            reset_ |= ImGui::Button("Reset");
            ImGui::SameLine();
            const bool paused = cart && core().paused();
            pause_ |= ImGui::Button(paused ? "Resume" : "Pause");
            ImGui::BeginDisabled(!paused);
            ImGui::SameLine();
            step_ |= ImGui::Button("Step");
            ImGui::EndDisabled();
            ImGui::EndDisabled();
            if (!message_.empty()) { ImGui::TextWrapped("%s", message_.c_str()); }
            ImGui::Separator();
            int mode = static_cast<int>(display_);
            if (ImGui::Combo("View", &mode, views.data(), static_cast<int>(views.size()))) { setDisplay(static_cast<Display>(mode)); }
            if (match_ && decoder_) {
                ImGui::Text("Game profile  %s", match_->id.c_str());
                ImGui::TextWrapped("%s", decoder_->diagnostic().data());
                if (state_ && state_->objects.size() >= 2) {
                    const auto player = state_->player ? std::ranges::find(state_->objects,state_->player->object,&ObjectState::id) : state_->objects.end();
                    const auto p = player == state_->objects.end() ? Vec3{} : player->transform.position;
                    const auto enemies = std::ranges::count_if(state_->objects,[](const auto& object){return object.visible&&object.type==ObjectType::enemy;});
                    ImGui::Text("Player %.2f, %.2f, %.2f  |  Enemies %zu  |  Crystals %u", p.x, p.y,p.z,
                        static_cast<std::size_t>(enemies), state_->player ? state_->player->collectibles : 0);
                    if (state_->sourceFrame) { ImGui::Text("ROM tick %llu", static_cast<unsigned long long>(*state_->sourceFrame)); }
                    const auto& position = scene_.camera.eye;
                    ImGui::Text("Camera %.2f, %.2f, %.2f", position.x, position.y, position.z);
                    ImGui::Text("Renderables  %zu sprites  %zu meshes  %zu backgrounds",
                        scene_.sprites.size(), scene_.meshes.size(), scene_.backgrounds.size());
                    if(state_->geometry) {
                        const char* cameras[]{"Original camera","Profile camera","Free debugging camera","Orbit camera"};
                        if(ImGui::Combo("Presentation camera",&cameraOverride_,cameras,4)) {
                            freeCamera_=scene_.camera; sceneDirty_=true;
                        }
                        if(cameraOverride_==2) {
                            sceneDirty_ |= ImGui::DragFloat3("Camera position",&freeCamera_.eye.x,.1F,-100,100);
                            sceneDirty_ |= ImGui::DragFloat3("Look at",&freeCamera_.target.x,.1F,-100,100);
                        }
                        if(cameraOverride_==3) {
                            sceneDirty_ |= ImGui::SliderFloat("Orbit yaw",&orbitYaw_,-3.14159F,3.14159F);
                            sceneDirty_ |= ImGui::SliderFloat("Orbit pitch",&orbitPitch_,-.7F,1.4F);
                            sceneDirty_ |= ImGui::SliderFloat("Orbit radius",&orbitRadius_,2,30);
                        }
                        if(cameraOverride_>=2) { ImGui::TextWrapped("This viewpoint shows captured geometry. Hidden or unsupported effects can be absent."); }
                    }
                }
                profileUi_.selector(profiles_, backendId(), match_->content, cart->sha256);
            } else if (cart) { ImGui::TextUnformatted("Framebuffer mode. No matching game decoder."); }
            ImGui::Checkbox("Game analysis (F9)", &analysis_.visible);
            ImGui::Checkbox("Reconstruction (F10)", &reconstruction_->visible);
            ImGui::Checkbox("Compatibility (F11)", &compatibility_->visible);
            ImGui::Checkbox("Memory", &debug_.memory);
            ImGui::SameLine();
            ImGui::Checkbox("Graphics", &debug_.graphics);
            ImGui::SameLine();
            ImGui::Checkbox("Alignment", &debug_.alignment);
            audio_.panel();
            if (cart) { pad_.panel(core().systemInformation().controller); }
            ImGui::TextUnformatted("F1 Overlay  F6 Reload  F7 View  F8 Graphics");
            ImGui::TextUnformatted("P Pause  . Step  R Reset");
        }
        ImGui::End();
        compatibility_->draw();
        if (state_) { profileUi_.inspector(profiles_, *state_); }
        if (consoles_.active()) { debug_.draw(core(), scene_, state_ ? &*state_ : nullptr); if(core().cartridge())analysis_.draw(core()); if(core().cartridge())reconstruction_->draw(profiles_,state_?&*state_:nullptr,original_,width_,height_); }
    }
    void renderMilliseconds(double value) { costs_.render = value; }
    bool compatibilityPresented() const {return compatibility_->presented();}
    void setDisplay(Display mode) { display_ = mode; sceneDirty_ = true; }
    const ICartridgeBackend& backend() const noexcept { return *consoles_.active(); }
    std::string_view backendId() const noexcept { return consoles_.descriptor()->id; }
    const std::string& message() const noexcept { return message_; }
    std::string decodeDiagnostic() const {return decoder_?std::string(decoder_->diagnostic()):"no decoder";}
    const std::optional<FrameState>& frame() const noexcept { return state_; }
    const FrameCosts& costs() const noexcept { return costs_; }
    TextureId original() const noexcept { return original_; }
    ReconstructionWorkspace& reconstructionWorkspace(){return *reconstruction_;}
    void pollReconstruction(){if(reconstruction_->update(profiles_,state_?&*state_:nullptr,[&]{return reconstructionObservation();},[&](std::string_view id){return select(id);}))sceneDirty_=true;}
    GameAnalysisUi& analysisWorkspace(){return analysis_;}
    void beginAnalysisSearch(){analysis_.beginSearch(core(),[&]{return analysisGraphics();});}
    void refineAnalysisSearch() {
        analysis_.refineSearch(core(), [&] { return analysisGraphics(); });
    }
    analysis::Context analysisContext() const {
        return {std::string(backendId()), std::string(core().systemInformation().systemId), core().cartridge()->sha256,
                std::string(consoles_.descriptor()->version), "default snapshot adapter"};
    }
    std::optional<GraphicsFrameState> rawGraphics() const {
        if (graphicsExtractor_)
            return graphicsExtractor_->extract(core());
        GraphicsFrameState frame;
        frame.number = std::get<std::uint64_t>(core().frameNumber());
        if (core().systemInformation().systemId == "nes-ntsc" || core().systemInformation().systemId == "nes-pal" || core().systemInformation().systemId == "famicom") {
            const auto g=readNesGraphics(core());
            return g?std::optional<GraphicsFrameState>(nesGraphicsFrame(*g)):std::nullopt;
        }

#ifdef MRR_HAS_SAMEBOY
        if (core().systemInformation().systemId == "gameboy" ||
            core().systemInformation().systemId == "gameboy-color") {
            const auto g = readGameBoyGraphics(core());
            if (!g)
                return {};
            frame.nativeWidth = 160;
            frame.nativeHeight = 144;
            frame.patterns.push_back({0, 2, TileEncoding::pairedPlanar, {g->vram.begin(), g->vram.begin() + 4096}});
            for (unsigned i = 0; i < 40; ++i) {
                SpritePrimitive p;
                p.slot = i;
                p.y = int(std::to_integer<unsigned>(g->oam[i * 4])) - 16;
                p.x = int(std::to_integer<unsigned>(g->oam[i * 4 + 1])) - 8;
                p.pattern = std::to_integer<unsigned>(g->oam[i * 4 + 2]);
                p.width = 8;
                p.height = (g->reg(0x40) & 4) ? 16 : 8;
                p.hidden = p.y >= 144 || p.y + int(p.height) <= 0 || p.x >= 160 || p.x + 8 <= 0;
                p.palette = std::to_integer<unsigned>(g->oam[i * 4 + 3]) & 0x10 ? 1 : 0;
                p.priority = std::to_integer<unsigned>(g->oam[i * 4 + 3]) >> 7;
                frame.sprites.push_back(p);
            }
            return frame;
        }
#endif
        return {};
    }
    std::vector<analysis::GraphicsReference> analysisGraphics() const {
        if (state_ && state_->geometry)
            return analysis::references(*state_->geometry);
        if (graphics3D_)
            return analysis::references(*graphics3D_->extract(core()));
        if (const auto frame = rawGraphics())
            return analysis::references(*frame);
        return {};
    }
    reconstruction::Observation reconstructionObservation() const {
        if (const auto raw = rawGraphics())
            return reconstruction::observe2D(analysisContext(), *raw,
                                             state_ && state_->number == raw->number ? &*state_ : nullptr);
        reconstruction::Observation observation;
        observation.context = analysisContext();
        observation.frame = std::get<std::uint64_t>(core().frameNumber());
        if (state_ && state_->number == observation.frame) {
            observation.scene = state_->sceneId.value_or("");
            observation.camera = state_->camera;
            observation.geometry = state_->geometry;
            observation.verifiedObjects = state_->objects;
            if (state_->graphics)
                observation.maps = state_->graphics->tilemaps;
        }
        if (!observation.geometry && graphics3D_)
            observation.geometry = graphics3D_->extract(core());
        return observation;
    }
    void activateAnalysis(const analysis::AuthoringBundle& bundle) {
        // The bundle has already passed staged schema/asset validation. Re-read
        // its exact game ID, then evaluate current RAM before publishing anything.
        const auto authored=profiles_.manager().matchRom(core().systemInformation().systemId,backendId(),core().cartridge()->sha256,bundle.gameId);
        require(authored.has_value(),"Exported authored game profile was not found");
        auto decoder=std::make_unique<analysis::DeclarativeDecoder>(core(),analysisContext(),authored->decoder);if(graphics3D_)decoder->graphics(graphics3D_->extract(core()));auto decoded=decoder->decode();require(decoded.has_value(),decoder->diagnostic());
        require(profiles_.activate(authored->defaultVisual,backendId(),authored->content,core().cartridge()->sha256,authored->id),"Authored visual activation failed");
        decoder_=std::move(decoder);match_=authored;state_=std::move(decoded);previous_.reset();profiles_.active()->advance(*state_,camera());profileUi_.refresh(profiles_.manager());display_=Display::split;sceneDirty_=true;
    }
private:
    ICartridgeBackend& core() noexcept { return *consoles_.active(); }
    const ICartridgeBackend& core() const noexcept { return backend(); }
    void clearContent() {
        geometry_.clear();
        graphicsExtractor_.reset();graphics3D_.reset();analysis_=GameAnalysisUi{};if(reconstruction_)reconstruction_->bind({});
        profiles_.deactivate();
        decoder_.reset();
        match_.reset();
        clearPlayback();
    }
    void loadChoices() {
        if (ImGui::BeginCombo("Backend for next ROM", backendChoice_.empty() ? "Auto" : backendChoice_.c_str())) {
            if (ImGui::Selectable("Auto", backendChoice_.empty())) { backendChoice_.clear(); systemChoice_.clear(); }
            for (const auto& entry : consoles_.available()) {
                if (ImGui::Selectable(entry.name.data(), backendChoice_ == entry.id)) {
                    backendChoice_ = entry.id;
                    systemChoice_.clear();
                }
            }
            ImGui::EndCombo();
        }
        if (ImGui::BeginCombo("System for next ROM", systemChoice_.empty() ? "Auto" : systemChoice_.c_str())) {
            if (ImGui::Selectable("Auto", systemChoice_.empty())) { systemChoice_.clear(); }
            for (const auto& entry : consoles_.available()) {
                if (!backendChoice_.empty() && entry.id != backendChoice_) { continue; }
                for (const auto name : entry.systems) {
                    if (ImGui::Selectable(name.data(), systemChoice_ == name)) { systemChoice_ = name; }
                }
            }
            ImGui::EndCombo();
        }
    }
    struct Burst { GameplayEvent event; double start; };
    CameraState camera() const {
        const auto decoded = state_ && state_->camera ? *state_->camera : CameraState{{0, 2, 12}, {}};
        return profileCamera(decoded);
    }
    CameraState profileCamera(const CameraState& decoded) const {
        if(state_ && state_->geometry) {
            if(cameraOverride_==0) { return decoded; }
            if(cameraOverride_==2) { return freeCamera_; }
            if(cameraOverride_==3) {
                auto camera=decoded;
                camera.eye=camera.target+Vec3{std::sin(orbitYaw_)*std::cos(orbitPitch_),std::sin(orbitPitch_),std::cos(orbitYaw_)*std::cos(orbitPitch_)}*orbitRadius_;
                camera.up={0,1,0};return camera;
            }
        }
        return profiles_.active() ? rig_.resolve(profiles_.active()->profile().camera, decoded, false) : decoded;
    }
    void clearPlayback() {
        sceneDirty_ = true;
        state_.reset();
        previous_.reset();
        textureFrame_.reset();
        effects_.clear();
        lastEvent_ = 0;
        clock_.clear();
        renderAlpha_ = 1.F;
        costs_ = {};
        audio_.clear();
        pad_.clear();
        debug_.reset();
        if (profiles_.active()) { profiles_.active()->reset(); }
    }
    void appendEffects(const ProfilePresentation& active) {
        if (!atlas_ || !atlasTexture_) { return; }
        const auto now = state_->simulationSeconds;
        std::erase_if(effects_, [&](const Burst& item) { return now - item.start >= 2; });
        for (const auto& item : effects_) {
            const auto& appearance = active.effect(item.event.type);
            const auto age = static_cast<float>(now - item.start);
            if (!appearance.enabled || age >= appearance.duration) { continue; }
            const float t = age / appearance.duration;
            SpriteInstance glow;
            glow.texture = atlasTexture_;
            glow.uv = atlas_->uv(animationFrame(atlas_->actors.at("groundShadow").clips.at("shadow"), 0, 0));
            glow.position = item.event.position + Vec3{0, .3F + t * .25F, .25F};
            const float size = (.25F + t) * appearance.size;
            glow.size = {size, size};
            glow.pivot = {.5F, .5F};
            glow.billboard = Billboard::screenFacing;
            glow.style = {SpriteFilter::linear, SpriteBlend::alpha, false, 0};
            const auto color = appearance.color.value_or(Vec3{1, .76F, .32F});
            glow.tint = {color.x, color.y, color.z, .9F * (1 - t)};
            scene_.sprites.push_back(glow);
        }
    }
    CartridgeSession consoles_{consoleBackends()};
    std::unique_ptr<IGameStateDecoder> decoder_;
    std::optional<RomGameProfile> match_;
    ProfileRuntime profiles_;
    ProfileUi profileUi_;
    GameAnalysisUi analysis_;
    std::unique_ptr<ReconstructionWorkspace> reconstruction_;
    std::unique_ptr<CompatibilityWorkspace> compatibility_;
    std::unique_ptr<IGraphicsExtractor> graphicsExtractor_;
    std::unique_ptr<IGraphics3DExtractor> graphics3D_;
    IRenderer& renderer_;
    GeometryPresentation geometry_;
    const SpriteAtlas* atlas_;
    TextureId atlasTexture_{}, original_{};
    unsigned width_{}, height_{};
    std::optional<std::uint64_t> textureFrame_;
    std::optional<FrameState> state_, previous_;
    CameraRig rig_;
    RenderScene scene_;
    std::vector<Burst> effects_;
    std::uint64_t lastEvent_{};
    FixedStep clock_{1, 1};
    ConsoleAudio audio_;
    ConsolePad pad_;
    ConsoleDebugUi debug_;
    FrameCosts costs_;
    std::string requestedGame_, backendChoice_, systemChoice_, message_;
    std::filesystem::path firmwareRoot_;
    std::array<char, 4096> path_{};
    Display display_ = Display::original;
    float renderAlpha_ = 1.F;
    bool interpolate_{};
    int cameraOverride_{};
    CameraState freeCamera_{};
    float orbitYaw_{},orbitPitch_=.5F,orbitRadius_=16;
    bool focused_ = true, show_ = true, sceneDirty_ = true, load_{}, unload_{}, reset_{}, pause_{}, step_{};
};

int analysisGpuSmoke(ConsoleSession& session,IRenderer& renderer,const std::filesystem::path& root){
    using namespace analysis;
    auto& workspace=session.analysisWorkspace();workspace.visible=true;
    for(unsigned i=0;i<80;++i)session.tick({});
    // The initial search receives no telemetry offsets or compiled decoder data.
    workspace.spec={"cpu-ram",0,2048,1,{},0};workspace.query={};workspace.action=Action::still;session.beginAnalysisSearch();while(!workspace.search.advance(4096)){}
    for(const auto action:{Action::right,Action::left,Action::still,Action::right,Action::left,Action::still}){
        InputState input;input.right=action==Action::right;input.left=action==Action::left;
        if(action==Action::still){for(unsigned i=0;i<8;++i)session.tick(input);workspace.action=Action::custom;workspace.query={};session.refineAnalysisSearch();while(!workspace.search.advance(4096)){};}
        for(unsigned i=0;i<8;++i)session.tick(input);workspace.action=action;workspace.query={action==Action::right?Predicate::increased:action==Action::left?Predicate::decreased:Predicate::unchanged};session.refineAnalysisSearch();while(!workspace.search.advance(4096)){}
    }
    workspace.candidates=rank(workspace.search,workspace.experiment,Meaning::horizontal);
    std::cout<<"Blind full-RAM horizontal search: "<<workspace.candidates.size()<<" candidates before independent oracle\n";
    const auto selected=std::ranges::find(workspace.candidates,0x309,&Candidate::offset);require(selected!=workspace.candidates.end(),"Blind player X discovery lost the oracle");auto x=*selected;
    // A separate blind jumping experiment discovers Y before the oracle read.
    workspace.query={};workspace.action=Action::still;session.beginAnalysisSearch();while(!workspace.search.advance(4096)){}
    for(unsigned trial=0;trial<2;++trial){for(unsigned i=0;i<8;++i)session.tick({.primary=true});workspace.action=Action::jump;workspace.query={Predicate::changed};session.refineAnalysisSearch();while(!workspace.search.advance(4096)){}
        for(unsigned i=0;i<64;++i)session.tick({});workspace.action=Action::land;workspace.query={Predicate::baselineEqual};session.refineAnalysisSearch();while(!workspace.search.advance(4096)){};}
    auto ys=rank(workspace.search,workspace.experiment,Meaning::vertical);const auto yFound=std::ranges::find(ys,0x30a,&Candidate::offset);require(yFound!=ys.end(),"Blind player Y discovery lost oracle");auto y=*yFound;
    review(x,Review::userVerified,"After blind scan: held-out OAM x + scroll + 4 equals candidate");review(y,Review::userVerified,"After blind jumping trials: OAM y + 8 equals candidate");
    ObjectTracker tracker;std::vector<Association> associations;std::vector<AnimationTransition> timeline;std::vector<AlignmentSample> heldOutX;
    Selection selection{"cpu-ram",0,2048,0};std::array<std::byte,2048> before{},after{};
    Candidate enemyX=x,enemyY=y,scroll=x,playerAction=x,enemyAction=x;enemyX.offset=0x313;enemyY.offset=0x314;scroll.offset=0x318;playerAction.offset=0x30e;enemyAction.offset=0x317;
    // Enemy discovery starts with rendered OAM position and exact-value RAM
    // search. The known map is consulted only after this independent search.
    auto initial=std::make_shared<Snapshot>(capture(session.backend(),session.analysisContext(),std::span(&selection,1)));const auto g=readNesGraphics(session.backend());require(g.has_value(),"Missing NES graphics");const auto enemy=g->sprite(1);require(enemy.has_value(),"Missing enemy sprite");const auto cameraValue=interpret(initial->view("cpu-ram",scroll.offset,1,0),{});require(cameraValue.has_value(),"Missing camera");
    MemorySearch enemySearch;enemySearch.begin(initial,{"cpu-ram",0,2048,1,{},0},{Predicate::equal,Value{std::uint64_t(enemy->x+number(*cameraValue).value_or(0)+4)}});while(!enemySearch.advance(4096)){};require(std::ranges::find(enemySearch.offsets(),enemyX.offset)!=enemySearch.offsets().end(),"Rendered enemy coordinate absent from RAM survivors");
    for(auto* candidate:{&enemyX,&enemyY,&scroll,&playerAction,&enemyAction})review(*candidate,Review::userVerified,"Independent homebrew oracle and held-out hardware alignment after candidate search");
    for(unsigned i=0;i<36;++i){session.tick({.right=i<16});const auto snap=capture(session.backend(),session.analysisContext(),std::span(&selection,1));const auto graphics=readNesGraphics(session.backend());require(graphics.has_value(),"Missing held-out PPU observation");const auto pilot=graphics->sprite(0),patrol=graphics->sprite(1);require(pilot&&patrol,"Missing held-out sprites");const auto value=[&](const Candidate& c){return number(*interpret(snap.view(c.region.id,c.offset,1,0),c.encoding)).value();};
        require(value(x)==pilot->x+value(scroll)+4&&value(y)==pilot->y+8,"Player candidate failed held-out alignment");heldOutX.push_back({std::make_shared<Snapshot>(snap),std::uint64_t(pilot->x+value(scroll)+4),"Held-out NES OAM + scroll + authored anchor"});require(value(enemyX)==patrol->x+value(scroll)+4&&value(enemyY)==patrol->y+8,"Enemy candidate failed held-out alignment");
        const std::array observations{ObjectObservation{2,"RAM enemy","sprite", "enemy",{float(patrol->x),float(patrol->y),0},CoordinateSpace::screen,Review::userVerified,true}};tracker.update(snap.frame,observations,16);associations=associate(tracker.tracks(),session.analysisGraphics(),CoordinateSpace::screen,1);require(!associations.empty()&&!associations.front().graphics.empty()&&!associations.front().ambiguous,"Enemy graphics association ambiguous");
        timeline.push_back({snap.frame,valueText(*interpret(snap.view("cpu-ram",enemyAction.offset,1,0),{})),std::to_string(patrol->tile),"held-out patrol"});
    }
    require(validateAlignment(x,heldOutX).passed,"Automatic held-out numeric alignment failed");
    const auto pattern=analyzeAnimation(timeline);require(!pattern.transitions.empty(),"No real enemy animation observations");
    DecoderProgram program;program.scene="analysis-signal-yard";program.complete=true;
    const auto world=[&](Candidate c,bool vertical){c.encoding.scale=vertical?-1.0/16:1.0/16;c.encoding.bias=vertical?12.5:0;return mapping(c);};
    ObjectRule pilot;pilot.name="pilot";pilot.id=1;pilot.type=ObjectType::player;pilot.actor=ActorKind::player;pilot.review=Review::userVerified;pilot.evidence="Blind X/Y candidates then independent held-out OAM alignment";pilot.fields={{"x",world(x,false)},{"y",world(y,true)},{"action",mapping(playerAction)}};
    pilot.animations={{{{"action",ConditionOp::equal,std::uint64_t(1)}},"walk",ActorAction::walk,1,8,true,false}};
    auto patrol=pilot;patrol.name="patrol";patrol.id=2;patrol.type=ObjectType::enemy;patrol.actor=ActorKind::patrol;patrol.evidence="Rendered sprite exact-value scan then 36 held-out position checks";patrol.fields={{"x",world(enemyX,false)},{"y",world(enemyY,true)},{"action",mapping(enemyAction)}};
    program.objects={pilot,patrol};auto camera=mapping(scroll);camera.encoding.scale=1.0/16;camera.encoding.bias=8;program.camera.fields={{"eyeX",camera},{"targetX",camera},{"eyeY",constant(5)},{"targetY",constant(5)},{"eyeZ",constant(21)},{"targetZ",constant(0)},{"orthoHeight",constant(15)}};
    workspace.draft=program;const auto bundle=authorProfile(program,session.analysisContext(),"m11-authored-signal-yard","Blind discovery authoring acceptance","sprite",256,240);
    const auto frameBefore=session.backend().frameNumber();require(success(session.backend().readMemory("cpu-ram",0,before)),"Cannot capture authoritative RAM");exportProfile(root,bundle);session.activateAnalysis(bundle);require(session.backend().frameNumber()==frameBefore&&success(session.backend().readMemory("cpu-ram",0,after))&&before==after,"Profile authoring changed authoritative gameplay");
    require(session.frame()&&session.frame()->objects.size()==2,"Authored decoder did not publish player/enemy");const auto position=session.frame()->objects.front().transform.position;
    RgbaImage image;for(unsigned tab=0;tab<8;++tab){workspace.selectTab(tab);for(unsigned i=0;i<2;++i)require(renderer.render(session.scene(),[&]{session.overlay();},&image),"Authored Vulkan analysis panel render failed");}require(session.scene().sprites.size()>=2&&session.scene().sourceView,"Authored comparison omitted replacement or original framebuffer");
    require(renderer.render(session.scene(),{},&image),"Clean authored Vulkan capture failed");
    const auto output=root.parent_path()/"m11-authoring.ppm";std::ofstream file(output,std::ios::binary);file<<"P6\n"<<image.width<<' '<<image.height<<"\n255\n";for(std::size_t i=0;i<image.rgba.size();i+=4)file.write(reinterpret_cast<const char*>(image.rgba.data()+i),3);
    for(unsigned i=0;i<8;++i)session.tick({.right=true});require(session.frame()&&session.frame()->objects.front().transform.position.x>position.x,"Original emulator input no longer drives authored replacement");
    const auto activeFrame=session.frame()->number;auto invalid=bundle;invalid.gameId="missing-profile";bool rejected=false;try{session.activateAnalysis(invalid);}catch(const std::exception&){rejected=true;}require(rejected&&session.frame()&&session.frame()->number==activeFrame,"Failed activation did not preserve last valid scene");
    std::cout<<"M11 Vulkan acceptance passed: blind X/Y, held-out alignment, enemy+graphics, real animation timeline, asset assignment, schema export/reload, live activation and emulator input authority.\nProfiles: "<<root<<"\nCapture: "<<output<<'\n';return 0;
}

void reconstructionCapture(IRenderer &renderer, const RenderScene &scene, const std::filesystem::path &path) {
    RgbaImage image;
    require(renderer.render(scene, {}, &image), "Reconstruction Vulkan readback failed");
    std::ofstream out(path, std::ios::binary);
    out << "P6\n" << image.width << ' ' << image.height << "\n255\n";
    for (std::size_t i = 0; i < image.rgba.size(); i += 4)
        out.write(reinterpret_cast<const char *>(image.rgba.data() + i), 3);
}
int reconstructionGpuSmoke(ConsoleSession &session, IRenderer &renderer, const std::filesystem::path &root,
                           std::string_view scenario) {
    using namespace reconstruction;
    using Json = nlohmann::json;
    const bool twoD = scenario == "2d" || scenario == "reuse";
    auto &workspace = session.reconstructionWorkspace();
    workspace.visible = true;
    std::optional<RgbaImage> acceptanceCapture;
    for (unsigned i = 0; i < 80; ++i)
        session.tick({});
    require(session.frame().has_value(), "Original reconstruction fixture did not decode");
    workspace.analyze();
    for (unsigned attempt = 0; workspace.running() && attempt < 2000; ++attempt) {
        session.pollReconstruction();
        SDL_Delay(1);
    }
    require(!workspace.running(), "Owned-snapshot analysis timed out");
    session.pollReconstruction();
    RulePack pack;
    pack.id = "original-stone-remaster";
    pack.author = "ModernRetro3dRenderer contributors";
    EnvironmentRule ground;
    ground.id = "reviewed-ground";
    ground.category = TileCategory::ground;
    ground.tiles = {1};
    ground.depth = 2.5F;
    ground.color = {.25F, .45F, .55F};
    ground.evidence.context = session.analysisContext();
    ground.evidence.author = "Original fixture reviewer";
    ground.evidence.notes =
        "Accepted after blind tile-neighborhood proposal, then compared with original contact and layout observations";
    ground.evidence.status = Status::accepted;
    pack.rules = {ground};
    auto platform = ground;
    platform.id = "reviewed-platform";
    platform.category = TileCategory::platform;
    platform.tiles = {2};
    platform.thickness = .25F;
    platform.color = {.6F, .4F, .2F};
    pack.rules.push_back(platform);
    if (twoD) {
        unsigned composites{};
        for (const auto &group : workspace.groups())
            if (group.members.size() == 4)
                ++composites;
        require(composites == 2, "Real composite sprite grouping did not identify both original actors");
        const auto proposed = classifyTiles(session.reconstructionObservation());
        const auto groundCandidate = std::ranges::find(proposed, 1U, &TileClassification::tile),
                   platformCandidate = std::ranges::find(proposed, 2U, &TileClassification::tile);
        require(groundCandidate != proposed.end() && groundCandidate->category == TileCategory::ground,
                "Ground proposal disagreed with later oracle");
        require(platformCandidate != proposed.end() && platformCandidate->category == TileCategory::platform,
                "Platform proposal disagreed with later oracle");
        workspace.project.rules = pack;
    } else
        require(!workspace.clusters().empty(), "Real 3D geometry clustering returned no source components");
    // Load an original authorized mesh-pose source, then bake through the same
    // background authoring path used by the interactive workspace.
    const auto modelPath = "assets/reconstruction/original-robot.model.json";
    analysis::writeLocalJson(root, modelPath, serializeModel(originalRobotModel()));
    workspace.model = parseModel(analysis::readLocalJson(root / modelPath, 4 * 1024 * 1024));
    workspace.bakeSettings.directions = 8;
    workspace.bakeSettings.frames = 2;
    workspace.bakeSettings.resolution = 48;
    workspace.bake();
    for (unsigned attempt = 0; workspace.running() && attempt < 5000; ++attempt) {
        session.pollReconstruction();
        SDL_Delay(1);
    }
    require(!workspace.running(), "Directional sprite bake timed out");
    session.pollReconstruction();
    require(workspace.baked().has_value(), workspace.message);
    const auto &baked = *workspace.baked();
    exportSprites(root, "assets/reconstruction/generated-robot", baked);
    AssetMetadata robot;
    robot.id = workspace.model.id;
    robot.kind = AssetKind::atlas;
    robot.file = "assets/reconstruction/generated-robot.json";
    robot.actor = workspace.model.id;
    robot.author = workspace.model.author;
    robot.license = workspace.model.license;
    robot.source = modelPath;
    robot.animations = {"idle", "walk", "attack"};
    robot.directions = 8;
    robot.dimensions = {baked.atlas.actors.begin()->second.size.x, baked.atlas.actors.begin()->second.size.y, 0};
    robot.tags = {"player", "enemy", "robot"};
    robot.verifiedType = ObjectType::player;
    workspace.project.library.add(robot, root);
    AssetMetadata stone;
    stone.id = "original-stone-module";
    stone.kind = AssetKind::environment;
    stone.author = "Project";
    stone.license = "MIT";
    stone.source = "builtin:box";
    stone.tags = {"ground", "platform", "environment"};
    workspace.project.library.add(stone);
    MatchSource groundSource;
    groundSource.key = "tile/0/1";
    groundSource.desired = AssetKind::environment;
    groundSource.tags = {"ground"};
    const auto modules = matchAssets(groundSource, workspace.project.library);
    require(!modules.empty() && modules[0].asset == stone.id, "Environment module suggestion unavailable");
    std::vector<MatchSource> sources;
    for (const auto &object : session.frame()->objects)
        if (object.id && (object.type == ObjectType::player || (twoD && object.type == ObjectType::enemy))) {
            MatchSource source;
            source.key = "object/" + std::to_string(*object.id);
            source.desired = AssetKind::sprite;
            source.verifiedType = object.type;
            source.tags = {object.type == ObjectType::player ? "player" : "enemy"};
            source.animations = {"idle", "walk"};
            source.directions = 8;
            source.evidence.context = session.analysisContext();
            source.evidence.first = source.evidence.last = session.frame()->number;
            source.evidence.method =
                "explicit post-candidate review against original decoded object and hardware graphics";
            source.evidence.graphics = {twoD ? "reviewed composite OAM group"
                                             : "verified current native object geometry"};
            if (object.actor)
                source.anchorOffset.y = object.actor->bounds.min.y - object.transform.position.y;
            const auto suggestions = matchAssets(source, workspace.project.library);
            require(!suggestions.empty() && suggestions.front().asset == robot.id,
                    "Original character replacement was not suggested");
            workspace.project.review.set(
                {source.key, robot.id, "", "walk", "",
                 "Reviewed source identity, available clips, native bounds and replacement feet anchor",
                 "Acceptance reviewer", Status::accepted, Priority::verifiedUser, true});
            sources.push_back(source);
        }
    const std::string baseId = twoD                ? "m12-composite-source"
                               : scenario == "n64" ? "n64-original-geometry"
                                                   : "ps1-original-geometry";
    const auto base = analysis::readLocalJson(root / "visuals" / (baseId + ".json"));
    const auto baseJson = Json::parse(base);
    const auto gameId = baseJson.at("game").get<std::string>();
    const auto packPath = "assets/reconstruction/original-stone.rules.json";
    if (twoD)
        analysis::writeLocalJson(root, packPath, serializeRulePack(pack));
    const auto profileBegin = Clock::now();
    auto generated = generateProfile(base, "m12-reviewed-remaster", sources, workspace.project.library,
                                     workspace.project.review, twoD ? packPath : "");
    auto visual = Json::parse(generated.json);
    if (twoD) {
        visual["rendering"]["world"] = "mapped";
        visual["camera"]["projection"] = "perspective";
        visual["camera"]["offset"] = Json::array({0, 2, 2});
    }
    visual["pixels"]["lowResolution"] = !twoD;
    visual["pixels"]["resolution"] = Json::array({320, 240});
    generated.json = visual.dump(2);
    auto game = Json::parse(analysis::readLocalJson(root / "games" / (gameId + ".json")));
    game["defaultVisual"] = "m12-reviewed-remaster";
    analysis::AuthoringBundle bundle{game.dump(2), generated.json, gameId};
    const auto region = twoD ? "cpu-ram" : scenario == "n64" ? "rdram" : "cpu-ram";
    std::vector<std::byte> before(twoD                ? 2048
                                  : scenario == "n64" ? 4 * 1024 * 1024
                                                      : 2 * 1024 * 1024),
        after(before.size());
    require(success(session.backend().readMemory(region, 0, before)), "Authoritative memory snapshot unavailable");
    const auto beforeFrame = session.backend().frameNumber();
    analysis::exportProfile(root, bundle);
    require(session.select("m12-reviewed-remaster"), session.message());
    session.setDisplay(Display::split);
    require(session.backend().frameNumber() == beforeFrame && success(session.backend().readMemory(region, 0, after)) &&
                before == after,
            "Profile generation/reload changed emulated gameplay");
    const auto profileMs = milliseconds(profileBegin);
    require(!session.scene().sprites.empty(), "Generated atlas was not used by existing sprite renderer");
    if (twoD) {
        SceneReconstructor engine;
        const auto environment = engine.update(session.reconstructionObservation(), pack);
        require(environment.modules.size() >= 2, "Reviewed ground/platform scene generation failed");
        const auto floor =
            std::ranges::find_if(environment.modules, [](const auto &m) { return m.category == TileCategory::ground; });
        const auto deck = std::ranges::find_if(environment.modules,
                                               [](const auto &m) { return m.category == TileCategory::platform; });
        require(floor != environment.modules.end() && deck != environment.modules.end(), "Missing generated surfaces");
        require(std::abs(floor->transform.position.y + floor->transform.scale.y * .5F) < .001F,
                "Generated floor misses original collision plane");
        require(std::abs(deck->transform.position.y + deck->transform.scale.y * .5F - 2) < .001F,
                "Generated platform misses original deck plane");
        bool landed{}, scrolled{};
        unsigned reused{};
        for (unsigned i = 0; i < 64; ++i) {
            session.tick({.right = true, .primary = i == 24});
            require(session.frame().has_value(), "Emulator stopped owning reconstructed gameplay");
            const auto &player = session.frame()->objects.front();
            landed |= player.actor && player.actor->grounded && std::abs(player.transform.position.y - 2) < .001F;
            scrolled |= session.frame()->camera && session.frame()->camera->target.x > 8;
            const auto &update = engine.update(session.reconstructionObservation(), pack);
            reused += update.reused;
            if (i % 8 == 0)
                require(renderer.render(session.scene(), {}), "Live reconstructed 2D game failed to render");
        }
        require(landed && scrolled && reused > 50, "Original landing/scrolling or incremental module reuse failed");
        std::cout << "M12 A: native composites 2/2, ground/platform proposals 2/2, reviewed environment "
                  << environment.modules.size()
                  << " modules; floor/deck alignment <0.001 world units; original deck landing and scrolling verified; "
                     "cached layer updates "
                  << reused << "\n";
        if (scenario == "reuse") {
            const auto homebrew = demoAtlasPath().parent_path().parent_path() / "homebrew";
            require(session.load(homebrew / "relay.sms"), session.message());
            for (unsigned i = 0; i < 80; ++i)
                session.tick({});
            require(session.frame().has_value(), "Held-out SMS scene unavailable");
            const auto second = engine.update(session.reconstructionObservation(), pack);
            require(!second.modules.empty() && second.unknown > 0 && second.rebuilt > 0,
                    "Portable pack failed to expose held-out matches/mismatches");
            auto smsBase = analysis::readLocalJson(root / "visuals/signal-relay-sms-hybrid.json");
            auto reusedVisual = generateProfile(smsBase, "m12-reused-stone", {}, workspace.project.library,
                                                workspace.project.review, packPath);
            auto smsGame = Json::parse(analysis::readLocalJson(root / "games/signal-relay-sms.json"));
            smsGame["defaultVisual"] = "m12-reused-stone";
            analysis::exportProfile(root, {smsGame.dump(2), reusedVisual.json, "signal-relay-sms"});
            require(session.select("m12-reused-stone"), session.message());
            session.setDisplay(Display::split);
            require(renderer.render(session.scene(), {}), "Held-out reusable reconstruction failed Vulkan rendering");
            std::cout << "M12 C: same reviewed rule pack on real SMS: " << second.modules.size() << " modules, "
                      << second.unknown << " unmatched cells explicitly reported\n";
        }
    } else {
        const auto player =
            std::ranges::find_if(session.frame()->objects, [](const auto &o) { return o.type == ObjectType::player; });
        require(player != session.frame()->objects.end() && player->id, "Verified 3D character unavailable");
        const auto id = *player->id;
        const auto initial = player->transform.position;
        const auto presentationProbe = session.scene();
        const auto probeScene = presentationProbe;
        require(probeScene.meshes.size() >= 7, "Original 3D environment geometry was not retained");
        auto noActor = probeScene;
        std::erase_if(noActor.sprites, [&](const auto &sprite) { return sprite.source == id; });
        RgbaImage visible, without;
        require(renderer.render(probeScene, {}, &visible) && renderer.render(noActor, {}, &without),
                "Sprite readback comparison failed");
        const auto differing = [](const RgbaImage &a, const RgbaImage &b) {
            require(a.rgba.size() == b.rgba.size(), "Readback dimensions changed");
            unsigned count{};
            for (std::size_t i = 0; i < a.rgba.size(); i += 4)
                if (a.rgba[i] != b.rgba[i] || a.rgba[i + 1] != b.rgba[i + 1] || a.rgba[i + 2] != b.rgba[i + 2])
                    ++count;
            return count;
        };
        const auto visiblePixels = differing(visible, without);
        acceptanceCapture = visible;
        auto noEnvironment = probeScene;
        noEnvironment.meshes.clear();
        RgbaImage environmentAbsent;
        require(renderer.render(noEnvironment, {}, &environmentAbsent), "Environment readback failed");
        require(differing(visible, environmentAbsent) > 1000,
                "Preserved native environment did not contribute visible pixels");
        require(visiblePixels > 8, "Baked character did not contribute visible pixels");
        const auto ray = probeScene.camera.eye - initial;
        const auto size = std::sqrt(dot(ray, ray)) * .6F;
        MeshInstance occluder{Primitive::box, {initial + ray * .45F, {}, {size, size, size}}, Material{{1, 0, 1}}};
        occluder.material.lighting = 0;
        auto covered = probeScene, coveredWithout = noActor;
        covered.meshes.push_back(occluder);
        coveredWithout.meshes.push_back(occluder);
        RgbaImage coverA, coverB;
        require(renderer.render(covered, {}, &coverA) && renderer.render(coveredWithout, {}, &coverB),
                "Depth fixture render failed");
        const auto leaked = differing(coverA, coverB);
        require(leaked <= 8, "Baked sprite ignored foreground depth occlusion");
        float maximumY = initial.y;
        std::set<unsigned> directions;
        unsigned fallbackFrames{};
        for (unsigned i = 0; i < 56; ++i) {
            InputState input;
            if (i < 16) {
                input.right = true;
                input.up = true;
                input.analogX = .65F;
                input.analogY = .35F;
                input.primary = i >= 1 && i < 6;
            } else if (scenario == "n64")
                input.cameraRight = true;
            else
                input.shoulderR = true;
            session.tick(input);
            if (!session.frame()) {
                const auto &fallback = session.scene();
                require(fallback.sourceView && fallback.sourceView->mode == SourceViewMode::original,
                        "Unsupported native graphics were incorrectly promoted to a reconstructed world");
                ++fallbackFrames;
                require(renderer.render(fallback, {}), "Native-source fallback failed");
                continue;
            }
            const auto &current =
                *std::ranges::find(session.frame()->objects, std::optional<ObjectId>(id), &ObjectState::id);
            maximumY = std::max(maximumY, current.transform.position.y);
            const auto &scene = session.scene();
            const auto sprite = std::ranges::find(scene.sprites, std::optional<ObjectId>(id), &SpriteInstance::source);
            require(sprite != scene.sprites.end(), "Baked sprite character disappeared");
            require(current.actor && std::abs(sprite->position.y - current.actor->bounds.min.y) < .01F,
                    "Baked feet anchor does not match native character bounds");
            directions.insert(selectDirection(
                viewAngle(scene.camera, sprite->position, current.transform.rotation.y).value_or(0), 8, 0));
            require(std::ranges::none_of(scene.meshes, [&](const auto &m) { return m.source == id; }),
                    "Original character mesh was not replaced");
            if (i % 8 == 0)
                require(renderer.render(scene, {}), "Roaming retro sprite scene failed Vulkan rendering");
        }
        for (unsigned retry = 0; !session.frame() && retry < 32; ++retry)
            session.tick({});
        require(session.frame().has_value(), "No verified 3D frame returned after source fallback");
        const auto final = *std::ranges::find(session.frame()->objects, std::optional<ObjectId>(id), &ObjectState::id);
        std::cout << "3D movement probe: initial " << initial.x << "," << initial.y << "," << initial.z << " final "
                  << final.transform.position.x << "," << final.transform.position.y << ","
                  << final.transform.position.z << " maxY " << maximumY << " directions " << directions.size()
                  << " fallback " << fallbackFrames << std::endl;
        require(final.transform.position.x != initial.x && final.transform.position.z != initial.z &&
                    maximumY > initial.y + .05F && directions.size() > 1,
                "Original full-axis movement/jump/camera direction behavior was not preserved");
        std::cout << "M12 B " << scenario << ": preserved native environment and X/Y/Z motion; " << directions.size()
                  << " direction bins; visible character pixels " << visiblePixels << ", foreground-occluded residual "
                  << leaked << "; native bounds grounding verified; source fallback frames " << fallbackFrames << "\n";
    }
    for (unsigned tab = 0; tab < 6; ++tab) {
        workspace.selectTab(tab);
        for (unsigned i = 0; i < 2; ++i)
            require(renderer.render(session.scene(), [&] { session.overlay(); }),
                    "Reconstruction workspace panel failed to render");
    }
    const auto capture = root.parent_path() / ("m12-" + std::string(scenario) + ".ppm");
    if (acceptanceCapture) {
        std::ofstream out(capture, std::ios::binary);
        out << "P6\n" << acceptanceCapture->width << ' ' << acceptanceCapture->height << "\n255\n";
        for (std::size_t i = 0; i < acceptanceCapture->rgba.size(); i += 4)
            out.write(reinterpret_cast<const char *>(acceptanceCapture->rgba.data() + i), 3);
    } else
        reconstructionCapture(renderer, session.scene(), capture);
    std::cout << "M12 profile generation/export/reload ms " << profileMs << "; baking ms " << baked.milliseconds
              << "; atlas bytes " << baked.image.rgba.size() << "\nEvidence " << root << "\nCapture " << capture
              << '\n';
    return 0;
}

int n64GpuSmoke(ConsoleSession &session, IRenderer &renderer) {
    for (unsigned i = 0; i < 64 && !session.frame(); ++i) { session.tick({}); }
    require(session.frame().has_value(), "N64 demo decoder never reached a verified frame");
    std::array<std::byte,1024> before{}, after{};
    require(success(session.backend().readMemory("rdram",4096,before)), "N64 telemetry unavailable");
    for (const auto profile : {"n64-original-geometry", "n64-debug-geometry", "n64-meshes", "n64-sprites", "n64-hybrid"}) {
        const bool selected=session.select(profile);
        require(selected, session.message()); session.setDisplay(Display::split);
        const auto& scene = session.scene();
        require(!scene.meshes.empty() && scene.sourceView, "N64 comparison scene missing source geometry or framebuffer");
        if (std::string_view(profile) == "n64-sprites") { require(scene.sprites.size() >= 3, "Directional sprite replacement missing"); }
        require(success(session.backend().readMemory("rdram",4096,after)) && before == after, "Visual profile changed N64 gameplay");
        RgbaImage capture;
        require(renderer.render(scene, {}, &capture), "N64 Vulkan comparison render failed");
        const auto path = std::filesystem::path("out") / (std::string(profile) + ".ppm");
        std::filesystem::create_directories(path.parent_path());
        std::ofstream file(path, std::ios::binary); file << "P6\n" << capture.width << ' ' << capture.height << "\n255\n";
        for (std::size_t i=0;i<capture.rgba.size();i+=4) { file.write(reinterpret_cast<const char*>(capture.rgba.data()+i),3); }
        std::cout << profile << ": meshes " << scene.meshes.size() << ", sprites " << scene.sprites.size() << '\n';
    }
    SDL_Event diagnostics{};diagnostics.type=SDL_EVENT_KEY_DOWN;diagnostics.key.scancode=SDL_SCANCODE_F8;
    static_cast<void>(session.keyboard(diagnostics));
    RgbaImage diagnosticImage;
    for(unsigned i=0;i<3;++i)require(renderer.render(session.scene(),[&]{session.overlay();},&diagnosticImage),"N64 capture diagnostics did not render");
    {
        std::ofstream file("out/n64-diagnostics.ppm",std::ios::binary);
        file<<"P6\n"<<diagnosticImage.width<<' '<<diagnosticImage.height<<"\n255\n";
        for(std::size_t i=0;i<diagnosticImage.rgba.size();i+=4)file.write(reinterpret_cast<const char*>(diagnosticImage.rgba.data()+i),3);
    }
    for(unsigned i=0;i<2;++i)require(renderer.render(session.scene(),{}),"N64 unpaced benchmark warm-up failed");
    double step{},snapshot{},pixels{},decode{},extraction{},sceneCost{},renderCost{},gpu{},rspCapture{},rdpCapture{},textureCost{};
    double frameMin=100000,frameMax{};unsigned gpuSamples{};std::uint64_t targetBytes{};
    for (unsigned i=0;i<80;++i) {
        session.tick({.primary=i==3,.analogX=.5F,.analogY=.2F,.cameraRight=i>15&&i<25});
        require(session.frame().has_value(), "N64 geometry lost frame association during movement");
        const auto& scene=session.scene();const auto renderBegin=Clock::now();
        require(renderer.render(scene,{}), "N64 animated frame failed");
        renderCost+=milliseconds(renderBegin);
        const auto& costs=session.costs();decode+=costs.decoder;extraction+=costs.graphics;sceneCost+=costs.scene;
        if(costs.native){step+=costs.native->core;snapshot+=costs.native->snapshot;pixels+=costs.native->pixels;rspCapture+=costs.native->captureRsp;rdpCapture+=costs.native->captureRdp;}
        if(session.frame()->geometry)textureCost+=session.frame()->geometry->textureMilliseconds;
        const auto total=costs.emulator+costs.graphics+costs.decoder+costs.scene+milliseconds(renderBegin);
        frameMin=std::min(frameMin,total);frameMax=std::max(frameMax,total);
        targetBytes=std::max(targetBytes,renderer.renderTimings().targetBytes);
        if(const auto time=renderer.gpuFrameMilliseconds()){gpu+=*time;++gpuSamples;}
    }
    std::cout<<"N64 CPU ms/frame: native "<<step/80<<", snapshot "<<snapshot/80<<", video copy "<<pixels/80
        <<", extraction "<<extraction/80<<", semantic decode "<<decode/80<<", scene "<<sceneCost/80<<", render "<<renderCost/80
        <<"; GPU ms "<<(gpuSamples?gpu/gpuSamples:0)<<"; source resources reused\n";
    std::cout<<"N64 observer ms/frame: RSP "<<rspCapture/80<<", RDP "<<rdpCapture/80<<", texture conversion "<<textureCost/80
        <<"; CPU frame range "<<frameMin<<".."<<frameMax<<" ms; application render targets "<<targetBytes<<" bytes\n";
    std::cout << "N64 real ROM, capture and Vulkan replacement smoke passed\n";
    return 0;
}
int ps1GpuSmoke(ConsoleSession& session, IRenderer& renderer) {
    for (unsigned i = 0; i < 64 && !session.frame(); ++i) { session.tick({}); }
    require(session.frame().has_value(), "PS1 demo decoder never reached a verified frame");
    std::array<std::byte,1024> before{}, after{};
    require(success(session.backend().readMemory("cpu-ram",4096,before)), "PS1 telemetry unavailable");
    for (const auto profile : {"ps1-original-geometry", "ps1-source-order", "ps1-debug-geometry", "ps1-meshes", "ps1-sprites", "ps1-hybrid"}) {
        const bool selected=session.select(profile);
        require(selected, session.message()); session.setDisplay(Display::split);
        const auto& scene = session.scene();
        require(!scene.meshes.empty() && scene.sourceView, "PS1 comparison scene missing source geometry or framebuffer");
        if (std::string_view(profile) == "ps1-sprites") { require(scene.sprites.size() >= 3, "Directional sprite replacement missing"); }
        if (std::string_view(profile) == "ps1-source-order") {
            require(scene.graphics.enabled&&scene.preserveMeshOrder&&scene.meshes.size()==session.frame()->geometry->sourceOrderDraws.size(),"Captured world submission-order policy was not applied");
        }
        require(success(session.backend().readMemory("cpu-ram",4096,after)) && before == after, "Visual profile changed PS1 gameplay");
        RgbaImage capture;
        require(renderer.render(scene, {}, &capture), "PS1 Vulkan comparison render failed");
        const auto path = std::filesystem::path("out") / (std::string(profile) + ".ppm");
        std::filesystem::create_directories(path.parent_path());
        std::ofstream file(path, std::ios::binary); file << "P6\n" << capture.width << ' ' << capture.height << "\n255\n";
        for (std::size_t i=0;i<capture.rgba.size();i+=4) { file.write(reinterpret_cast<const char*>(capture.rgba.data()+i),3); }
        std::cout << profile << ": meshes " << scene.meshes.size() << ", sprites " << scene.sprites.size() << '\n';
    }
    SDL_Event diagnostics{};diagnostics.type=SDL_EVENT_KEY_DOWN;diagnostics.key.scancode=SDL_SCANCODE_F8;
    static_cast<void>(session.keyboard(diagnostics));
    RgbaImage diagnosticImage;
    for(unsigned i=0;i<3;++i)require(renderer.render(session.scene(),[&]{session.overlay();},&diagnosticImage),"PS1 capture diagnostics did not render");
    {
        std::ofstream file("out/ps1-diagnostics.ppm",std::ios::binary);
        file<<"P6\n"<<diagnosticImage.width<<' '<<diagnosticImage.height<<"\n255\n";
        for(std::size_t i=0;i<diagnosticImage.rgba.size();i+=4)file.write(reinterpret_cast<const char*>(diagnosticImage.rgba.data()+i),3);
    }
    for(unsigned i=0;i<2;++i)require(renderer.render(session.scene(),{}),"PS1 unpaced benchmark warm-up failed");
    double step{},snapshot{},pixels{},decode{},extraction{},sceneCost{},renderCost{},gpu{},gpuCapture{},gteCapture{},vramCapture{},textureCost{};
    double frameMin=100000,frameMax{};unsigned gpuSamples{};std::uint64_t targetBytes{};
    for (unsigned i=0;i<80;++i) {
        session.tick({.right=i<10,.up=i<10,.primary=i==3,.shoulderR=i>15&&i<25});
        require(session.frame().has_value(), "PS1 geometry lost frame association during movement");
        const auto& scene=session.scene();const auto renderBegin=Clock::now();
        require(renderer.render(scene,{}), "PS1 animated frame failed");
        renderCost+=milliseconds(renderBegin);
        const auto& costs=session.costs();decode+=costs.decoder;extraction+=costs.graphics;sceneCost+=costs.scene;
        if(costs.native){step+=costs.native->core;snapshot+=costs.native->snapshot;pixels+=costs.native->pixels;gpuCapture+=costs.native->captureGpu;gteCapture+=costs.native->captureGte;vramCapture+=costs.native->captureVram;}
        if(session.frame()->geometry)textureCost+=session.frame()->geometry->textureMilliseconds;
        const auto total=costs.emulator+costs.graphics+costs.decoder+costs.scene+milliseconds(renderBegin);
        frameMin=std::min(frameMin,total);frameMax=std::max(frameMax,total);
        targetBytes=std::max(targetBytes,renderer.renderTimings().targetBytes);
        if(const auto time=renderer.gpuFrameMilliseconds()){gpu+=*time;++gpuSamples;}
    }
    std::cout<<"PS1 CPU ms/frame: native "<<step/80<<", snapshot "<<snapshot/80<<", video copy "<<pixels/80
        <<", extraction "<<extraction/80<<", semantic decode "<<decode/80<<", scene "<<sceneCost/80<<", render "<<renderCost/80
        <<"; GPU ms "<<(gpuSamples?gpu/gpuSamples:0)<<"; source resources reused\n";
    std::cout<<"PS1 observer ms/frame: GPU "<<gpuCapture/80<<", GTE "<<gteCapture/80<<", VRAM "<<vramCapture/80<<", texture conversion "<<textureCost/80
        <<"; CPU frame range "<<frameMin<<".."<<frameMax<<" ms; application render targets "<<targetBytes<<" bytes\n";
    std::cout << "PS1 real ROM, capture and Vulkan replacement smoke passed\n";
    return 0;
}
int gpuSmoke(ConsoleSession& session, IRenderer& renderer, bool nes, std::string_view relay) {
    const auto capture = [&](const RenderScene& scene) {
        RgbaImage result;
        for (unsigned i = 0; i < 5; ++i) {
            if (renderer.render(scene, {}, &result)) { return result; }
        }
        throw std::runtime_error("Console GPU smoke could not render");
    };
    ConsolePad keyboard;
    const std::string title(relay.empty() ? (nes ? "signal-yard" : "sky-dock") : relay);
    const std::array modes{title + "-2d", title + "-hybrid", title + "-3d"};
    for (unsigned i = 0; i < 320 && !session.frame(); ++i) { session.tick({}); }
    require(session.frame().has_value(), "Homebrew decoder never reached ready");
    const auto start = session.frame()->objects.front().transform.position;
    SDL_Event bind{};
    bind.type = SDL_EVENT_KEY_DOWN;
    bind.key.scancode = SDL_SCANCODE_J;
    keyboard.bindKey(ConsolePad::primary);
    require(keyboard.capture(bind) && !keyboard.consume(true).primary, "Binding a key triggered gameplay input");
    SDL_Event right{};
    right.type = SDL_EVENT_KEY_DOWN;
    right.key.scancode = SDL_SCANCODE_RIGHT;
    keyboard.event(right, true);
    FrameCosts mean;
    EmulatorFrameCosts nativeMean;
    const unsigned frames = nes || !relay.empty() ? 64 : 54;
    for (unsigned i = 0; i < frames; ++i) {
        SDL_Event jump{};
        jump.type = i == (nes || !relay.empty() ? 24U : 17U) ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
        jump.key.scancode = SDL_SCANCODE_J;
        keyboard.event(jump, true);
        session.tick(keyboard.consume(true));
        if ((nes || !relay.empty()) && (i == 16 || i == 32 || i == 48)) {
            std::array<std::byte, 36> before{}, after{};
            const unsigned offset = nes ? 0x300 : 0x100;
            require(success(session.backend().readMemory("cpu-ram", offset, before)), "ROM telemetry unavailable");
            const auto counter = session.backend().frameNumber();
            require(session.select(modes[(i / 16) % modes.size()]) && session.backend().frameNumber() == counter &&
                success(session.backend().readMemory("cpu-ram", offset, after)) && before == after,
                "live visual switching changed console memory or frame count");
        }
        mean.emulator += session.costs().emulator;
        mean.decoder += session.costs().decoder;
        mean.graphics += session.costs().graphics;
        if (const auto& native = session.costs().native) {
            nativeMean.core += native->core;
            nativeMean.snapshot += native->snapshot;
            nativeMean.pixels += native->pixels;
            nativeMean.audio += native->audio;
        }
        const auto& scene = session.scene();
        const auto now = Clock::now();
        const bool presented = renderer.render(scene, {});
        require(presented, "Console window did not present");
        mean.scene += session.costs().scene;
        mean.profile.world += session.costs().profile.world;
        mean.profile.mapping += session.costs().profile.mapping + session.costs().animationMapping;
        mean.render += milliseconds(now);
    }
    const auto frame = *session.frame();
    require(frame.objects.front().transform.position.x > start.x && frame.player->collectibles == 1,
        "SDL keyboard events did not move and jump the original game");
    session.setDisplay(Display::original);
    const auto source = capture(session.scene());
    const auto video = std::get<VideoFrame>(session.backend().videoFrame());
    const PixelSettings native{video.width, video.height, false, true, true};
    const auto fitted = pixelViewport(native, source.width, source.height);
    unsigned matching{};
    unsigned probes{};
    for (unsigned y = 2; y < video.height; y += 7) {
        for (unsigned x = 2; x < video.width; x += 7) {
            ++probes;
            const auto sx = static_cast<unsigned>(fitted.x + (x + .5F) * fitted.width / video.width);
            const auto sy = static_cast<unsigned>(fitted.y + (y + .5F) * fitted.height / video.height);
            const auto pixel = (static_cast<std::size_t>(sy) * source.width + sx) * 4;
            const auto reference = y * video.rowBytes + x * 4;
            if (std::abs(int(source.rgba[pixel]) - std::to_integer<int>(video.rgba8[reference])) <= 2 &&
                std::abs(int(source.rgba[pixel + 1]) - std::to_integer<int>(video.rgba8[reference + 1])) <= 2 &&
                std::abs(int(source.rgba[pixel + 2]) - std::to_integer<int>(video.rgba8[reference + 2])) <= 2) { ++matching; }
        }
    }
    require(matching * 100 > probes * 90, "Vulkan framebuffer does not match native emulator output");
    session.setDisplay(Display::split);
    require(!session.select("missing-test-visual") && session.scene().sourceView &&
        session.scene().sourceView->mode == SourceViewMode::split && !session.scene().meshes.empty(),
        "failed profile choice did not preserve the active theme");
    std::optional<RgbaImage> previousTheme;
    for (const auto& mode : modes) {
        require(session.select(mode), "Homebrew profile activation failed");
        const auto& scene = session.scene();
        require(scene.sourceView && scene.sourceView->texture == session.original() && scene.sourceView->mode == SourceViewMode::split,
            "Comparison mode lost the streamed framebuffer");
        require(scene.meshes.size() > 64, "decoded tilemap did not produce environment geometry");
        const auto surface = [&](float height) {
            return std::ranges::any_of(scene.meshes, [&](const auto& mesh) {
                return !mesh.source && mesh.transform.scale.y == .5F &&
                    mesh.transform.position.y + mesh.transform.scale.y * .5F == height;
            });
        };
        require(surface(0) && surface(2), "ground or deck is out of alignment with the source tiles");
        const auto id = frame.player->object;
        if (mode == modes.back()) {
            require(std::ranges::any_of(scene.meshes, [&](const auto& mesh) { return mesh.source == id && mesh.mesh; }),
                "custom player mesh was not mapped");
        } else {
            const auto sprite = std::ranges::find(scene.sprites, id, &SpriteInstance::source);
            require(sprite != scene.sprites.end() && sprite->position == frame.objects.front().transform.position,
                "replacement sprite was not aligned to original gameplay");
        }
        auto image = capture(scene);
        require(image.width == source.width && session.frame()->number == frame.number &&
            std::get<std::uint64_t>(session.backend().frameNumber()) == frame.number &&
            session.frame()->objects.front().transform.position == frame.objects.front().transform.position &&
            session.frame()->player->collectibles == frame.player->collectibles, "visual switch modified the ROM timeline");
        if (previousTheme) {
            unsigned different{};
            for (unsigned y = 0; y < image.height; ++y) {
                for (unsigned x = image.width / 2; x < image.width; ++x) {
                    const auto pixel = (static_cast<std::size_t>(y) * image.width + x) * 4;
                    different += image.rgba[pixel] != previousTheme->rgba[pixel];
                }
            }
            require(different > 1000, "replacement profiles did not render distinct pixels");
        }
        previousTheme = std::move(image);
    }
    session.setDisplay(Display::replacement);
    const auto& replacement = session.scene();
    require(!replacement.sourceView && !replacement.meshes.empty(), "replacement-only view did not render a scene");
    static_cast<void>(capture(replacement));
    if (nes) {
        const auto before = session.backend().frameNumber();
        std::array<std::byte,36> prior{},after{};
        require(success(session.backend().readMemory("cpu-ram",0x300,prior)),"Could not capture pre-effect telemetry");
        require(session.select("signal-yard-modern"),"Could not activate the advanced real-emulator profile");
        require(session.scene().graphics.enabled && session.backend().frameNumber()==before,
            "Advanced profile changed the emulator timeline");
        static_cast<void>(capture(session.scene()));
        session.setDisplay(Display::split);
        const auto splitImage=capture(session.scene());
        require(success(session.backend().readMemory("cpu-ram",0x300,after)) && prior==after,
            "Advanced rendering changed committed gameplay bytes");
        require(splitImage.width>0 && session.scene().sourceView &&
            session.scene().sourceView->mode==SourceViewMode::split,"Advanced original/replacement comparison failed");
        session.setDisplay(Display::replacement);
    }

    SDL_VirtualJoystickDesc description{};
    SDL_INIT_INTERFACE(&description);
    description.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    description.naxes = SDL_GAMEPAD_AXIS_COUNT;
    description.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    description.axis_mask = (1U << SDL_GAMEPAD_AXIS_COUNT) - 1;
    description.button_mask = (1U << SDL_GAMEPAD_BUTTON_COUNT) - 1;
    description.name = "ModernRetro3dRenderer test gamepad";
    struct VirtualDevice {
        SDL_JoystickID id;
        ~VirtualDevice() { if (id) { SDL_DetachVirtualJoystick(id); } }
    } device{SDL_AttachVirtualJoystick(&description)};
    require(device.id != 0, "could not attach a virtual console gamepad");
    const std::unique_ptr<SDL_Joystick, decltype(&SDL_CloseJoystick)> joystick(SDL_OpenJoystick(device.id), SDL_CloseJoystick);
    require(joystick != nullptr, "could not open the virtual console gamepad");
    ConsolePad gamepad;
    SDL_Event added{};
    added.type = SDL_EVENT_GAMEPAD_ADDED;
    added.gdevice.which = device.id;
    gamepad.event(added, true);
    require(SDL_SetJoystickVirtualButton(joystick.get(), SDL_GAMEPAD_BUTTON_DPAD_LEFT, true), "could not set virtual D-pad");
    SDL_UpdateJoysticks();
    for (unsigned i = 0; i < 3; ++i) { session.tick(gamepad.consume(true)); }
    require(session.frame() && session.frame()->objects.front().transform.position.x < frame.objects.front().transform.position.x,
        "virtual gamepad did not control the original game");

    // A one-byte change in unused ROM padding leaves the cartridge runnable and invalidates exact profile identity.
    std::ifstream original(session.backend().cartridge()->path, std::ios::binary);
    std::vector<char> unknown{std::istreambuf_iterator<char>(original), std::istreambuf_iterator<char>()};
    require(unknown.size() >= 0xc0, "test cartridge image is missing");
    unknown[relay.empty() ? unknown.size() - 1 : 0x7000] ^= 42;
    struct TemporaryRom {
        std::filesystem::path path;
        ~TemporaryRom() { std::error_code error; std::filesystem::remove(path, error); }
    } other{std::filesystem::temp_directory_path() /
        ("mrr-unmatched-" + std::to_string(Clock::now().time_since_epoch().count()) + ".rom")};
    {
        std::ofstream output(other.path, std::ios::binary);
        output.write(unknown.data(), static_cast<std::streamsize>(unknown.size()));
        require(output.good(), "could not write unmatched ROM fixture");
    }
    require(session.load(other.path), "compatible unknown ROM did not load");
    for (unsigned i = 0; i < 90; ++i) { session.tick({.right = true}); }
    const auto& compatibility = session.scene();
    require(!session.frame() && compatibility.meshes.empty() && compatibility.sourceView &&
        compatibility.sourceView->mode == SourceViewMode::original && compatibility.sourceView->texture == session.original(),
        "unrecognized cartridge did not use framebuffer-only compatibility");
    static_cast<void>(capture(compatibility));
#ifdef MRR_HAS_ARES
    if (nes) {
        const auto homebrew = demoAtlasPath().parent_path().parent_path() / "homebrew";
        for (const auto& game : relayGames) {
            require(session.load(homebrew / game.rom) && session.backend().systemInformation().systemId == game.system,
                "Could not switch to a Signal Relay core");
            for (unsigned i = 0; i < 32 && !session.frame(); ++i) { session.tick({}); }
            require(session.frame() && session.frame()->sceneId == game.profile && session.scene().sourceView,
                "Could not publish the new console scene after switching ares cores");
            static_cast<void>(capture(session.scene()));
        }
        std::cout << "Switched all five ares core families in one Vulkan session.\n";
#ifdef MRR_HAS_SAMEBOY
        require(session.load(homebrew / "skydock.gb") && session.backendId() == "sameboy", "Could not switch from ares to SameBoy");
        for (unsigned i = 0; i < 320 && !session.frame(); ++i) { session.tick({}); }
        require(session.frame() && session.scene().sourceView && session.scene().sourceView->width == 160,
            "SameBoy scene or framebuffer was unavailable after backend switch");
        static_cast<void>(capture(session.scene()));
        require(session.load(homebrew / "signalyard.nes") && session.backendId() == "ares", "Could not switch from SameBoy to ares");
        for (unsigned i = 0; i < 32 && !session.frame(); ++i) { session.tick({}); }
        require(session.frame() && session.scene().sourceView && session.scene().sourceView->width == 256,
            "ares scene or framebuffer was unavailable after backend switch");
        static_cast<void>(capture(session.scene()));
        std::cout << "Switched ares → SameBoy → ares in one Vulkan session.\n";
#endif
    }
#endif
    std::cout << title
              << " Vulkan pass: original pixels, three profiles, tile alignment, keyboard, virtual gamepad and unmatched ROM fallback.\n"
              << frames << " rendered frames mean CPU ms: step " << mean.emulator / frames << ", decode " << mean.decoder / frames
              << ", scene " << mean.scene / frames << ", render wall " << mean.render / frames << '\n';
    if (nes || !relay.empty()) {
        std::cout << "Native mean CPU ms: emulation " << nativeMean.core / frames << ", memory " << nativeMean.snapshot / frames
                  << ", RGBA extraction " << nativeMean.pixels / frames << ", audio callback " << nativeMean.audio / frames
                  << ", graphics decode " << mean.graphics / frames << ", world " << mean.profile.world / frames
                  << ", asset mapping " << mean.profile.mapping / frames << '\n';
    }
    return 0;
}
} // namespace

int runConsole(SDL_Window& window, IRenderer& renderer, const std::filesystem::path& root, const ConsoleRunOptions& options) {
    std::optional<SpriteAtlas> atlas;
    TextureId atlasTexture{};
    try {
        atlas = loadSpriteAtlas(demoAtlasPath());
        atlasTexture = renderer.uploadSpriteTexture(loadAtlasImage(*atlas));
    } catch (const std::exception& error) {
        atlas.reset();
        std::cerr << "Packaged replacement atlas unavailable: " << error.what() << '\n';
    }
    auto sessionRoot=root;
    if(options.analysisSmoke||!options.reconstructionSmoke.empty()){sessionRoot=std::filesystem::absolute(options.reconstructionSmoke.empty()?"out/m11-authoring-smoke":"out/m12-reconstruction-smoke")/("profiles-"+std::to_string(Clock::now().time_since_epoch().count()));std::filesystem::create_directories(sessionRoot);std::filesystem::copy(root,sessionRoot,std::filesystem::copy_options::recursive);}
    if(options.reconstructionSmoke=="2d"||options.reconstructionSmoke=="reuse"){
        auto game=nlohmann::json::parse(analysis::readLocalJson(sessionRoot/"games/signal-yard.json"));game["id"]="m12-composite-game";game["name"]="Original composite sprite fixture";game["romHashes"]=nlohmann::json::array({signalYardCompositeSha256});game["defaultVisual"]="m12-composite-source";
        auto visual=nlohmann::json::parse(analysis::readLocalJson(sessionRoot/"visuals/signal-yard-hybrid.json"));visual["id"]="m12-composite-source";visual["name"]="Composite source baseline";visual["game"]="m12-composite-game";
        analysis::writeLocalJson(sessionRoot,"games/m12-composite-game.json",game.dump(2));analysis::writeLocalJson(sessionRoot,"visuals/m12-composite-source.json",visual.dump(2));
    }
    ConsoleSession session(renderer, sessionRoot, atlas ? &*atlas : nullptr, atlasTexture, options);
    std::filesystem::path demo = options.nesDemo ? "signalyard.nes" : "skydock.gb";
    if(options.reconstructionSmoke=="2d"||options.reconstructionSmoke=="reuse")demo="signalyard-composite.nes";
    std::string_view relayProfile;
    if (!options.relayDemo.empty()) {
#ifdef MRR_HAS_ARES
        if (options.relayDemo == "n64") {
            demo = "ModernRetro3dRendererN64Demo.z64";
        } else if (options.relayDemo == "ps1") {
            demo = "ModernRetro3dRendererPS1Demo.exe";
        } else {
        const auto* relay = relayGame(options.relayDemo);
        require(relay, "Unknown Signal Relay demo system");
        demo = relay->rom;
        relayProfile = relay->profile;
        }
#else
        throw std::runtime_error("Signal Relay demos require the ares SDK");
#endif
    }
    const auto path = options.rom.empty() ? demoAtlasPath().parent_path().parent_path() / "homebrew" / demo : options.rom;
    const bool loaded = session.load(path);
    if (options.smoke) {
        require(loaded, "Could not load the packaged homebrew ROM: " + session.message());
        if(!options.reconstructionSmoke.empty())return reconstructionGpuSmoke(session,renderer,sessionRoot,options.reconstructionSmoke);
        if (options.analysisSmoke) { return analysisGpuSmoke(session,renderer,sessionRoot); }
        if (options.relayDemo == "n64") { return n64GpuSmoke(session, renderer); }
        if (options.relayDemo == "ps1") { return ps1GpuSmoke(session, renderer); }
        return gpuSmoke(session, renderer, options.nesDemo, relayProfile);
    }
    if (!loaded) { std::cerr << "Could not load cartridge: " << session.message() << '\n'; }
    SDL_SetWindowTitle(&window, "ModernRetro3dRenderer | Console");
    bool running = true;
    auto last = Clock::now();
    while (running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            ImGui_ImplSDL3_ProcessEvent(&event);
            if (session.keyboard(event)) { continue; }
            if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED ||
                (event.type == SDL_EVENT_KEY_DOWN && event.key.scancode == SDL_SCANCODE_ESCAPE && !ImGui::GetIO().WantTextInput)) {
                running = false;
            } else if (event.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED || event.type == SDL_EVENT_WINDOW_MINIMIZED ||
                event.type == SDL_EVENT_WINDOW_RESTORED) { renderer.resize(); }
        }
        if (!running) { break; }
        const auto now = Clock::now();
        session.update(std::chrono::duration_cast<std::chrono::nanoseconds>(now - std::exchange(last, now)));
        if(session.compatibilityPresented())continue;
        const auto& scene = session.scene();
        const auto start = Clock::now();
        if (!renderer.render(scene, [&] { session.overlay(); })) { SDL_Delay(10); }
        session.renderMilliseconds(milliseconds(start));
    }
    return 0;
}
} // namespace mrr

