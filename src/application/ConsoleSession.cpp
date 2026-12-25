#include "ConsoleSession.hpp"
#include "ApplicationUi.hpp"
#ifdef MRR_CAPTURE_TESTING
#include "../../tests/OwnedWindowFocus.hpp"
#endif
#include "../capture/PresentationCaptureUi.hpp"
#include "ConsoleControllers.hpp"
#include "GameProgressWorkspace.hpp"
#include "DiscWorkspace.hpp"
#include "ProgressAcceptance.hpp"
#include "ControllerAcceptance.hpp"
#include <ModernRetro3dRenderer/LaunchPreflight.hpp>
#include "ConsoleAudio.hpp"
#include "ConsoleCinematic.hpp"
#include "ConsoleEnvironment.hpp"
#include "ConsoleArt.hpp"
#include "ProjectWorkspace.hpp"
#include "ProjectPresentation.hpp"
#ifdef MRR_HAS_PROJECT_ACCEPTANCE
#include "ProjectAcceptance.hpp"
#endif
#include "ArtAcceptance.hpp"
#include "ConsoleStates.hpp"
#include "StateAcceptance.hpp"
#include "StateRetailAcceptance.hpp"
#include "EnvironmentAcceptance.hpp"
#include "CinematicAcceptance.hpp"
#include "AudioAcceptance.hpp"
#include "ConsoleDebugUi.hpp"
#include "GameAnalysisUi.hpp"
#include "ReconstructionWorkspace.hpp"
#include "CompatibilityWorkspace.hpp"
#include <ModernRetro3dRenderer/ProfileTemplates.hpp>
#include <ModernRetro3dRenderer/NesGraphics.hpp>
#include <ModernRetro3dRenderer/UIDemoDecoder.hpp>
#include <ModernRetro3dRenderer/ObservedSprites.hpp>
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

class ConsoleSession {
public:
    ConsoleSession(IRenderer& renderer, const std::filesystem::path& root, const SpriteAtlas* atlas,
              TextureId atlasTexture, const ConsoleRunOptions& options)
        : profiles_(root, renderer, atlas, atlasTexture), renderer_(renderer), geometry_(renderer), observed_(renderer), atlas_(atlas), atlasTexture_(atlasTexture),
          art_(renderer,profiles_.manager().root()),environment_(renderer,profiles_.manager().root()),cinematic_(renderer,profiles_.manager().root()),audio_(!options.smoke||options.audioSmoke||options.cinematicSmoke||options.artCinematicSmoke||options.environmentSmoke||!options.stateSmoke.empty(),profiles_.manager().root()),states_(profiles_.manager().root()), requestedGame_(options.gameProfile), backendChoice_(options.backend),
          systemChoice_(options.system), interpolate_(!options.smoke) {
        presentationAudioEnabled_=!options.smoke||options.audioSmoke||options.cinematicSmoke||options.artCinematicSmoke||options.environmentSmoke||!options.stateSmoke.empty();
        if(options.openHome)show_=false;
        originalProfileRoot_=root;
        firmwareRoot_=options.firmwareRoot;
        if(!options.stateRoot.empty())states_.root(options.stateRoot);
        if(!options.noSaves){saveRoot_=options.saveRoot;
            if(saveRoot_.empty()&&!options.smoke){char* path=SDL_GetPrefPath("ModernRetro3dRenderer","ModernRetro3dRenderer");require(path!=nullptr,"Private user save directory unavailable");saveRoot_=std::filesystem::u8path(path)/"saves";SDL_free(path);}}
        auto controllerRoot=options.controllerRoot;
        if(controllerRoot.empty()&&!options.smoke){char* path=SDL_GetPrefPath("ModernRetro3dRenderer","ModernRetro3dRenderer");
            require(path!=nullptr,"Private controller preferences directory unavailable");
            controllerRoot=std::filesystem::u8path(path)/"controllers";SDL_free(path);}
        if(!controllerRoot.empty())pad_.preferencesRoot(controllerRoot);
        audio_.cinematic(&cinematic_);
        audio_.environment(&environment_);
        profileUi_.refresh(profiles_.manager());
        reconstruction_=std::make_unique<ReconstructionWorkspace>(renderer_,root);
        compatibility_=std::make_unique<CompatibilityWorkspace>(renderer_,root,atlas,atlasTexture);
        if(!saveRoot_.empty())compatibility_->mediaRoot(saveRoot_/"media-sets");
        if(!options.gameSet.empty()){
            peripherals_.ps1GameSet=media::parse(project::readFile(options.gameSet,64*1024));
            backendChoice_="ares";systemChoice_="ps1";
        }
        projects_=std::make_unique<ProjectWorkspace>(root,!options.smoke||!options.projectRoot.empty(),options.projectRoot);
        if(auto preference=ui::applicationPreferences();preference&&options.openLibrary) {
            compatibility_->startingLibrary(preference->libraryDirectory);
            if(!preference->projectDirectory.empty()) {
                try{projects_->startingDirectory(utf8Path(preference->projectDirectory));}
                catch(const std::exception&){message_="Configured project starting location is unavailable; existing defaults retained";}
            }
        }
        captureUi_.attachToProject=[this](const auto& path){projects_->attachPrivateCapture(path);};
        projects_->editor({"visual-ui-sprite",[this]{return profileUi_.projectDraft();},[this](auto s){profileUi_.restoreProjectDraft(s);}});
        projects_->editor({"renderer-display-recording",[this]{return renderer_.presentationPreferences();},[this](auto s){renderer_.restorePresentationPreferences(s);}});
        projects_->editor({"decoder-wizard",[this]{return analysis_.projectDraft();},[this](auto s){analysis_.restoreProjectDraft(s);}});
        projects_->editor({"reconstruction-character",[this]{return reconstruction_->projectDraft();},[this](auto s){reconstruction_->restoreProjectDraft(s);},[this](auto s,const auto& assets){reconstruction_->restoreProjectDraft(s,assets);}});
        projects_->editor({"art-material",[this]{return artWorkspace().projectDraft();},[this](auto s){artWorkspace().restoreProjectDraft(s);}});
        projects_->editor({"audio",[this]{return audioWorkspace().projectDraft();},[this](auto s){audioWorkspace().restoreProjectDraft(s);}});
        projects_->editor({"cinematic",[this]{return cinematicWorkspace().projectDraft();},[this](auto s){cinematicWorkspace().restoreProjectDraft(s);}});
        projects_->editor({"environment",[this]{return environmentWorkspace().projectDraft();},[this](auto s){environmentWorkspace().restoreProjectDraft(s);}});
        projects_->original=[this]{originalPresentation();};
        progress_.mediaChanged=[this]{
            if(saveRoot_.empty()||!consoles_.active()||!core().cartridge()||core().systemInformation().systemId!="ps1")return;
            std::string identity=core().cartridge()->sha256;
            if(auto*media=dynamic_cast<media::IGameDiscMedia*>(&core())){const auto status=media->discStatus();if(status.gameSet)identity=status.gameSetSha256;}
            auto selection=launch::loadCardSelection(saveRoot_,identity);selection.mask=0;
            for(const auto&device:core().progressDevices()){
                const unsigned port=device.device=="card-1.mcd"?0:device.device=="card-2.mcd"?1:2;
                if(port<2){*selection.mask|=1U<<port;selection.profiles[port]=device.profile;}
            }
            launch::saveCardSelection(saveRoot_,identity,selection);
        };
        discs_.openLibrary=[this]{compatibility_->visible=true;};
        discs_.mediaChanged=[this]{
            peripherals_.ps1GameSet=discs_.status().gameSet;
            // Presentation and drafts belong to the exact source disc. Preserve
            // authoring work, but stop using it against a different native source.
            audioWorkspace().unbind();cinematicWorkspace().unbind();environmentWorkspace().unbind();
            pendingPresentation_.reset();pendingPresentationContract_.reset();pendingPresentationTarget_.reset();
            activePresentation_.reset();profiles_.cancelPreparation();profiles_.deactivate();
            decoder_.reset();match_.reset();pendingAnalysis_.reset();
            analysis_.discontinuity();mediaContextChanged_=true;
            geometry_.clear();observed_.clear();clearPlayback();setDisplay(Display::original);
            states_.bind(core(),backendId(),consoles_.descriptor()->version);
            progress_.bind(&core(),saveRoot_,backendId());
            std::snprintf(path_.data(),path_.size(),"%s",utf8(core().cartridge()->path).c_str());
            message_="Disc source changed. Original output retained; authoring drafts preserved and source-bound previews suspended. PS1 production states remain unavailable.";
        };
        projects_->activate=[this](const auto& assetRoot,const project::Document& document){
            require(consoles_.active()&&core().cartridge(),"Load the exact project game before presentation activation");
            const auto info=core().systemInformation();
            require(document.target.system==info.systemId&&document.target.backend==backendId()&&
                document.target.backendVersion==consoles_.descriptor()->version&&
                document.target.backendCommit==(backendId()=="ares"?"0aafd85789215e84e1e43415c07d4c88461b7899":"ea667ad79aa28409f034b1fd6da7304e1844750d")&&
                document.target.sha256==std::vector<std::string>{core().cartridge()->sha256},"Project content identity differs from the loaded game");
            require(!profiles_.preparing()&&!artWorkspace().preparing()&&!environmentWorkspace().preparing()&&!cinematicWorkspace().preparing()&&!audioWorkspace().preparing(),"Wait for existing presentation preparation");
            bool visual=false;for(const auto& c:document.components)if(c.enabled&&(c.kind=="visual"||c.kind=="ui"||c.kind=="character"||c.kind=="material"))visual=true;
            if(visual){
                require(match_&&decoder_,"Visual activation requires the loaded verified decoder");
                const auto next=ProfileManager(assetRoot).matchRom(match_->system,backendId(),core().cartridge()->sha256,match_->id);
                require(next&&next->decoder==match_->decoder,"Project must preserve the loaded native decoder contract");
            }
            pendingPresentation_=std::make_unique<ProjectPresentation>(renderer_,assetRoot,atlas_,atlasTexture_,
                presentationAudioEnabled_,document,match_?match_->content:std::string{},match_?match_->id:std::string{});
            pendingPresentationContract_=visual?match_:std::nullopt;
            pendingPresentationTarget_=document.target;
        };
        projects_->activationValid=[this]{
            if(!pendingPresentationTarget_)return false;
            const auto& target=*pendingPresentationTarget_;
            return consoles_.active()&&core().cartridge()&&target.system==core().systemInformation().systemId&&
                target.backend==backendId()&&target.sha256.size()==1&&target.sha256.front()==core().cartridge()->sha256&&
                (!pendingPresentationContract_||(match_&&match_->id==pendingPresentationContract_->id&&match_->decoder==pendingPresentationContract_->decoder));
        };
        projects_->activationReady=[this]{return !pendingPresentation_||pendingPresentation_->ready();};
        projects_->abortActivation=[this]{pendingPresentation_.reset();pendingPresentationContract_.reset();pendingPresentationTarget_.reset();};
        projects_->publishActivation=[this]{
            if(!pendingPresentation_)return;
            audioWorkspace().pause(true);
            profiles_.swapPrepared(pendingPresentation_->visual);
            activePresentation_=std::move(pendingPresentation_);
            activePresentation_->visual.deactivate(); // Release superseded visual handles after publication.
            pendingPresentationContract_.reset();pendingPresentationTarget_.reset();
            setDisplay(activePresentation_->presentationRequested?Display::replacement:Display::original);
            profileCatalogDirty_=true;
            sceneDirty_=true;
        };

    }
    ~ConsoleSession() {
        profiles_.deactivate();
        try { if (original_) { renderer_.releaseSpriteTexture(original_); } }
        catch (const std::exception& error) { std::cerr << "Releasing console framebuffer: " << error.what() << '\n'; }
    }
    bool requestExit(){directFile_.reset();return projects_->requestExit();}
    bool exitReady()const{return projects_->exitReady();}
    bool load(const std::filesystem::path& path, bool inspectionOnly=false, std::string_view expectedSha={}) {
        if(projects_->busy()){message_="Wait for project/package publication before changing games";return false;}
        reviewedLaunch_.reset();
        states_.cancelPending();
        compatibility_->stop();
        launch::Request launchRequest;
        launchRequest.content=path;launchRequest.backend=backendChoice_;launchRequest.system=systemChoice_;
        launchRequest.expectedSha256=expectedSha;
        launchRequest.firmwareRoot=firmwareRoot_;launchRequest.saveRoot=saveRoot_;launchRequest.peripherals=peripherals_;
        launchReport_=launch::preflight(launchRequest,consoleBackends());
        if(!launchReport_.ok()){message_="Launch preflight: "+launchReport_.status;showPreflight_=true;inspectFailedProgress();return false;}
        try{
            const auto group=peripherals_.ps1GameSet?media::identity(*peripherals_.ps1GameSet):launchReport_.sha256;
            if(launchReport_.system=="ps1"&&!saveRoot_.empty()){
                const auto selection=launch::loadCardSelection(saveRoot_,group);
                if(selection.mask){peripherals_.ps1CardMask=selection.mask;peripherals_.ps1CardProfiles=selection.profiles;launchRequest.peripherals=peripherals_;}
            }
            launchRequest.installedFindings=projects_->launchPreflight({launchReport_.system,launchReport_.backend,launchReport_.version,launchReport_.commit,{launchReport_.sha256}}).findings;
            const auto& prefs=pad_.router().preferences();
            const auto players=input::players(prefs,launchReport_.system,group);
            launchRequest.checkControllers=true;launchRequest.peripherals.controllerMask=0;
            for(unsigned i=0;i<players.size();++i){const auto&p=players[i];if(!p.enabled)continue;
                launchRequest.peripherals.controllerMask|=1U<<p.port;
                static_cast<void>(input::select(prefs,p.keyboardProfile,{launchReport_.system,group,"keyboard",i}));
                static_cast<void>(input::select(prefs,p.profile,{launchReport_.system,group,p.device,i}));
                launchRequest.controllers.push_back({p.port,true,p.keyboard||pad_.router().deviceReady(p.device),true,{}});
            }
            launchReport_=launch::preflight(launchRequest,consoleBackends());
            if(!launchReport_.ok()){message_="Launch preflight: "+launchReport_.status;showPreflight_=true;inspectFailedProgress();return false;}
            peripherals_.controllerMask=launchRequest.peripherals.controllerMask;
        }catch(const std::exception&e){message_=std::string("Private launch preferences: ")+e.what();launchReport_.status="INCOMPATIBLE";launchReport_.findings.push_back({"INCOMPATIBLE","launch-preferences","validation","Private input/card preferences failed validation; original files retained",true});showPreflight_=true;return false;}
        if(inspectionOnly){reviewedLaunch_=path;reviewedMediaSha_=launchReport_.sha256;showPreflight_=true;return true;}
        reviewedLaunch_.reset();
        const auto result = consoles_.load(path, backendChoice_, systemChoice_,
            backendChoice_=="sameboy"?std::filesystem::path{}:firmwareRoot_,saveRoot_,peripherals_);
        if (const auto* error = std::get_if<EmulatorError>(&result)) {
            message_ = std::string(emulatorErrorName(*error));
            if(!consoles_.loadDiagnostic().empty())message_ += ": " + consoles_.loadDiagnostic();
            launchReport_.status=*error==EmulatorError::unsupported?"UNSUPPORTED_INTEGRATION":*error==EmulatorError::invalidContent?"INCOMPATIBLE":"NOT_YET_VERIFIED";
            launchReport_.findings.push_back({launchReport_.status,"native-loader","normal-load","Normal loader rejected this configuration; inspect the application diagnostic. No upstream defect or gameplay failure is inferred",true});showPreflight_=true;
            if (!consoles_.active() || !core().cartridge()) { clearContent();inspectFailedProgress(); }
            return false;
        }
        clearContent();
        message_.clear();
        const auto* cart = core().cartridge();
        const auto info = core().systemInformation();
        pad_.context(std::string(info.systemId),peripherals_.ps1GameSet?media::identity(*peripherals_.ps1GameSet):cart->sha256);
        progress_.bind(&core(),saveRoot_,backendId());
        discs_.bind(&core());mediaContextChanged_=false;
        const auto progressDiagnostic=core().saveDiagnostic();
        const bool progressLimited=progressDiagnostic.find("INTEGRATION_LIMITATION")!=std::string::npos;
        launchReport_.findings.push_back({progressLimited?"READY_WITH_RESTRICTIONS":"CONFIGURED_UNVERIFIED","progress","native-loader",progressDiagnostic,false});
        if(progressLimited)launchReport_.status="READY_WITH_RESTRICTIONS";
        if(pad_.router().requestedMask()&&pad_.router().requestedMask()!=core().controllerMask()){
            const bool wasPaused=core().paused();if(!wasPaused)static_cast<void>(core().pause());
            if(!success(core().setControllerMask(pad_.router().requestedMask())))message_="Controller connection restriction: "+core().inputDiagnostic();
            if(!wasPaused)static_cast<void>(core().resume());
        }
        states_.bind(core(),backendId(),consoles_.descriptor()->version);
        audioWorkspace().bind({std::string(info.systemId),std::string(backendId()),backendId()=="ares"?"0aafd85789215e84e1e43415c07d4c88461b7899":"ea667ad79aa28409f034b1fd6da7304e1844750d",cart->sha256});
        cinematicWorkspace().bind({std::string(info.systemId),std::string(backendId()),backendId()=="ares"?"0aafd85789215e84e1e43415c07d4c88461b7899":"ea667ad79aa28409f034b1fd6da7304e1844750d",cart->sha256});
        environmentWorkspace().bind({std::string(info.systemId),std::string(backendId()),backendId()=="ares"?"0aafd85789215e84e1e43415c07d4c88461b7899":"ea667ad79aa28409f034b1fd6da7304e1844750d",cart->sha256});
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
                if(match_->decoder.id==uiDemoDecoderId)decoder_=std::make_unique<UIDemoDecoder>(core(),match_->decoder);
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
        pendingAnalysis_.reset();
        sceneDirty_ = true;
        message_.clear();
        if (state_) { profiles_.active()->advance(*state_, camera()); }
        return true;
    }
    void tick(InputState input, StepMode mode = StepMode::running,const std::array<InputState,4>* ports=nullptr) {
        audioWorkspace().stateBoundaryAudio(states_.historyFrame());
        const auto start = Clock::now();
        for(unsigned port=1;port<4;++port)if(core().controllerMask()&(1U<<port))
            require(success(core().setPortInput(port,ports?(*ports)[port]:InputState{})),"Independent console input routing failed");
        require(success(core().setInput(input)) && success(core().stepFrame(mode)), "Console frame execution failed");
        costs_.emulator = milliseconds(start);
        costs_.native = core().frameCosts();
        ++performanceFrame_.steps;performanceFrame_.emulation+=costs_.emulator;
        if(costs_.native)performanceFrame_.snapshot+=costs_.native->snapshot;
        const auto decoding = Clock::now();
        if(pendingAnalysis_) {
            try {
                auto& pending=*pendingAnalysis_;
                if(graphics3D_)pending.decoder->graphics(graphics3D_->extract(core()));
                if(auto candidate=pending.decoder->decode()) {
                    const auto current=profiles_.manager().matchRom(core().systemInformation().systemId,backendId(),
                        core().cartridge()->sha256,pending.profile.id);
                    require(current&&current->decoder==pending.profile.decoder&&current->defaultVisual==pending.profile.defaultVisual,
                        "Staged game profile changed before activation; current presentation retained");
                    require(profiles_.activate(pending.profile.defaultVisual,backendId(),pending.profile.content,
                        core().cartridge()->sha256,pending.profile.id),"Pending authored visual activation failed");
                    decoder_=std::move(pending.decoder);match_=std::move(pending.profile);
                    pendingAnalysis_.reset();previous_.reset();effects_.clear();lastEvent_=0;
                    profileUi_.refresh(profiles_.manager());display_=Display::split;message_.clear();
                } else if(pending.decoder->status()!=DecodeStatus::waiting) {
                    message_=std::string(pending.decoder->diagnostic());pendingAnalysis_.reset();
                }
            } catch(const std::exception& error) {message_=error.what();pendingAnalysis_.reset();}
        }
        if(auto* declarative=dynamic_cast<analysis::DeclarativeDecoder*>(decoder_.get());declarative&&graphics3D_)declarative->graphics(graphics3D_->extract(core()));
        auto decoded = decoder_ ? decoder_->decode() : std::nullopt;
        previous_ = decoded ? std::move(state_) : std::nullopt;
        state_ = std::move(decoded);
        if(state_&&primeRestoredEvents_){
            for(const auto& event:state_->events)lastEvent_=std::max(lastEvent_,event.id);
            state_->events.clear();primeRestoredEvents_=false;
        }
        if(state_)state_->timelineGeneration=timelineGeneration_;
        costs_.graphics = state_ && decoder_ ? decoder_->graphicsMilliseconds() : 0;
        costs_.decoder = std::max(0.0, milliseconds(decoding) - costs_.graphics);
        const auto audio=Clock::now();
        cinematicWorkspace().observe(core(),state_?&*state_:nullptr,decoder_?decoder_->id():std::string_view{},mode==StepMode::singleFrame);
        environmentWorkspace().observe(core(),state_?&*state_:nullptr,decoder_?decoder_->id():std::string_view{},mode==StepMode::singleFrame);
        audioWorkspace().push(core(),state_&&state_->camera?std::optional<CameraState>(camera()):std::nullopt,mode==StepMode::singleFrame,state_?&*state_:nullptr,decoder_?decoder_->id():std::string_view{});
        costs_.audio=milliseconds(audio);
        performanceFrame_.extraction+=costs_.graphics;performanceFrame_.decoding+=costs_.decoder;
        sceneDirty_ = true;
        published_=Clock::now();
        if(!mediaContextChanged_&&reconstruction_->collecting())reconstruction_->observe(reconstructionObservation());
        if(!mediaContextChanged_)analysis_.observed(core(),input,[&]{return analysisGraphics();});
        costs_.animationMapping = 0;
        if (state_ && profiles_.active()) {
            const auto mapping = Clock::now();
            profiles_.active()->advance(*state_, camera());
            costs_.animationMapping = milliseconds(mapping);
            performanceFrame_.animation+=costs_.animationMapping;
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
        if (!std::exchange(sceneDirty_, false)) { return cinematicScene(); }
        const auto start = Clock::now();
        const auto video = consoles_.active() ? core().videoFrame() : EmulatorResult<VideoFrame>(EmulatorError::wrongState);
        const auto* frame = std::get_if<VideoFrame>(&video);
        bool replace = frame && frame->boundary == VideoBoundary::rendered &&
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
        scene_.art.reset();
        scene_.lights.clear();
        scene_.environment = {};
        scene_.preserveMeshOrder = false;
        scene_.sourceView.reset();
        scene_.ui.reset();scene_.originalFrame.reset();scene_.preserveWorldAspect=false;
        costs_.profile = {};
        if (replace) {
            const auto& active = *profiles_.active();
            scene_.pixels = active.profile().presentation.pixels;
            if(state_->observedSprites&&!observed_.append(scene_,*state_))replace=false;
            if (state_->geometry) { geometry_.append(scene_, state_->geometry, {}, active.profile().id=="ps1-source-order"); }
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
            scene_.originalFrame=SourceView{original_,frame->width,frame->height,SourceViewMode::original};
        }
        costs_.scene = milliseconds(start);
        performanceFrame_.scene=costs_.scene;
        return cinematicScene();
    }
    bool keyboard(const SDL_Event& event) {
        const auto& io = ImGui::GetIO();
        if (event.type == SDL_EVENT_WINDOW_FOCUS_LOST) { focused_ = false; pad_.cancel(); }
        if (event.type == SDL_EVENT_WINDOW_FOCUS_GAINED) { focused_ = true; }
        if (pad_.capture(event)) {static_cast<void>(ui::routeApplicationUi(event,true));return true;}
        if(ui::routeApplicationUi(event)){pad_.clear();return true;}
        audioWorkspace().event(event);
        if(event.type==SDL_EVENT_KEY_DOWN&&!event.key.repeat&&event.key.scancode==SDL_SCANCODE_P&&(event.key.mod&SDL_KMOD_CTRL)&&(event.key.mod&SDL_KMOD_SHIFT)){projects_->visible=!projects_->visible;pad_.clear();return true;}
        if(states_.event(event,focused_&&!io.WantCaptureKeyboard&&!io.WantTextInput&&!io.NavActive)){
            pad_.clear();if(states_.wantsPanel())show_=true;return true;
        }
        pad_.event(event, focused_ && !io.WantCaptureKeyboard && !io.WantTextInput && !ui::applicationUiOwnsInput());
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
        performanceFrame_={};
        ui::applicationMappingCapture(pad_.capturing());
        if(ui::applicationUiEnabled()) {
            ui::applicationGameActive(consoles_.active()&&core().cartridge());
            ui::applicationActions({ui::Action::openGame,ui::Action::openProject,ui::Action::library,ui::Action::projects,ui::Action::controllers,ui::Action::preflight});
            if(consoles_.active()&&core().cartridge())ui::applicationActions({ui::Action::library,ui::Action::projects,
                ui::Action::controllers,ui::Action::preflight,ui::Action::audio,ui::Action::cinematics,ui::Action::environment,
                ui::Action::art,ui::Action::profiles,ui::Action::analysis,ui::Action::reconstruction,ui::Action::openGame,ui::Action::openProject});
            ui::applicationActionAvailable(ui::Action::profiles,state_.has_value());
            ui::applicationActionAvailable(ui::Action::graphics,true);ui::applicationActionAvailable(ui::Action::capture,true);
            ui::applicationActionAvailable(ui::Action::recording,true);
            if(auto action=ui::takeApplicationAction()) {
                if(*action!=ui::Action::openGame&&*action!=ui::Action::openProject&&*action!=ui::Action::capture)show_=true;
                switch(*action) {
                case ui::Action::openGame:ui::chooseApplicationFile(ui::FileKind::game);break;
                case ui::Action::openProject:ui::chooseApplicationFile(ui::FileKind::project);break;
                case ui::Action::library:compatibility_->showLibrary();ui::focusApplicationWorkspace("Compatibility workspace (F11)");break;
                case ui::Action::projects:projects_->visible=true;ui::focusApplicationWorkspace("Project and Packages");break;
                case ui::Action::controllers:showControllers_=true;ui::focusApplicationWorkspace("Controller settings");break;
                case ui::Action::preflight:showPreflight_=true;ui::focusApplicationWorkspace("Launch preflight");break;
                case ui::Action::graphics:ui::focusApplicationWorkspace("Graphics");break;
                case ui::Action::recording:renderer_.showRecordingControls();ui::focusApplicationWorkspace("Local video recording");break;
                case ui::Action::capture:if(!ui::launchOfflineInspector())message_="Installed Captured Scene Viewer could not be started";break;
                case ui::Action::analysis:analysis_.visible=true;ui::focusApplicationWorkspace("Game analysis and profile authoring");break;
                case ui::Action::reconstruction:reconstruction_->visible=true;ui::focusApplicationWorkspace("Reconstruction and asset authoring");break;
                case ui::Action::profiles:profileUi_.showEnhancedEditor();ui::focusApplicationWorkspace("Profile inspector");break;
                case ui::Action::audio:case ui::Action::cinematics:case ui::Action::environment:case ui::Action::art:
                    menuTool_=action;showMenuTool_=true;ui::focusApplicationWorkspace("Presentation tools");break;
                default:break;
                }
            }
            if(auto file=ui::takeApplicationFile()) {
                if(file->kind==ui::FileKind::project) {
                    try{projects_->openProject(file->path);openingProject_=file->path;projects_->visible=true;ui::focusApplicationWorkspace("Project and Packages");}
                    catch(const std::exception& error){projects_->visible=true;ui::applicationHome(error.what());}
                } else if(file->kind==ui::FileKind::firmware) {
                    if(directRetry_){directFile_=directRetry_;directFile_->firmware=file->path.parent_path();directNeedsClose_=false;}
                } else {directFile_=std::move(file);directNeedsClose_=false;}
            }
            if(!openingProject_.empty()&&!projects_->busy()) {
                if(const auto* project=projects_->currentProject();projects_->lastProjectOpenSucceeded()&&project&&project->vault().root()==std::filesystem::weakly_canonical(openingProject_)){
                    ui::RecentFile opened;opened.kind=ui::FileKind::project;opened.path=project->vault().root();ui::applicationOpenedFile(opened);
                }
                openingProject_.clear();
            }
            if(directFile_&&!projects_->busy()&&!projects_->exitPending()) {
                if(directNeedsClose_&&projects_->currentProject()&&!projects_->closePending())directFile_.reset(); // Explicit Cancel.
                else if(!directNeedsClose_||!projects_->currentProject()) {
                    const auto candidate=*directFile_;
                    launch::Request request;request.content=candidate.path;request.firmwareRoot=candidate.firmware.empty()?firmwareRoot_:candidate.firmware;
                    request.backend=candidate.backend;request.system=candidate.system;request.expectedSha256=candidate.sha256;
                    const auto* current=projects_->currentProject();
                    const auto inspected=current?launch::preflight(request,consoleBackends()):launch::Report{};
                    const project::Target inspectedTarget{inspected.system,inspected.backend,inspected.version,inspected.commit,{inspected.sha256}};
                    if(inspected.ok()&&current&&current->document().target!=inspectedTarget) {
                        directNeedsClose_=!projects_->requestCloseForNavigation();
                    } else {
                        const auto oldBackend=backendChoice_,oldSystem=systemChoice_,oldRequested=requestedGame_;const auto oldFirmware=firmwareRoot_;const auto oldPeripherals=peripherals_;
                        backendChoice_=candidate.backend;systemChoice_=candidate.system;requestedGame_.clear();firmwareRoot_=request.firmwareRoot;peripherals_={};
                        if(load(candidate.path,false,candidate.sha256)) {
                            ui::RecentFile opened;opened.path=core().cartridge()->path;opened.firmware=firmwareRoot_;opened.backend=std::string(backendId());opened.system=std::string(core().systemInformation().systemId);opened.sha256=core().cartridge()->sha256;
                            setDisplay(Display::original);ui::applicationOpenedFile(opened);show_=showPreflight_=false;directFile_.reset();directRetry_.reset();elapsed={};
                        } else {
                            backendChoice_=oldBackend;systemChoice_=oldSystem;requestedGame_=oldRequested;firmwareRoot_=oldFirmware;peripherals_=oldPeripherals;
                            // Keep the selected file for an explicit BIOS correction, without repeated load attempts.
                            directRetry_=*directFile_;directFile_.reset();ui::focusApplicationWorkspace("Launch preflight");
                        }
                    }
                }
            }
        }
        progress_.update();
        discs_.update();
        compatibility_->update([&]{
            if(consoles_.active()&&core().cartridge())static_cast<void>(core().unloadGame());
            clearContent();audioWorkspace().clear();
        });
        if(auto launch=compatibility_->takeAuthoringLaunch()) {
            backendChoice_=launch->backend;systemChoice_=launch->system;requestedGame_.clear();firmwareRoot_=launch->firmware;
            peripherals_=launch->peripherals;
            static_cast<void>(load(launch->content,true,launch->sha256));elapsed={};
        }
        if (std::exchange(unload_, false) && !projects_->busy() && consoles_.active() && core().cartridge()) {
            if(success(core().unloadGame()))clearContent();else message_="Unload stopped: "+core().saveDiagnostic();
            elapsed = {};
        }
        if (std::exchange(load_, false) && path_.front()) {
            const bool approved=std::exchange(approvedLaunch_,false);
            if (load(utf8Path(path_.data()),false,approved?std::string_view(reviewedMediaSha_):std::string_view{})) { elapsed = {}; }
        }
        if (profileUi_.selected) {
            if(match_&&core().cartridge()&&decoder_) {
                try {
                const auto current=profiles_.manager().matchRom(match_->system,backendId(),core().cartridge()->sha256,match_->id);
                if(current&&current->decoder==match_->decoder)profiles_.requestActivation(*profileUi_.selected,std::string(backendId()),match_->content,core().cartridge()->sha256,match_->id);
                else message_="Loaded decoder contract changed; current presentation retained";
                }catch(const std::exception &e){message_=e.what();profiles_.cancelPreparation();}
            }
            profileUi_.selected.reset();
        }
        if(std::exchange(profileUi_.cancelPreparation,false))profiles_.cancelPreparation();
        if (std::exchange(profileUi_.reload, false)) {
            if (profiles_.active()) { select(profiles_.active()->profile().id); }
            profileUi_.refresh(profiles_.manager());
        }
        if (std::exchange(profileUi_.deactivate, false)) { pendingAnalysis_.reset();profiles_.deactivate(); sceneDirty_ = true; }
        profileUi_.save(profiles_);
        if(projects_){
            if(std::exchange(profileUi_.projectsRequested,false))projects_->visible=true;
            if(consoles_.active()&&core().cartridge()){const auto ctx=analysisContext();projects_->target(project::Target{ctx.console,ctx.backend,ctx.backend=="ares"?"v148":"1.0.5",ctx.backend=="ares"?"0aafd85789215e84e1e43415c07d4c88461b7899":"ea667ad79aa28409f034b1fd6da7304e1844750d",{ctx.romHash}});}else projects_->target(std::nullopt);
            std::vector<ProjectWorkspace::Source> sources;
            if(profiles_.active())sources.push_back({profiles_.manager().root(),{"visual","visual",profiles_.active()->profile().path.lexically_relative(profiles_.manager().root()).generic_string(),{},{},{"visual/active"}}});
            if(audioWorkspace().profile())sources.push_back({audioWorkspace().profile()->root,{"audio","audio",audioWorkspace().profile()->file.lexically_relative(audioWorkspace().profile()->root).generic_string(),{},{},{"audio/active"}}});
            if(cinematicWorkspace().profile())sources.push_back({cinematicWorkspace().profile()->root,{"cinematic","cinematic",cinematicWorkspace().profile()->file.lexically_relative(cinematicWorkspace().profile()->root).generic_string(),{},{},{"cinematic/active"}}});
            if(environmentWorkspace().profile())sources.push_back({environmentWorkspace().profile()->root,{"environment","environment",environmentWorkspace().profile()->file.lexically_relative(environmentWorkspace().profile()->root).generic_string(),{},{},{"environment/active"}}});
            projects_->sources(std::move(sources));projects_->update();
        }
        if(std::exchange(profileCatalogDirty_,false))try{profileUi_.refresh(profiles_.manager());}catch(const std::exception& e){message_=e.what();}
        profileUi_.poll(profiles_, std::chrono::duration<double>(Clock::now().time_since_epoch()).count());
        if(std::exchange(analysis_.requestCompatibility,false)){compatibility_->visible=true;analysis_.visible=false;}
        const bool reset = std::exchange(reset_, false);
        const bool pause = std::exchange(pause_, false);
        const bool step = std::exchange(step_, false);
        if (!consoles_.active() || !core().cartridge()) { return; }
        if(auto mask=pad_.takePortRequest()){
            if(!core().paused())message_="Pause before changing native controller connections";
            else if(!success(core().setControllerMask(*mask)))message_="Controller connection change refused: "+core().inputDiagnostic();
            else {pad_.clear();analysis_.discontinuity();message_="Native controller connections updated at the paused boundary";}
        }
        const auto stateUpdate=states_.update(profiles_.active()?profiles_.active()->profile().id:std::string_view{});
        audioWorkspace().stateBoundaryAudio(stateUpdate.boundaryAudio);
        if(stateUpdate.timelineChanged){restorePresentation(!stateUpdate.blocked);elapsed={};}
        else if(stateUpdate.saved){state_.reset();previous_.reset();sceneDirty_=true;elapsed={};}
        if(states_.blocked()&&!reset){audioWorkspace().pause(true);cinematicWorkspace().pause(true);environmentWorkspace().pause(true);return;}
        cinematicWorkspace().pause(core().paused());cinematicWorkspace().poll();environmentWorkspace().pause(core().paused());environmentWorkspace().poll();audioWorkspace().pause(core().paused());audioWorkspace().poll();
        artWorkspace().poll(&profiles_);
        if(match_&&profiles_.preparationReady()) {
            try {
            const auto current=profiles_.manager().matchRom(match_->system,backendId(),core().cartridge()->sha256,match_->id);
            if(!current||current->decoder!=match_->decoder){profiles_.cancelPreparation();message_="Prepared visual discarded after decoder contract change";}
            }catch(const std::exception &e){message_=e.what();profiles_.cancelPreparation();}
        }
        if(match_&&profiles_.pollActivation(backendId(),match_->content,core().cartridge()->sha256,match_->id)) {
            pendingAnalysis_.reset();sceneDirty_=true;if(display_==Display::original)display_=Display::split;
            if(state_)profiles_.active()->advance(*state_,camera());
        }
        if(!mediaContextChanged_)pollReconstruction();
        if(reconstruction_->previewActive()){display_=Display::split;sceneDirty_=true;}
        const bool analysisPlayback=analysis_.drivesFrames();
        audioWorkspace().fastForward(analysisPlayback);
        cinematicWorkspace().fastForward(analysisPlayback);
        environmentWorkspace().fastForward(analysisPlayback);
        if(!mediaContextChanged_)analysis_.update(core(),profiles_.manager().root(),[&]{return analysisGraphics();},[&](const auto& bundle){activateAnalysis(bundle);},[&](InputState input){tick(input,core().paused()?StepMode::singleFrame:StepMode::running);},[&]{return state_&&state_->geometry?state_->geometry:graphics3D_?graphics3D_->extract(core()):std::shared_ptr<const Graphics3DFrame>{};});
        if(std::exchange(analysis_.timelineChanged,false)){if(decoder_)decoder_->reset();clearPlayback();if(auto* d=dynamic_cast<analysis::DeclarativeDecoder*>(decoder_.get());d&&graphics3D_)d->graphics(graphics3D_->extract(core()));state_=decoder_?decoder_->decode():std::nullopt;elapsed={};}
        if(analysisPlayback||analysis_.drivesFrames())return;
        if (reset) {
            if(!success(core().reset())){message_="Reset rejected; reload content after a failed state recovery";return;}
            states_.nativeReset();
            if (decoder_) { decoder_->reset(); }
            clearPlayback();
            elapsed = {};
        }
        if (pause) {
            static_cast<void>(core().paused() ? core().resume() : core().pause());
            audioWorkspace().pause(core().paused());
            cinematicWorkspace().pause(core().paused());
            environmentWorkspace().pause(core().paused());
            clock_.clear();
            sceneDirty_ = true;
            elapsed = {};
        }
        const auto& io = ImGui::GetIO();
        const bool input = focused_ && !io.WantTextInput && !io.WantCaptureKeyboard && !states_.blocksInput() && !ui::applicationUiOwnsInput();
        const auto stepInputs=[&](StepMode mode=StepMode::running){
            if(performanceInput_)tick(performanceInput_(std::get<std::uint64_t>(core().frameNumber())),mode);
            else {const auto ports=pad_.sample(input);tick(ports[0],mode,&ports);}};
        if (core().paused()) {
            renderAlpha_ = 1.F;
            if (step) { stepInputs(StepMode::singleFrame); }
        } else {
            for (auto count = clock_.advance(elapsed,4); count != 0; --count) { stepInputs(); }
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
            if(!saveRoot_.empty()&&consoles_.active()){
                ImGui::TextWrapped("%s",core().saveDiagnostic().c_str());
                ImGui::BeginDisabled(!core().saveFilesActive()||progress_.pending());
                if(ImGui::Button("Save Game Progress Now"))progress_.request({GameProgressWorkspace::Operation::save});
                ImGui::EndDisabled();
            }
            if(pendingAnalysis_&&ImGui::Button("Cancel staged profile"))cancelPendingAnalysis();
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
            ImGui::Checkbox("Project and Packages (Ctrl+Shift+P)", &projects_->visible);
            ImGui::Checkbox("Game Saves and Memory Cards",&progress_.visible);
            ImGui::Checkbox("Disc games and native tray",&discs_.visible);
            ImGui::Checkbox("Launch preflight report",&showPreflight_);
            ImGui::Checkbox("Memory", &debug_.memory);
            ImGui::SameLine();
            ImGui::Checkbox("Graphics", &debug_.graphics);
            ImGui::SameLine();
            ImGui::Checkbox("Alignment", &debug_.alignment);
            if(!showMenuTool_||menuTool_!=ui::Action::audio)audioWorkspace().panel();
            if(!showMenuTool_||menuTool_!=ui::Action::cinematics)cinematicWorkspace().panel();
            if(cinematicWorkspace().takeAnalysisRequest())analysis_.visible=true;
            if(!showMenuTool_||menuTool_!=ui::Action::environment)environmentWorkspace().panel();
            if(!showMenuTool_||menuTool_!=ui::Action::art)artWorkspace().panel(profiles_,match_?std::string_view(match_->id):std::string_view{},state_&&state_->sceneId?std::string_view(*state_->sceneId):std::string_view{});
            states_.panel();
            if (!showControllers_) {
                if (cart) { pad_.panel(core().systemInformation().controller,core().paused(),core().controllerMask()); }
                else if(!launchReport_.system.empty())pad_.panel(input::layout(launchReport_.system),true,0);
            }
            ImGui::TextUnformatted("F1 Overlay  F6 Reload  F7 View  F8 Graphics");
            ImGui::TextUnformatted("P Pause  . Step  R Reset");
        }
        ImGui::End();
        if(showMenuTool_) {
            if(ImGui::Begin("Presentation tools",&showMenuTool_)) {
                switch(menuTool_.value_or(ui::Action::audio)) {
                case ui::Action::audio:audioWorkspace().panel(true);break;
                case ui::Action::cinematics:cinematicWorkspace().panel(true);break;
                case ui::Action::environment:environmentWorkspace().panel(true);break;
                case ui::Action::art:
                    ImGui::SetNextItemOpen(true,ImGuiCond_Appearing);
                    artWorkspace().panel(profiles_,match_?std::string_view(match_->id):std::string_view{},state_&&state_->sceneId?std::string_view(*state_->sceneId):std::string_view{});break;
                default:break;
                }
            }ImGui::End();
        }
        if(showControllers_) {
            if(ImGui::Begin("Controller settings",&showControllers_)) {
                ImGui::SetNextItemOpen(true,ImGuiCond_Appearing);
                pad_.panel(consoles_.active()?core().systemInformation().controller:ControllerLayout::unavailable,
                    !consoles_.active()||core().paused(),consoles_.active()?core().controllerMask():0);
            }ImGui::End();
        }
        compatibility_->draw();
        projects_->draw();
        progress_.draw();
        discs_.draw();
        if(showPreflight_){
            if(ImGui::Begin("Launch preflight",&showPreflight_)){
                if(directRetry_) {
                    ImGui::TextWrapped("The selected game could not be opened.");
                    bool missingFirmware{};
                    for(const auto& finding:launchReport_.findings)if(finding.blocking) {
                        ImGui::TextWrapped("%s",finding.message.c_str());
                        if(finding.status=="MISSING_FIRMWARE") {
                            missingFirmware=true;
                            ImGui::TextWrapped("Required local BIOS filename: %s",finding.code.c_str());
                        }
                    }
                    if(missingFirmware) {
                        ImGui::TextWrapped("Select the required BIOS in its local folder. The existing loader still checks the supported filename and size; no files are copied or renamed.");
                        if(ImGui::Button("Select BIOS file..."))ui::chooseApplicationFile(ui::FileKind::firmware);
                    }
                    if(ImGui::Button("Choose another game..."))ui::chooseApplicationFile(ui::FileKind::game);
                    ImGui::TextWrapped("For a multi-file disc, select its complete supported CUE. No other folders are searched automatically.");
                }
                if(!directRetry_||ImGui::CollapsingHeader("Technical details")) {
                    ImGui::Text("%s | %s | %s",launchReport_.status.c_str(),launchReport_.system.c_str(),launchReport_.backend.c_str());
                    ImGui::TextWrapped("Exact content %s",launchReport_.sha256.c_str());
                    ImGui::TextWrapped("Backend %s, revision %s",launchReport_.version.c_str(),launchReport_.commit.c_str());
                    ImGui::Text("Inspection %.2f ms",launchReport_.milliseconds);
                    if(!message_.empty())ImGui::TextWrapped("%s",message_.c_str());
                    for(const auto&f:launchReport_.findings)ImGui::TextWrapped("%s / %s / %s: %s",f.status.c_str(),f.component.c_str(),f.code.c_str(),f.message.c_str());
                    ImGui::TextWrapped("This report checks configuration. It is not a full-game compatibility certificate. Private device attachment/checkpoints remain validated by the normal loader and Game Saves workspace.");
                }
                if(reviewedLaunch_&&launchReport_.ok()&&ImGui::Button("Launch reviewed configuration")){
                    std::snprintf(path_.data(),path_.size(),"%s",utf8(*reviewedLaunch_).c_str());load_=approvedLaunch_=true;
                }
            }ImGui::End();
        }
        if (state_) { profileUi_.inspector(profiles_, *state_); }
        if (consoles_.active()) { debug_.draw(core(), scene_, state_ ? &*state_ : nullptr); if(core().cartridge()&&!mediaContextChanged_)analysis_.draw(core()); if(core().cartridge()&&!mediaContextChanged_)reconstruction_->draw(profiles_,state_?&*state_:nullptr,original_,width_,height_); }
        if(consoles_.active() && core().cartridge() && reconstruction_->visible) {
            if(ImGui::Begin("Presentation capture (F10 workspace)"))captureUi_.draw();
            ImGui::End();
        }
    }
    void renderMilliseconds(double value) { costs_.render = value; }
    void observePerformance(double inputMilliseconds) {
        performanceFrame_.input=inputMilliseconds;
        if(consoles_.active()){const auto number=core().frameNumber();if(const auto *n=std::get_if<std::uint64_t>(&number))performanceFrame_.sourceFrame=*n;}
        performanceFrame_.snapshotAge=published_?milliseconds(*published_):0;
        performanceFrame_.backlogFrames=clock_.backlogFrames();performanceFrame_.discardedWallMilliseconds=clock_.discardedWallMilliseconds();
        renderer_.observePerformance(performanceFrame_);
    }
    const PerformanceFrame &performanceFrame()const{return performanceFrame_;}
    void performanceInput(std::function<InputState(std::uint64_t)> source){performanceInput_=std::move(source);}
    bool compatibilityPresented() const {return compatibility_->presented();}
    void setDisplay(Display mode) { display_ = mode; sceneDirty_ = true; }
    const ICartridgeBackend& backend() const noexcept { return *consoles_.active(); }
    ICartridgeBackend& backend() noexcept{return *consoles_.active();}
    std::string_view backendId() const noexcept { return consoles_.descriptor()->id; }
    const std::string& message() const noexcept { return message_; }
    bool flushSaveFiles(){
        if(!consoles_.active())return true;
        const auto saved=core().flushSaveData();
        if(success(saved))return true;
        message_=core().saveDiagnostic();std::cerr<<message_<<'\n';return false;
    }
    bool analysisPending() const noexcept {return pendingAnalysis_.has_value();}
    void cancelPendingAnalysis() {pendingAnalysis_.reset();message_="Staged activation cancelled; current profile retained";}
    std::string decodeDiagnostic() const {return decoder_?std::string(decoder_->diagnostic()):"no decoder";}
    const std::optional<FrameState>& frame() const noexcept { return state_; }
    const FrameCosts& costs() const noexcept { return costs_; }
    TextureId original() const noexcept { return original_; }
    ReconstructionWorkspace& reconstructionWorkspace(){return *reconstruction_;}
    ProfileRuntime& profileRuntime(){return profiles_;}
    ProfileUi& profileWorkspace(){return profileUi_;}
    ProjectWorkspace& projectWorkspace(){return *projects_;}
    GameProgressWorkspace& progressWorkspace(){return progress_;}
    ConsoleControllers& controllerWorkspace(){return pad_;}
    bool mappingCapturing()const noexcept{return pad_.capturing();}
    bool gameLoaded()const noexcept{return consoles_.active()&&core().cartridge();}
#ifdef MRR_CAPTURE_TESTING
    int qualifyDirectOpening(SDL_Window& window,const std::filesystem::path& root) {
#ifdef MRR_HAS_ARES
        require(!gameLoaded()&&compatibility_->scanRequests()==0,"Direct opening must start without a game or scan");
        require(ui::applicationPreferences()&&ui::applicationPreferences()->libraryDirectory.empty(),"Owned direct-opening fixture must not configure a library");
        const auto config=nlohmann::json::parse(project::readFile(root/"case.private.json",16384));
        const auto text=config.at("game").get<std::string>();const auto file=utf8Path(text);
        ui::validateLocalSelection(file);require(project::fileSha256(file,1024*1024)==signalYardSha256,"Exact original owned NES fixture required");
        const auto originalHash=project::fileSha256(file,1024*1024);
        for(unsigned n=0;n<3;++n){update({});require(renderer_.render(scene(),[&]{overlay();}),"Direct-opening Home render deferred");}
        require(!gameLoaded()&&compatibility_->scanRequests()==0,"Home initialized a game or scan");
        const auto drop=[&](const std::filesystem::path& path) {
            const auto bytes=utf8(path);SDL_Event event{};event.type=SDL_EVENT_DROP_FILE;event.drop.windowID=SDL_GetWindowID(&window);event.drop.data=bytes.c_str();
            ImGui_ImplSDL3_ProcessEvent(&event);require(keyboard(event),"Owned file drop was not handled by primary routing");update({});
        };
        drop(file);require(gameLoaded()&&core().cartridge()->sha256==signalYardSha256,"Direct file did not pass normal native loading: "+message_);
        require(display_==Display::original,"Direct opening without a selected remaster must retain original presentation");
        require(compatibility_->scanRequests()==0,"Direct opening requested a folder scan");
        for(unsigned n=0;n<100;++n)tick({});
        const auto number=std::get<std::uint64_t>(core().frameNumber());
        std::array<std::byte,2048> before{},after{};require(success(core().readMemory("cpu-ram",0,before)),"Owned source RAM observation unavailable");
        const auto video=std::get<VideoFrame>(core().videoFrame());const std::vector<std::byte> pixels(video.rgba8.begin(),video.rgba8.end());
        auto capture=scene();capture.captureSceneOnly=true;RgbaImage image;
        require(renderer_.render(capture,{},&image)&&!image.rgba.empty(),"Direct original presentation readback unavailable");
        require(select("signal-yard-modern"),"Compatible owned remaster was not selectable: "+message_);
        const auto selected=profiles_.active()->profile().id;
        require(!select("not-a-compatible-remaster")&&profiles_.active()->profile().id==selected,"Invalid remaster selection changed the active profile");
        setDisplay(Display::replacement);auto remastered=scene();remastered.captureSceneOnly=true;RgbaImage remasterImage;
        require(renderer_.render(remastered,{},&remasterImage)&&remasterImage.rgba.size()==image.rgba.size()&&remasterImage.rgba!=image.rgba,
                "Compatible owned remaster did not produce distinct actual presentation");
        setDisplay(Display::original);
        require(success(core().readMemory("cpu-ram",0,after))&&before==after&&number==std::get<std::uint64_t>(core().frameNumber()),"Rendering changed observed source RAM/frame");
        require(std::ranges::equal(pixels,std::get<VideoFrame>(core().videoFrame()).rgba8),"Rendering changed native video");
        const auto missing=root/"missing-local-file.nes";drop(missing);
        require(launchReport_.status=="MISSING_REQUIRED_MEDIA"&&gameLoaded()&&core().cartridge()->sha256==signalYardSha256,"Missing local file was not rejected gracefully");
        drop(root/"unsupported.txt");require(!launchReport_.ok()&&gameLoaded(),"Unsupported file replaced the current game");
        drop(root/"missing-bios.cue");
        require(!launchReport_.ok()&&std::ranges::any_of(launchReport_.findings,[](const auto& finding){
                    return finding.blocking&&finding.status=="MISSING_FIRMWARE"&&finding.code=="PSX_3.0(A).bin";
                })&&gameLoaded()&&core().cartridge()->sha256==signalYardSha256,
                "Missing firmware did not stop the owned disc before native loading");
        require(renderer_.render(scene(),[&]{overlay();}),"Missing firmware correction UI render deferred");
        require(success(core().readMemory("cpu-ram",0,after))&&before==after&&number==std::get<std::uint64_t>(core().frameNumber()),"Rejected media changed observed native RAM/frame");
        require(project::fileSha256(file,1024*1024)==originalHash&&compatibility_->scanRequests()==0,"Media changed or library was scanned");
        const auto recent=ui::RecentStore(root/"interface").load();
        require(recent.size()==1&&recent.front().path==file&&recent.front().sha256==signalYardSha256,"Successful direct open did not retain exact private reference");
        project::atomicJson(root,"direct-opening.private.json",{{"format","mrr-private-startup-report"},{"version",1},
            {"status","PASS"},{"noGameAtStartup",true},{"libraryConfigured",false},{"scanRequests",compatibility_->scanRequests()},
            {"ownedRomSha256",originalHash},{"normalPreflightAndLoader",true},{"originalPresentationReadback",true},
            {"compatibleOwnedRemasterReadbackDistinct",true},{"invalidRemasterRejected",true},
            {"missingFirmwareRejectedBeforeNativeLoad",true},{"ps1ExecutionExercised",false},
            {"missingAndUnsupportedRejected",true},{"ramBytesPerFrozenCheck",2048},{"sourceFrame",number},{"nativeVideoFrozen",true},
            {"sourceAndCopyUnchanged",true},{"recentReferencePersisted",true},{"stateApisExercised",false},
            {"validation",renderer_.validationEnabled()},
            {"scope","Owned SDL drop -> primary UI queue -> unmodified preflight/loader and normal NES execution. Native OS picker, physical drag-and-drop, fresh-process recent activation and remaster-selection UI remain separate qualifications."}});
        return 0;
#else
        static_cast<void>(window);static_cast<void>(root);throw std::runtime_error("Owned direct-opening case requires the existing ares NES backend");
#endif
    }
    bool inputFocused()const noexcept{return focused_;} // Existing frontend gate; read-only test observation.
#endif
    const launch::Report& launchInspection()const{return launchReport_;}
    void showLaunchInspection(){showPreflight_=true;}
    void showLibrary(){compatibility_->showLibrary();}
    void presentationChanged(){sceneDirty_=true;}
    void restart() { require(success(core().reset()),"Native restart failed");if(decoder_)decoder_->reset();clearPlayback(); }
    void pollReconstruction(){if(reconstruction_->update(profiles_,state_?&*state_:nullptr,[&]{return reconstructionObservation();},[&](std::string_view id){return select(id);}))sceneDirty_=true;}
    GameAnalysisUi& analysisWorkspace(){return analysis_;}
    ConsoleAudio& audioWorkspace(){return activePresentation_?activePresentation_->audio:audio_;}
    ConsoleCinematic& cinematicWorkspace(){return activePresentation_?activePresentation_->cinematic:cinematic_;}
    ConsoleEnvironment& environmentWorkspace(){return activePresentation_?activePresentation_->environment:environment_;}
    ConsoleArt& artWorkspace(){return activePresentation_?activePresentation_->art:art_;}
    ConsoleStates& statesWorkspace(){return states_;}
    std::uint64_t timelineGeneration()const{return timelineGeneration_;}
    scene_capture::Origin captureOrigin() const {
        const auto ctx=analysisContext();scene_capture::Origin o;
        o.system=ctx.console;o.backend=ctx.backend;o.backendVersion=std::string(consoles_.descriptor()->version);
        o.backendRevision=launchReport_.commit;o.gameSha256=ctx.romHash;
        o.session=captureSession_;
        o.timelineGeneration=timelineGeneration_;
        if(state_){o.observationFrame=state_->number;o.observedCamera=state_->camera;}
        if(previous_)o.previousObservationFrame=previous_->number;
        if(auto result=core().videoFrame();std::holds_alternative<VideoFrame>(result)){
            const auto& video=std::get<VideoFrame>(result);o.videoFrame=video.frame;o.videoBoundary=unsigned(video.boundary);
        }
        o.presentationSeconds=scene_.presentationSeconds;o.interpolationAlpha=renderAlpha_;
        o.provenance="Read-only adapter observation plus current renderer presentation; no semantic identity inferred";
        o.observationEvidence["decodedStateAvailable"]=state_.has_value();
        o.observationEvidence["rendererTextureFrame"]=textureFrame_?nlohmann::json(*textureFrame_):nlohmann::json();
        o.observationEvidence["nativeVideoPublicationTimestampAvailable"]=false;
        o.observationEvidence["captureTimestampIsNativePublicationTimestamp"]=false;
        if(state_)o.observationEvidence["decodedSourceFrame"]=state_->sourceFrame?nlohmann::json(*state_->sourceFrame):nlohmann::json();
        if(state_ && state_->geometry){
            o.geometryConfidence=std::array{"verified","partial","unsupported","unavailable"}.at(unsigned(state_->geometry->confidence));
            o.cameraConfidence=std::array{"direct-memory","command-stream","known-homebrew-debug","inferred","profile","unavailable"}.at(unsigned(state_->geometry->cameraProvenance));
            o.sourceGeometryComplete=state_->geometry->commandStreamComplete;
            o.observationEvidence["geometryReason"]=state_->geometry->reason;
            o.observationEvidence["geometrySourceFrame"]=state_->geometry->sourceFrame;
            o.observationEvidence["geometryGameFrame"]=state_->geometry->gameFrame;
            o.observationEvidence["droppedCommands"]=state_->geometry->dropped;
            o.observationEvidence["unsupportedCommands"]=state_->geometry->unsupportedCommands;
            o.observationEvidence["geometryProtocol"]=state_->geometry->protocol;
            for(const auto& draw:state_->geometry->draws)o.observationEvidence["sourceDrawProvenance"].push_back({
                {"source",draw.source},{"geometry",draw.geometry},{"texture",draw.texture},
                {"coordinateSpace",std::array{"model","world","view","clip","ndc","screen"}.at(unsigned(draw.space))},
                {"provenance",unsigned(draw.provenance)},{"normalProvenance",unsigned(draw.normalProvenance)},
                {"colorProvenance",unsigned(draw.colorProvenance)},{"uvProvenance",unsigned(draw.uvProvenance)}});
            o.observationEvidence["drawAssociationScope"]="observation-local source IDs and coordinate provenance; ambiguous IDs are not semantic world-object identities";
        }
        if(profiles_.active()) {
            const auto& profile=profiles_.active()->profile();
            nlohmann::json dependencies=nlohmann::json::array(),loadedIdentity=nlohmann::json::array();
            for(const auto& [path,identity]:profile.dependencies) {
                const auto relative=path.lexically_relative(originalProfileRoot_).generic_string();
                nlohmann::json dependency={{"relative",relative},{"loadedDependencyFingerprint",identity}};
                loadedIdentity.push_back(dependency);
                try{dependency["observedCurrentFileSha256"]=project::fileSha256(path,128ULL*1024*1024);}
                catch(const std::exception&){dependency["currentFileIdentityAvailable"]=false;}
                dependencies.push_back(std::move(dependency));
            }
            o.profileRevisions.push_back({{"id",profile.id},{"kind","active-visual"},
                {"dependencies",dependencies},{"revision",project::sha256(loadedIdentity.dump())},
                {"revisionScope","profile-manager recorded dependency fingerprints; current disk hashes are separate observations, captured GPU resource bytes have their own SHA-256 identities"}});
            for(const auto& decision:profiles_.active()->replacementDecisions())
                o.observationEvidence["replacementDecisions"].push_back({{"source",decision.source? nlohmann::json(*decision.source):nlohmann::json()},
                    {"rule",decision.rule},{"asset",decision.asset},{"action",decision.action},{"reason",decision.reason}});
        }
        if(const auto* p=projects_->currentProject()){o.projectId=p->document().id;o.projectRevision=p->savedRevision();}
        return o;
    }
    scene_capture::CaptureUi& captureWorkspace(){return captureUi_;}
    void processPresentationCapture() {
        if(!consoles_.active() || !core().cartridge()){captureUi_.reject("Load a supported game before capturing presentation.");return;}
        try{captureUi_.process(renderer_,scene(),captureOrigin());}catch(const std::exception& e){captureUi_.reject(e.what());}
    }
    bool processStateRequest(){
        const auto result=states_.update(profiles_.active()?profiles_.active()->profile().id:std::string_view{});
        audioWorkspace().stateBoundaryAudio(result.boundaryAudio);
        if(result.timelineChanged)restorePresentation(!result.blocked);
        else if(result.saved){state_.reset();previous_.reset();sceneDirty_=true;}
        return result.timelineChanged;
    }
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
        return compatibility::hardwareGraphics(core());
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
        auto decoder=std::make_unique<analysis::DeclarativeDecoder>(core(),analysisContext(),authored->decoder);
        if(graphics3D_)decoder->graphics(graphics3D_->extract(core()));
        auto decoded=decoder->decode();
        if(!decoded&&decoder->status()==DecodeStatus::waiting) {
            pendingAnalysis_=PendingAnalysis{*authored,std::move(decoder)};
            message_="Authored profile staged; waiting for its copied observations on subsequent game frames";
            return;
        }
        require(decoded.has_value(),decoder->diagnostic());
        require(profiles_.activate(authored->defaultVisual,backendId(),authored->content,core().cartridge()->sha256,authored->id),"Authored visual activation failed");
        pendingAnalysis_.reset();decoder_=std::move(decoder);match_=authored;state_=std::move(decoded);previous_.reset();profiles_.active()->advance(*state_,camera());profileUi_.refresh(profiles_.manager());display_=Display::split;sceneDirty_=true;
    }
private:
    const RenderScene& cinematicScene(){
        const bool environmentActive=display_!=Display::original && environmentWorkspace().presentationActive();
        const auto start=Clock::now();
        cinematicScene_=scene_;if(environmentActive)environmentWorkspace().apply(cinematicScene_,display_==Display::split);cinematicWorkspace().apply(cinematicScene_);
        if(display_!=Display::original){std::optional<FrameState> clockFrame;const FrameState *context=state_?&*state_:nullptr;
            if(!context&&consoles_.active()){const auto frame=core().frameNumber();if(const auto *number=std::get_if<std::uint64_t>(&frame)){const auto info=core().systemInformation();if(info.frameRateNumerator&&info.frameRateDenominator){clockFrame.emplace();clockFrame->number=*number;clockFrame->simulationSeconds=double(*number)*info.frameRateDenominator/info.frameRateNumerator;clockFrame->timelineGeneration=timelineGeneration_;context=&*clockFrame;}}}
            artWorkspace().apply(cinematicScene_,context,environmentWorkspace().state(),cinematicWorkspace().presentationActive());}
        if(environmentActive||cinematicScene_.art||artWorkspace().previewReady()){const auto cost=milliseconds(start);costs_.scene+=cost;performanceFrame_.scene+=cost;}
        return cinematicScene_;
    }
    ICartridgeBackend& core() noexcept { return *consoles_.active(); }
    const ICartridgeBackend& core() const noexcept { return backend(); }
    void originalPresentation(){
        auto original=std::make_unique<ProfileRuntime>(originalProfileRoot_,renderer_,atlas_,atlasTexture_);
        audioWorkspace().pause(true);pendingPresentation_.reset();
        pendingPresentationContract_.reset();pendingPresentationTarget_.reset();
        setDisplay(Display::original);profileCatalogDirty_=true;
        profiles_.swapPrepared(*original);activePresentation_.reset();
        art_.clear();environment_.unbind();cinematic_.unbind();audio_.unbind();
        if(consoles_.active()&&core().cartridge()){
            audio::Binding b{std::string(core().systemInformation().systemId),std::string(backendId()),
                backendId()=="ares"?"0aafd85789215e84e1e43415c07d4c88461b7899":"ea667ad79aa28409f034b1fd6da7304e1844750d",core().cartridge()->sha256};
            audio_.bind(b,false);cinematic_.bind(b,false);environment_.bind(b);
        }
        sceneDirty_=true;
    }
    void inspectFailedProgress(){
        if(saveRoot_.empty()||launchReport_.sha256.empty()||(consoles_.active()&&core().cartridge()))return;
        const auto identity=peripherals_.ps1GameSet?media::identity(*peripherals_.ps1GameSet):launchReport_.sha256;
        progress_.inspectGame(saveRoot_,launchReport_.backend,launchReport_.system,identity);progress_.visible=true;
    }
    void clearContent() {
        progress_.bind(nullptr);
        discs_.bind(nullptr);mediaContextChanged_=false;
        if(activePresentation_||pendingPresentation_)originalPresentation();
        artWorkspace().clear();
        states_.unbind();
        audioWorkspace().unbind();cinematicWorkspace().unbind();environmentWorkspace().unbind();
        geometry_.clear();
        observed_.clear();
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
    void clearPlayback(audio::Discontinuity reason=audio::Discontinuity::reset) {
        ++timelineGeneration_;
        primeRestoredEvents_=false;
        published_.reset();performanceFrame_={};
        pendingAnalysis_.reset();
        sceneDirty_ = true;
        state_.reset();
        previous_.reset();
        textureFrame_.reset();
        effects_.clear();
        lastEvent_ = 0;
        clock_.clear();
        renderAlpha_ = 1.F;
        costs_ = {};
        audioWorkspace().clear(reason);cinematicWorkspace().clear(reason==audio::Discontinuity::restore||reason==audio::Discontinuity::rewind);environmentWorkspace().clear();artWorkspace().resetTimeline();
        pad_.clear();
        debug_.reset();
        if (profiles_.active()) { profiles_.active()->reset(); }
    }
    void restorePresentation(bool rebuild=true){
        if(decoder_)decoder_->reset();
        graphicsExtractor_=makeGraphicsExtractor(core().systemInformation().systemId);
#ifdef MRR_HAS_ARES
        if(graphics3D_){
            if(core().systemInformation().systemId=="n64")graphics3D_=std::make_unique<N64GraphicsExtractor>();
            if(core().systemInformation().systemId=="ps1")graphics3D_=std::make_unique<Ps1GraphicsExtractor>();
        }
#endif
        geometry_.clear();observed_.clear();rig_={};cameraOverride_=0;
        profiles_.cancelPreparation();analysis_.discontinuity();reconstruction_->discontinuity();
        clearPlayback(audio::Discontinuity::restore);
        if(!rebuild)return;
        if(auto* d=dynamic_cast<analysis::DeclarativeDecoder*>(decoder_.get());d&&graphics3D_)d->graphics(graphics3D_->extract(core()));
        state_=decoder_?decoder_->decode():std::nullopt;
        primeRestoredEvents_=!state_;
        if(state_){state_->timelineGeneration=timelineGeneration_;for(const auto& event:state_->events)lastEvent_=std::max(lastEvent_,event.id);state_->events.clear();}
        cinematicWorkspace().observe(core(),state_?&*state_:nullptr,decoder_?decoder_->id():std::string_view{},true);
        environmentWorkspace().observe(core(),state_?&*state_:nullptr,decoder_?decoder_->id():std::string_view{},true);
        if(state_&&profiles_.active())profiles_.active()->advance(*state_,camera());
        sceneDirty_=true;
    }
    void appendEffects(const ProfilePresentation& active) {
        if (!atlas_ || !atlasTexture_) { return; }
        if(active.profile().ui&&active.profile().ui->reducedFlashing)return;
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
    scene_capture::CaptureUi captureUi_;
    const std::string captureSession_="native-session-"+std::to_string(Clock::now().time_since_epoch().count());
    std::unique_ptr<IGameStateDecoder> decoder_;
    std::optional<RomGameProfile> match_;
    std::optional<RomGameProfile> pendingPresentationContract_;
    std::optional<project::Target> pendingPresentationTarget_;
    struct PendingAnalysis { RomGameProfile profile;std::unique_ptr<analysis::DeclarativeDecoder> decoder; };
    std::optional<PendingAnalysis> pendingAnalysis_;
    ProfileRuntime profiles_;
    ProfileUi profileUi_;
    std::unique_ptr<ProjectWorkspace> projects_;
    GameProgressWorkspace progress_;
    PeripheralConfiguration peripherals_;
    launch::Report launchReport_;
    bool showPreflight_{};
    std::optional<ui::RecentFile> directFile_,directRetry_;
    bool directNeedsClose_{};
    std::filesystem::path openingProject_;
    bool showControllers_{};
    bool showMenuTool_{};
    std::optional<ui::Action> menuTool_;
    std::optional<std::filesystem::path> reviewedLaunch_;
    std::string reviewedMediaSha_;
    bool approvedLaunch_{};
    DiscWorkspace discs_;
    bool mediaContextChanged_{};
    GameAnalysisUi analysis_;
    std::unique_ptr<ReconstructionWorkspace> reconstruction_;
    std::unique_ptr<CompatibilityWorkspace> compatibility_;
    std::unique_ptr<IGraphicsExtractor> graphicsExtractor_;
    std::unique_ptr<IGraphics3DExtractor> graphics3D_;
    IRenderer& renderer_;
    GeometryPresentation geometry_;
    ObservedSpritePresentation observed_;
    const SpriteAtlas* atlas_;
    TextureId atlasTexture_{}, original_{};
    unsigned width_{}, height_{};
    std::optional<std::uint64_t> textureFrame_;
    std::optional<FrameState> state_, previous_;
    CameraRig rig_;
    RenderScene scene_;
    RenderScene cinematicScene_;
    std::vector<Burst> effects_;
    std::uint64_t lastEvent_{};
    std::uint64_t timelineGeneration_{};
    bool primeRestoredEvents_{};
    FixedStep clock_{1, 1};
    ConsoleArt art_;
    ConsoleEnvironment environment_;
    ConsoleCinematic cinematic_;
    ConsoleAudio audio_;
    std::filesystem::path originalProfileRoot_;
    bool presentationAudioEnabled_{};
    std::unique_ptr<ProjectPresentation> activePresentation_,pendingPresentation_;
    ConsoleStates states_;
    ConsoleControllers pad_;
    ConsoleDebugUi debug_;
    FrameCosts costs_;
    PerformanceFrame performanceFrame_;
    std::function<InputState(std::uint64_t)> performanceInput_;
    std::optional<Clock::time_point> published_;
    std::string requestedGame_, backendChoice_, systemChoice_, message_;
    std::filesystem::path firmwareRoot_;
    std::filesystem::path saveRoot_;
    std::array<char, 4096> path_{};
    Display display_ = Display::original;
    float renderAlpha_ = 1.F;
    bool interpolate_{};
    bool profileCatalogDirty_{};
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
    RgbaImage image;for(unsigned tab=0;tab<10;++tab){workspace.selectTab(tab);for(unsigned i=0;i<2;++i)require(renderer.render(session.scene(),[&]{session.overlay();},&image),"Authored Vulkan analysis panel render failed");}require(session.scene().sprites.size()>=2&&session.scene().sourceView,"Authored comparison omitted replacement or original framebuffer");
    require(renderer.render(session.scene(),{},&image),"Clean authored Vulkan capture failed");
    const auto output=root.parent_path()/"m11-authoring.ppm";std::ofstream file(output,std::ios::binary);file<<"P6\n"<<image.width<<' '<<image.height<<"\n255\n";for(std::size_t i=0;i<image.rgba.size();i+=4)file.write(reinterpret_cast<const char*>(image.rgba.data()+i),3);
    for(unsigned i=0;i<8;++i)session.tick({.right=true});require(session.frame()&&session.frame()->objects.front().transform.position.x>position.x,"Original emulator input no longer drives authored replacement");
    const auto activeFrame=session.frame()->number;auto invalid=bundle;invalid.gameId="missing-profile";bool rejected=false;try{session.activateAnalysis(invalid);}catch(const std::exception&){rejected=true;}require(rejected&&session.frame()&&session.frame()->number==activeFrame,"Failed activation did not preserve last valid scene");
    auto delayed=program;delayed.scene="m16-delayed-activation";
    for(auto& object:delayed.objects)for(auto& [role,m]:object.fields){(void)role;if(!m.constant)m.frameDelay=1;}
    const auto delayedBundle=authorProfile(delayed,session.analysisContext(),"m16-delayed-activation","M16 copied-history activation regression","sprite",256,240);
    exportProfile(root,delayedBundle);
    const auto unchanged=session.backend().frameNumber();require(success(session.backend().readMemory("cpu-ram",0,before)),"Cannot capture pre-staging RAM");
    const auto priorScene=session.frame()->sceneId;
    session.activateAnalysis(delayedBundle);
    require(session.analysisPending()&&session.frame()->sceneId==priorScene,"Delayed activation did not retain the current presentation");
    require(session.backend().frameNumber()==unchanged&&success(session.backend().readMemory("cpu-ram",0,after))&&before==after,"Staging advanced or modified native state");
    session.tick({.right=true});
    require(!session.analysisPending()&&session.frame()&&session.frame()->sceneId==delayed.scene,"Delayed activation did not publish after a normal game frame");
    require(std::get<std::uint64_t>(session.backend().frameNumber())==std::get<std::uint64_t>(unchanged)+1,"Activation introduced extra native execution");
    require(renderer.render(session.scene(),{},&image),"Delayed authored profile Vulkan render failed");
    session.activateAnalysis(delayedBundle);require(session.analysisPending(),"Repeated delayed activation was not staged");
    const auto cancelFrame=session.backend().frameNumber();session.cancelPendingAnalysis();
    require(!session.analysisPending()&&session.backend().frameNumber()==cancelFrame&&session.frame()->sceneId==delayed.scene,
        "Cancelling staged activation changed execution or presentation");
    std::cout<<"M11/M16 Vulkan acceptance passed: blind X/Y, held-out alignment, graphics, animation, schema reload, immediate and delayed activation with native authority.\nProfiles: "<<root<<"\nCapture: "<<output<<'\n';return 0;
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
    double assetLookupMs{};
    auto lookupBegin=Clock::now();
    const auto modules = matchAssets(groundSource, workspace.project.library);
    assetLookupMs+=milliseconds(lookupBegin);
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
            lookupBegin=Clock::now();const auto suggestions = matchAssets(source, workspace.project.library);
            assetLookupMs+=milliseconds(lookupBegin);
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
    const auto saveBegin=Clock::now();analysis::exportProfile(root, bundle);const auto validationSaveMs=milliseconds(saveBegin);
    const auto activateBegin=Clock::now();
    require(session.select("m12-reviewed-remaster"), session.message());
    const auto activationMs=milliseconds(activateBegin);
    session.setDisplay(Display::split);
    require(session.backend().frameNumber() == beforeFrame && success(session.backend().readMemory(region, 0, after)) &&
                before == after,
            "Profile generation/reload changed emulated gameplay");
    const auto profileMs = milliseconds(profileBegin);
    analysis::writeLocalJson(root,"m17-authoring-costs.json",Json{{"format","mrr-authoring-costs"},{"version",1},{"scenario",scenario},
        {"assetLookupMs",assetLookupMs},{"schemaValidationAndSaveMs",validationSaveMs},{"activationMs",activationMs},{"generationSaveActivationMs",profileMs},
        {"atlasBytes",baked.image.rgba.size()},{"bakingMs",baked.milliseconds},{"scope","Measured original native fixture workflow; CPU wall time, no productivity comparison or whole-game coverage claim"}}.dump(2));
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
            // M17 C: transfer a recipe, keep RAM bindings target-specific, then
            // explicitly review the matching fixture cells before activation.
            authoring::ProfileTemplate recipe;recipe.id="m17-original-tile-environment";recipe.kind="environment";
            recipe.author=pack.author;recipe.license=pack.license;recipe.systems={"nes-ntsc","master-system"};
            recipe.limitations="Fixture tile classification only; target addresses, unmatched cells and gameplay semantics are not transferred.";
            recipe.rules.push_back({"ground-platform","reconstruction",serializeRulePack(pack),{"tilemap","camera"},{"gameplay"},
                {"Review target original fixture tile identities and surface alignment; preserve unknown cells."}});
            ProfileManager manager(root);const auto seed=authoring::bootstrap(manager,session.analysisContext(),"m17-sms-inactive-template","SMS unbound template draft","spritesIn3d");
            const std::array<std::string,1> selected{"ground-platform"};
            const auto applied=authoring::applyTemplate(seed,recipe,selected,{"tilemap","camera"},{"gameplay"});
            require(applied.applied.size()==1&&applied.draft.program.objects.empty()&&!applied.draft.program.complete,
                "Template assigned source addresses or executable semantic mappings");
            authoring::saveDraft(root/"m17-sms-template-draft",applied.draft);
            const auto file=applied.draft.supplementaryJson.begin()->first;
            auto reviewed=parseRulePack(applied.draft.supplementaryJson.begin()->second);
            for(auto& rule:reviewed.rules) {
                require(rule.evidence.status==Status::suggested,"Cross-game template retained verified classification");
                rule.evidence.status=Status::accepted;rule.evidence.author="Original fixture acceptance reviewer";
                rule.evidence.notes="Explicitly checked target SMS original fixture tile classes, floor and platform layout; unmatched cells retained as unknown.";
            }
            analysis::writeLocalJson(root,file,serializeRulePack(reviewed));
            const auto templated=generateProfile(smsBase,"m17-reviewed-sms-template",{},workspace.project.library,workspace.project.review,file);
            smsGame["defaultVisual"]="m17-reviewed-sms-template";
            const auto authorityFrame=session.backend().frameNumber();
            const auto videoBefore=session.backend().videoFrame();require(std::holds_alternative<VideoFrame>(videoBefore),"SMS original video unavailable");
            const auto pixelsBefore=analysis::contentDigest(std::get<VideoFrame>(videoBefore).rgba8);
            analysis::exportProfile(root,{smsGame.dump(2),templated.json,"signal-relay-sms"});
            require(session.select("m17-reviewed-sms-template"),session.message());
            const auto videoAfter=session.backend().videoFrame();
            require(session.backend().frameNumber()==authorityFrame&&std::holds_alternative<VideoFrame>(videoAfter)&&
                analysis::contentDigest(std::get<VideoFrame>(videoAfter).rgba8)==pixelsBefore,"Template activation changed native frame/video");
            require(renderer.render(session.scene(),{}),"Reviewed SMS template did not render");
            for(unsigned n=0;n<16;++n)session.tick({.right=true});
            require(session.frame().has_value()&&renderer.render(session.scene(),{}),"SMS gameplay failed after explicit template review");
            std::cout<<"M17 C: address-free NES environment recipe -> inactive SMS draft -> explicit target review, native game bindings retained, export/reload and gameplay/Vulkan passed\n";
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

void characterNativeAcceptance(ConsoleSession &session,IRenderer &renderer,std::string_view system) {
    session.restart();for(unsigned i=0;i<80;++i)session.tick({});
    require(session.frame().has_value(),"Native character fixture did not restart");
    const std::string prefix(system),region=system=="n64"?"rdram":"cpu-ram";
    const auto regions=std::get<std::span<const MemoryRegion>>(session.backend().memoryRegions());
    const auto memory=std::ranges::find(regions,region,&MemoryRegion::id);require(memory!=regions.end(),"Character authority region missing");
    std::vector<std::byte> before(memory->size),after(memory->size);
    unsigned switches{},skeletalFrames{},spriteFrames{},attachmentFrames{},stateMatches{},policyHolds{},eventEffects{};double maxRootError{},animationMs{},attachmentMs{},attackSeconds{};
    std::set<std::string> states;std::set<unsigned> directions;
    Vec3 initial{};float minX=1e8F,maxX=-1e8F,minY=1e8F,maxY=-1e8F,minZ=1e8F,maxZ=-1e8F;
    constexpr unsigned inputFrames=144;
    for(unsigned i=0;i<inputFrames;++i) {
        InputState input;
        if(i<48&&session.frame()) {
            // Approach the original enemy through normal controls. This fixture
            // reports attack only when its own collision/combat accepts a hit.
            const auto &objects=session.frame()->objects;
            const auto p=objects.at(5).transform.position,e=objects.at(6).transform.position;
            input.left=p.x>e.x+.5F;input.right=p.x<e.x-.5F;input.up=p.z>e.z+.5F;input.down=p.z<e.z-.5F;
            input.secondary=(i/4)%2==0;input.triggerZ=input.secondary;
        } else {
            input.right=i<86;input.up=i>=86&&i<110;
            input.primary=i>=55&&i<61;
        }
        input.cameraRight=i>=65&&i<90;input.shoulderR=input.cameraRight;
        session.tick(input);if(!session.frame())continue;
        const auto &frame=*session.frame();require(frame.player.has_value(),"Character source player missing");
        const auto player=std::ranges::find(frame.objects,std::optional<ObjectId>(frame.player->object),&ObjectState::id);
        require(player!=frame.objects.end(),"Character source player identity lost");const auto position=player->transform.position;
        if(i==0)initial=position;
        minX=std::min(minX,position.x);maxX=std::max(maxX,position.x);minY=std::min(minY,position.y);maxY=std::max(maxY,position.y);minZ=std::min(minZ,position.z);maxZ=std::max(maxZ,position.z);
        const auto authorityFrame=session.backend().frameNumber();
        require(success(session.backend().readMemory(region,0,before)),"Cannot capture full character authority RAM");
        const auto video=std::get<VideoFrame>(session.backend().videoFrame());const std::vector<std::byte> sourceVideo(video.rgba8.begin(),video.rgba8.end());
        const std::vector<std::string_view> suffixes=i%8==0?std::vector<std::string_view>{"original-geometry","skeletal","baked","skeletal"}:
            std::vector<std::string_view>{(i/16)%2?"baked":"skeletal"};
        for(const auto suffix:suffixes) {
            const auto id=prefix+"-"+std::string(suffix);
            if(!session.profileRuntime().active()||session.profileRuntime().active()->profile().id!=id) {
                const bool selected=session.select(id);require(selected,session.message());
            }
            session.setDisplay(Display::replacement);const auto &scene=session.scene();
            require(renderer.render(scene,{}),"Native character acceptance render failed");++switches;
            if(std::string_view(suffix)=="skeletal") {
                const auto visual=std::ranges::find_if(scene.meshes,[&](const auto &m){return m.source==player->id&&bool(m.skin);});
                require(visual!=scene.meshes.end(),"Verified native skeletal player replacement missing");++skeletalFrames;
                const auto &tracks=session.profileRuntime().active()->characters().tracks;
                require(tracks.contains(*player->id),"Native character controller missing");const auto &track=tracks.at(*player->id);states.insert(track.state);
                require(track.confidence.starts_with("verified"),"Native character animation was inferred");
                const auto &timeline=session.profileRuntime().active()->characters();animationMs+=timeline.evaluationMs;attachmentMs+=timeline.attachmentMs;
                const auto desired=track.state=="strike"?"attack":track.state;
                const auto &playback=track.playback.diagnostics();
                if(desired=="attack")require(playback.current=="attack","Verified melee hit did not start its configured attack clip");
                if(playback.current==desired)++stateMatches;
                else {
                    const auto &profile=session.profileRuntime().active()->profile();const auto keys=profile.identify(frame,*player);const auto resolved=profile.resolve(keys);
                    require(resolved.appearance&&resolved.appearance->character,"Character mapping unavailable during priority hold");
                    const auto &rules=resolved.appearance->character->states;const auto current=std::ranges::find_if(rules,[&](const auto &r){return r.second.clip==playback.current;});
                    const auto requested=rules.find(track.state);
                    require(current!=rules.end()&&requested!=rules.end()&&!current->second.loop&&current->second.priority>requested->second.priority&&
                        playback.reason.starts_with("priority hold"),"Character clip differs without a configured one-shot hold");++policyHolds;
                }
                if(playback.current=="attack")attackSeconds=std::max(attackSeconds,playback.seconds);
                if(track.events.contains("melee"))++eventEffects;
                const auto &pose=track.pose;require(!pose.empty(),"Native character pose missing");
                maxRootError=std::max(maxRootError,double(std::sqrt(dot(pose[0].translation,pose[0].translation))));
                require(visual->transform.position.x==position.x&&visual->transform.position.z==position.z&&
                    visual->transform.position.y==(player->actor?player->actor->bounds.min.y:position.y),"Skeletal replacement feet anchor drifted from source");
                const auto originalDraws=std::ranges::count_if(scene.meshes,[&](const auto &m){return m.source==player->id&&!m.skin&&!m.local;});
                require(originalDraws==0,"Character source geometry not suppressed");
                attachmentFrames+=unsigned(std::ranges::any_of(scene.meshes,[&](const auto &m){return m.source==player->id&&m.local.has_value();}));
            } else if(std::string_view(suffix)=="baked") {
                const auto sprite=std::ranges::find(scene.sprites,player->id,&SpriteInstance::source);
                require(sprite!=scene.sprites.end(),"Native baked player replacement missing");++spriteFrames;directions.insert(sprite->direction);
                require(std::ranges::any_of(scene.sprites,[&](const auto &s){return s.source&&s.source!=player->id&&s.directionCount==8;}),"Native baked enemy missing");
                require(std::ranges::none_of(scene.meshes,[&](const auto &m){return m.source==player->id&&!m.local;}),"Baked character source geometry not suppressed");
            }
            require(session.backend().frameNumber()==authorityFrame&&success(session.backend().readMemory(region,0,after))&&before==after,"Presentation switch changed native frame or RAM");
            const auto now=std::get<VideoFrame>(session.backend().videoFrame());
            require(now.rgba8.size()==sourceVideo.size()&&std::equal(sourceVideo.begin(),sourceVideo.end(),now.rgba8.begin()),"Presentation changed native video");
        }
    }
    require(skeletalFrames>0&&spriteFrames>0&&maxRootError<1e-5,"Native character acceptance incomplete/root drift");
    require(states.contains("attack"),"Native source did not accept the attack input");
    require(eventEffects>0,"Verified native melee event was not observed by the visual character");
    require(policyHolds>0&&attackSeconds>.1,"Verified hit did not produce a continuing presentation-only attack clip");
    std::cout<<"M18 movement ranges "<<system<<": X "<<maxX-minX<<", Y "<<maxY-minY<<", Z "<<maxZ-minZ<<", direction bins "<<directions.size()<<"\n";
    require(maxX-minX>.05F&&maxY-minY>.05F&&maxZ-minZ>.05F&&directions.size()>1,"Native full-axis/camera sprite direction acceptance incomplete");
    auto &runtime=session.profileRuntime();const auto id="m18-local-roundtrip-"+std::to_string(Clock::now().time_since_epoch().count());
    const auto path=runtime.manager().saveCopy(runtime.active()->profile(),id);static_cast<void>(path);
    require(runtime.manager().prepare(id)->rules.size()==runtime.active()->profile().rules.size(),"Character profile save/reload failed");
    const auto previewAuthority=session.backend().frameNumber();
    const bool retargetSelected=session.select(prefix+"-retarget");require(retargetSelected,session.message());
    auto *retargeted=runtime.active();const auto settings=nlohmann::json::parse(retargeted->profile().sourceJson).at("rules").at(0).at("appearance").at("character").dump();
    auto &workspace=session.reconstructionWorkspace();workspace.visible=true;workspace.selectTab(6);workspace.selectCharacterPreview("rig","walk",settings);
    auto preview=session.scene();workspace.preview(preview,*session.frame(),retargeted);
    require(!preview.sourceView&&std::ranges::count_if(preview.meshes,[](const auto &m){return bool(m.skin)&&!m.source;})==5,"Retargeted character viewer did not evaluate the selected rig");
    RgbaImage previewCapture;
    for(unsigned uiFrame=0;uiFrame<3;++uiFrame){workspace.selectTab(6);require(renderer.render(preview,[&]{session.overlay();},&previewCapture),"Retargeted character authoring preview failed to render");}
    std::filesystem::create_directories("out/m18");std::ofstream previewFile("out/m18/"+prefix+"-character-panel.ppm",std::ios::binary);
    previewFile<<"P6\n"<<previewCapture.width<<" "<<previewCapture.height<<"\n255\n";for(std::size_t at=0;at<previewCapture.rgba.size();at+=4)previewFile.write(reinterpret_cast<const char*>(previewCapture.rgba.data()+at),3);
    workspace.closeCharacterPreview();workspace.visible=false;
    require(session.backend().frameNumber()==previewAuthority&&success(session.backend().readMemory(region,0,after))&&before==after,"Retarget preview changed native authority");
    std::cout<<"M18 "<<system<<": "<<skeletalFrames<<" skeletal, "<<spriteFrames<<" baked presentations, "<<switches<<" frozen-frame comparisons over "<<inputFrames<<" input frames; full "<<region<<" "<<before.size()<<" bytes, native RGBA and frame count unchanged; local root error "<<maxRootError<<"; "<<directions.size()<<" direction bins; "<<attachmentFrames<<" joint-attachment frames; states";
    for(const auto &state:states)std::cout<<" "<<state;std::cout<<"; profile roundtrip and Character panel passed; source initial "<<initial.x<<","<<initial.y<<","<<initial.z<<"\n";
    std::cout<<"M18 "<<system<<" character metrics: raw source/current-clip matches "<<stateMatches<<"/"<<skeletalFrames<<", configured one-shot holds "<<policyHolds<<", longest sampled attack "<<attackSeconds<<" s; root/feet anchor error 0; snapshot mapping/evaluation/palette "<<animationMs/skeletalFrames<<" ms, attachment composition "<<attachmentMs/skeletalFrames<<" ms; "<<eventEffects<<" presentations retained a verified melee event timestamp\n";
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
    ConsoleControllers keyboard;
    const std::string title(relay.empty() ? (nes ? "signal-yard" : "sky-dock") : relay);
    const std::array modes{title + "-2d", title + "-hybrid", title + "-3d"};
    for (unsigned i = 0; i < 320 && !session.frame(); ++i) { session.tick({}); }
    require(session.frame().has_value(), "Homebrew decoder never reached ready");
    const auto start = session.frame()->objects.front().transform.position;
    SDL_Event bind{};
    bind.type = SDL_EVENT_KEY_DOWN;
    bind.key.scancode = SDL_SCANCODE_J;
    keyboard.bindKey(ConsoleControllers::primary);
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
    ConsoleControllers gamepad;
    SDL_Event added{};
    added.type = SDL_EVENT_GAMEPAD_ADDED;
    added.gdevice.which = device.id;
    gamepad.event(added, true);
    gamepad.assignFirstDevice();
    static_cast<void>(gamepad.consume(true));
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
int nativePerformance(ConsoleSession &session,IRenderer &renderer,SDL_Window &window,const std::filesystem::path &content,std::string system,unsigned seconds,bool original) {
    for(unsigned i=0;i<80;++i)session.tick({});
    require(session.frame().has_value(),"Native performance fixture unavailable");
    const std::string region=system=="n64"?"rdram":"cpu-ram";const std::size_t bytes=system=="n64"?4194304:2097152;
    std::vector<std::byte> before(bytes),after(bytes);PerformanceHistory history;
    const auto started=Clock::now();auto last=started;unsigned rendered{},ramChecks{},profileChanges{},resets{},reloads{},resizes{};
    unsigned nextReset=15,nextReload=30,nextResize=10;double nativeMs{},maximumBacklog{},discardedWall{};std::uint64_t executed{},skippedVisual{};
    unsigned nextFullscreen=45,fullscreenRestored{},fullscreenTests{},fullscreenCompleted{},fullscreenSkipped{};
    unsigned replacementPresentations{},skeletalPresentations{},spritePresentations{};
    std::vector<nlohmann::json> resources;
    // Exercise pause, frozen rendering, single-step and resume through ordinary controls.
    const auto command=[&](SDL_Scancode key){SDL_Event e{};e.type=SDL_EVENT_KEY_DOWN;e.key.scancode=key;session.keyboard(e);session.update({});};
    const auto currentFrame=[&]{return std::get<std::uint64_t>(session.backend().frameNumber());};
    auto initial=currentFrame();command(SDL_SCANCODE_P);require(session.backend().paused(),"Native pause failed");
    require(renderer.render(session.scene(),{}),"Paused scene failed");require(currentFrame()==initial,"Paused render advanced native frame");
    command(SDL_SCANCODE_PERIOD);require(currentFrame()==initial+1,"Single-step executed wrong frame count");command(SDL_SCANCODE_P);
    session.performanceInput([seconds](std::uint64_t frame){InputState input;if(seconds>=15){input.right=frame%240<120;input.left=!input.right;input.primary=frame%180<15;input.shoulderL=frame%240<30;}return input;});
    do {
        SDL_Event event;while(SDL_PollEvent(&event)){if(event.type==SDL_EVENT_QUIT||(event.type==SDL_EVENT_KEY_DOWN&&event.key.scancode==SDL_SCANCODE_ESCAPE))throw std::runtime_error("Native benchmark cancelled");}
        const auto now=Clock::now();const auto oldFrame=currentFrame();session.update(std::chrono::duration_cast<std::chrono::nanoseconds>(now-std::exchange(last,now)));
        const auto frame=currentFrame();require(frame>=oldFrame,"Unexpected native timeline rewind");executed+=frame-oldFrame;
        if(frame>oldFrame+1)skippedVisual+=frame-oldFrame-1;
        if(frame>oldFrame)nativeMs+=session.costs().emulator;
        if(rendered%120==0){const auto id=system+(rendered%360==0?"-skeletal":rendered%360==120?"-baked":"-retarget");require(session.select(id),"Timed profile activation failed");++profileChanges;}
        session.setDisplay(original?Display::original:Display::replacement);
        auto scene=session.scene();if(rendered%240>=120){auto requested=graphicsPreset(Quality::high);requested.enabled=true;scene.graphics=requested;}
        if(!scene.sourceView){++replacementPresentations;if(std::ranges::any_of(scene.meshes,[](const auto &m){return bool(m.skin);}))++skeletalPresentations;if(std::ranges::any_of(scene.sprites,[](const auto &s){return s.source&&s.directionCount==8;}))++spritePresentations;}
        session.observePerformance(0);const auto metrics=session.performanceFrame();maximumBacklog=std::max(maximumBacklog,metrics.backlogFrames);discardedWall=std::max(discardedWall,metrics.discardedWallMilliseconds);history.add("snapshot-age-ms",metrics.snapshotAge);
        const auto authority=session.backend().frameNumber();
        const bool check=rendered%30==0;std::vector<std::byte> video;
        if(check){require(success(session.backend().readMemory(region,0,before)),"Authority RAM unavailable");auto v=std::get<VideoFrame>(session.backend().videoFrame());video.assign(v.rgba8.begin(),v.rgba8.end());}
        const auto renderStart=Clock::now();bool presented{};for(unsigned retry=0;retry<8&&!presented;++retry){presented=renderer.render(scene,{});if(!presented)SDL_Delay(1);}require(presented,"Native timed render deferred after retries");history.add("render-call",milliseconds(renderStart));
        require(session.backend().frameNumber()==authority,"Rendering executed gameplay");
        if(check){require(success(session.backend().readMemory(region,0,after))&&before==after,"Timed presentation mutated RAM");auto v=std::get<VideoFrame>(session.backend().videoFrame());require(std::equal(video.begin(),video.end(),v.rgba8.begin(),v.rgba8.end()),"Timed presentation mutated native video");++ramChecks;}
        const auto c=session.costs();history.add("scene",metrics.scene);
        if(frame>oldFrame){history.add("native-last-step-incl-handoff",c.emulator);history.add("extraction",c.graphics);history.add("decoding",c.decoder);history.add("animation-mapping",c.animationMapping);
            if(c.native){history.add("native-core",c.native->core);history.add("snapshot-copy",c.native->snapshot);}}
        if(auto gpu=renderer.gpuFrameMilliseconds())history.add("GPU-prior-frame",*gpu);
        ++rendered;const auto age=milliseconds(started)/1000.;
        if(seconds>=60&&age>=nextFullscreen&&age+3<seconds){
            const auto *mode=SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(&window));
            if(mode&&mode->w<=4096&&mode->h<=4096&&SDL_SetWindowFullscreen(&window,true)){++fullscreenTests;fullscreenRestored=nextFullscreen+2;}else ++fullscreenSkipped;
            nextFullscreen+=45;renderer.resize();
        }
        if(fullscreenRestored&&age>=fullscreenRestored){require(SDL_SetWindowFullscreen(&window,false),"Fullscreen restore failed");fullscreenRestored=0;++fullscreenCompleted;renderer.resize();}
        if(age>=nextResize){SDL_SetWindowSize(&window,resizes%2?1152:960,resizes%2?720:600);renderer.resize();nextResize+=10;++resizes;}
        if(age>=nextReload){require(session.load(content),"Repeated native load failed");for(unsigned i=0;i<80;++i)session.tick({});nextReload+=30;nextReset=(unsigned(age)/15+1)*15;++reloads;last=Clock::now();}
        else if(age>=nextReset){session.restart();for(unsigned i=0;i<80;++i)session.tick({});nextReset+=15;++resets;last=Clock::now();}
        if(rendered%120==0){auto s=renderer.resourceStatistics();const auto memory=processMemoryStatistics();if(resources.size()<8192)resources.push_back({{"seconds",age},{"meshes",s.meshes},{"textures",s.textures},{"meshBytes",s.meshBytes},{"textureBytes",s.textureBytes},{"processWorkingSet",memory.workingSet},{"privateCommit",memory.privateCommit}});require(s.meshes<=64&&s.textures<=256,"Native resource budget exceeded");}
    }while(milliseconds(started)<seconds*1000.);
    if(fullscreenRestored){require(SDL_SetWindowFullscreen(&window,false),"Final fullscreen restore failed");++fullscreenCompleted;}
    require(original||(replacementPresentations&&skeletalPresentations),"Timed acceptance did not exercise skeletal replacement presentation");
    if(!original&&seconds>=15)require(spritePresentations>0,"Timed acceptance did not exercise baked sprites");
    const auto path=std::filesystem::path("test-results/milestone19")/("native-"+system+"-"+std::to_string(Clock::now().time_since_epoch().count())+".json");std::filesystem::create_directories(path.parent_path());history.exportJson(path,renderer.deviceName());
    auto report=nlohmann::json::parse(std::ifstream(path));report["system"]=system;report["actualSeconds"]=milliseconds(started)/1000.;report["executedScheduledFrames"]=executed;report["presentations"]=rendered;report["ramVideoFrozenChecks"]=ramChecks;report["ramBytesPerCheck"]=bytes;report["profiles"]=profileChanges;report["resets"]=resets;report["reloads"]=reloads;report["resizes"]=resizes;report["resourceSamples"]=resources;report["nativeCostLastStepSumMs"]=nativeMs;report["validation"]=renderer.validationEnabled();report["pauseStepResume"]=true;report["snapshotQueueCapacity"]=2;
    report["maximumBacklogFrames"]=maximumBacklog;report["discardedWallMillisecondsPeakSinceReset"]=discardedWall;report["skippedVisualNativeFrames"]=skippedVisual;report["fullscreenEntries"]=fullscreenTests;report["fullscreenRoundtrips"]=fullscreenCompleted;report["fullscreenUnavailableOrOver4096"]=fullscreenSkipped;report["inputPattern"]=seconds>=15?"native-frame-indexed ordinary direction/jump/shoulder script":"neutral";
    report["warmupNativeSteps"]=80*(1+resets+reloads);report["singleStepNativeSteps"]=1;
    report["presentation"]=original?"original":"replacement";report["replacementPresentations"]=replacementPresentations;report["skeletalPresentations"]=skeletalPresentations;report["spritePresentations"]=spritePresentations;
    const auto rate=session.backend().systemInformation();const auto caps=renderer.graphicsCapabilities();
    report["rateNumerator"]=rate.frameRateNumerator;report["rateDenominator"]=rate.frameRateDenominator;report["build"]=MRR_BENCHMARK_CONFIGURATION;report["driverVersion"]=caps.driverVersion;report["apiVersion"]=caps.apiVersion;report["contentSha256"]=session.backend().cartridge()->sha256;report["timingWindowCapacity"]=PerformanceHistory::capacity;
    std::ofstream(path)<<report.dump(2)<<'\n';std::cout<<"Native timed "<<system<<": "<<report["actualSeconds"]<<" seconds, "<<rendered<<" presentations, "<<executed<<" scheduled frames, "<<ramChecks<<" frozen RAM/video checks; report "<<path<<'\n';return 0;
}
} // namespace

int uiNativeGpuSmoke(ConsoleSession& session,IRenderer& renderer,SDL_Window& window){
    const auto folder=std::filesystem::path("test-results/milestone20")/(renderer.validationEnabled()?"native-gpu-validation":"native-gpu-release");std::filesystem::create_directories(folder);
    session.setDisplay(Display::replacement);unsigned decoded{},checks{},composites{},menus{},dialogues{},switches{},contactPoses{};std::set<double> health,ammo;double mappingMs{},uiMs{};RgbaImage image;ProfileUi editor;nlohmann::json resources=nlohmann::json::array();
    const auto capture=[&](const RenderScene& scene){RgbaImage result;for(unsigned retry=0;retry<8;++retry)if(renderer.render(scene,{},&result))return result;throw std::runtime_error("UI20 GPU capture deferred");};
    const auto save=[&](std::string_view name,const RgbaImage& pixels){std::ofstream out(folder/(std::string(name)+".rgba"),std::ios::binary);const std::array<std::uint32_t,2> wh{pixels.width,pixels.height};out.write(reinterpret_cast<const char*>(wh.data()),sizeof(wh));out.write(reinterpret_cast<const char*>(pixels.rgba.data()),std::streamsize(pixels.rgba.size()));};
    for(unsigned i=0;i<400;++i){
        InputState input;input.right=i<190;input.primary=i==24||i==54||i==212||i==240;input.secondary=i==160||i==216||i==220||i==224;input.start=i==200||i==232;input.down=i==204||i==208;input.up=i==236;
        session.tick(input);
        if(i==40||i==60||i==80||i==100||i==120||i==140||i==180||i==190){const std::map<unsigned,std::string> choices{{40,"interface-2x"},{60,"interface-3x"},{80,"interface-4x"},{100,"interface-8x"},{120,"interface-arbitrary"},{140,"interface-hybrid"},{180,"interface-16to32"},{190,"interface-enhanced"}};std::array<std::byte,2048> oldRAM{},newRAM{};require(success(session.backend().readMemory("cpu-ram",0,oldRAM)),"Profile-switch source read failed");const auto oldFrame=session.backend().frameNumber();const bool chosen=session.select(choices.at(i));require(chosen,"UI20 visual switch failed: "+session.profileRuntime().message());require(success(session.backend().readMemory("cpu-ram",0,newRAM))&&oldRAM==newRAM&&session.backend().frameNumber()==oldFrame,"Visual profile switch changed native game state");++switches;}
        std::array<std::byte,2048> before{},after{};require(success(session.backend().readMemory("cpu-ram",0,before)),"UI20 RAM read failed");const auto frame=session.backend().frameNumber();const auto source=std::get<VideoFrame>(session.backend().videoFrame());const std::vector<std::byte> video(source.rgba8.begin(),source.rgba8.end());
        auto scene=session.scene();scene.captureSceneOnly=true;image=capture(scene);
        if(i%40==0){const auto r=renderer.resourceStatistics();resources.push_back({{"step",i},{"textures",r.textures},{"meshes",r.meshes},{"applicationTextureBytes",r.textureBytes},{"applicationMeshBytes",r.meshBytes},{"targetBytes",renderer.renderTimings().targetBytes},{"textureUploads",r.textureUploads}});}
        require(success(session.backend().readMemory("cpu-ram",0,after))&&before==after&&session.backend().frameNumber()==frame,"UI20 rendering changed native RAM/frame");const auto final=std::get<VideoFrame>(session.backend().videoFrame());require(std::equal(video.begin(),video.end(),final.rgba8.begin(),final.rgba8.end()),"UI20 rendering changed native video");++checks;
        if(!session.frame())continue;++decoded;const auto& state=*session.frame();require(scene.ui&&!renderer.renderTimings().uiFallback,"UI20 source UI fell back unexpectedly");mappingMs+=session.costs().scene;uiMs+=renderer.renderTimings().uiPreparation;
        if(state.objects[1].actor->action==ActorAction::attack){++contactPoses;require(std::ranges::any_of(state.events,[](const auto& event){return event.type==GameplayEventType::damage;}),"Authored boss contact pose lacked native damage event");}
        if(i==244){editor.showEnhancedEditor();auto withEditor=scene;withEditor.captureSceneOnly=false;require(renderer.render(withEditor,[&]{editor.inspector(session.profileRuntime(),state);},&image),"Enhanced 2D authoring workspace failed to render");save("authoring",image);}
        for(const auto& e:state.ui->elements){if(e.id=="health")health.insert(*e.value);if(e.id=="ammo")ammo.insert(*e.value);if(e.id=="menu"&&e.visible)++menus;if(e.id=="dialogue"&&e.visible)++dialogues;}
        if(state.objects[0].visible&&state.objects[1].visible&&i!=180){require(std::ranges::count(scene.sprites,std::optional<ObjectId>{1},&SpriteInstance::source)==1,"UI20 player components were not replaced once");require(std::ranges::count(scene.sprites,std::optional<ObjectId>{2},&SpriteInstance::source)==1,"UI20 boss components were not replaced once");if(i<180||i>=190)require(std::ranges::count(scene.sprites,std::optional<ObjectId>{3},&SpriteInstance::source)==4,"Unrelated source OAM components were suppressed");++composites;}
        if(i==30||i==160||i==163||i==209||i==213||i==217||i==221||i==241||i==244)save("frame-"+std::to_string(i),image);
        if(i==213){auto unavailable=state;unavailable.ui.reset();RenderScene missing;missing.camera=scene.camera;missing.pixels=scene.pixels;missing.originalFrame=scene.originalFrame;missing.captureSceneOnly=true;session.profileRuntime().active()->apply(missing,unavailable,unavailable,1,false);auto fallback=capture(missing);auto native=missing;native.ui.reset();native.sourceView=native.originalFrame;auto expected=capture(native);require(fallback.rgba==expected.rgba&&fallback.width==expected.width&&fallback.height==expected.height,"UI20 unavailable dialogue did not preserve native frame byte-for-byte");save("semantic-fallback",fallback);}
        if(i==220){require(SDL_SetWindowSize(&window,1260,540),"UI20 wide resize failed");renderer.resize();}
    }
    require(decoded>300&&health.size()>1&&ammo.size()>1&&menus&&dialogues&&composites>100&&contactPoses>0,"UI20 source/renderer acceptance coverage missing");
    const auto frozen=session.backend().frameNumber();auto paused=capture(session.scene());auto repeated=capture(session.scene());require(paused.rgba==repeated.rgba&&session.backend().frameNumber()==frozen,"Frozen native UI changed between presentations");
    session.restart();for(unsigned i=0;i<20;++i)session.tick({});require(session.frame()&&session.frame()->ui->elements[0].value==3,"UI20 restart retained stale health");(void)capture(session.scene());
    nlohmann::json report={{"source","Exact original UI20 source program, ordinary 400-step input recipe"},{"sha256",uiDemoSha256},{"decodedFrames",decoded},{"presentations",checks},{"frozenRAMVideoFrameChecks",checks},{"RAMBytesPerCheck",2048},{"verifiedCompositeFrames",composites},{"retainedUnrelatedComponents",4},{"healthStates",health},{"ammoStates",ammo},{"menuFrames",menus},{"dialogueFrames",dialogues},{"profileSwitches",switches},{"sceneMeanMs",mappingMs/decoded},{"UIprepareMeanMs",uiMs/decoded},{"nativeReset",true},{"frozenUI",true},{"semanticFallbackByteIdentical",true},{"saveState","Not exercised by this legacy fixture; see Milestone 23.5 qualification"},{"nativeColors","Original frame preserved; observed source components use explicit authored index colors"},{"validation",renderer.validationEnabled()}};
    report["bossAuthoredContactPoses"]=contactPoses;report["bossAttackPhase"]="Unavailable: contact pose is an authored reaction to an exact native damage counter; native attack animation phase is not claimed";report["authoringWorkspaceRendered"]=true;
    report["resourceSamples"]=resources;report["resourceScope"]="Application-owned Vulkan images/meshes/targets; excludes complete driver/core allocations";
    std::ofstream(folder/"report.json")<<report.dump(2)<<'\n';std::cout<<"UI20 native GPU passed: "<<decoded<<" decoded, "<<checks<<" full RAM/native video/frame frozen comparisons, composite suppression, original-component retention, native HUD/menu/dialogue, profile switches, restart and semantic fallback.\n";return 0;
}

int sceneCaptureAcceptance(ConsoleSession& session,IRenderer& renderer,std::string_view system,
                           const std::filesystem::path& caseFile={},const std::filesystem::path& reportFile={}) {
    auto& core=session.backend();
    const auto folder=std::filesystem::absolute("out/m27-native-capture")/(std::string(system)+"-"+std::to_string(Clock::now().time_since_epoch().count()));
    std::filesystem::create_directories(folder);std::string phase="startup";
    try {
        unsigned steps=100;bool retail=!caseFile.empty();
        if(retail){const auto config=nlohmann::json::parse(project::readFile(caseFile,1024*1024));
            require(core.cartridge()->sha256==config.at("sha256").get<std::string>(),"Private capture media identity mismatch");
            steps=config.value("captureFrames",600U);require(steps>0 && steps<=3600,"Private capture frame budget");}
        for(unsigned i=0;i<steps;++i)session.tick({.right=!retail&&i<20});
        session.setDisplay(Display::replacement);
        auto frozen=[&] {
            nlohmann::json j;
            const auto regions=std::get<std::span<const MemoryRegion>>(core.memoryRegions());
            for(const auto& region:regions)if(region.id=="cpu-ram" || region.id=="wram") {
                require(region.size<=16*1024*1024,"Native capture RAM budget");
                std::vector<std::byte> memory(region.size);require(success(core.readMemory(region.id,0,memory)),"Native capture RAM read");
                j["ram"]=project::sha256({reinterpret_cast<const char*>(memory.data()),memory.size()});j["ramBytes"]=memory.size();j["ramRegion"]=region.id;j["ramView"]=unsigned(region.view);j["selectedBank"]=region.selectedBank;
            }
            const auto v=std::get<VideoFrame>(core.videoFrame());const auto a=std::get<AudioSamples>(core.audioSamples());
            j["video"]=project::sha256({reinterpret_cast<const char*>(v.rgba8.data()),v.rgba8.size()});
            j["pcm"]=project::sha256({reinterpret_cast<const char*>(a.interleaved.data()),a.interleaved.size_bytes()});
            j["frame"]=std::get<std::uint64_t>(core.frameNumber());j["videoFrame"]=v.frame;j["videoBoundary"]=unsigned(v.boundary);
            return j;
        };
        const auto authority=frozen();unsigned checks{};
        auto unchanged=[&]{require(frozen()==authority,"Presentation capture changed published native RAM/video/PCM/frame");++checks;};
        auto scene=renderer.presentationSnapshot(session.scene());scene.captureSceneOnly=true;
        phase="source-render";RgbaImage image;require(renderer.render(scene,{},&image),"Native capture source render deferred");unchanged();
        auto origin=session.captureOrigin();origin.observationEvidence["expectedReadbackSha256"]=project::sha256({reinterpret_cast<const char*>(image.rgba.data()),image.rgba.size()});
        origin.observationEvidence["viewportWidth"]=image.width;origin.observationEvidence["viewportHeight"]=image.height;
        phase="snapshot";auto packet=scene_capture::take(scene,origin,{[&](auto id){return renderer.captureTexture(id);},[&](auto id){return renderer.captureMesh(id);}});unchanged();
        require(packet->completeResources(),"Native scene resource closure incomplete");
        phase="write";scene_capture::write(folder/"scene.mrrscene",packet);unchanged();
        auto reopened=scene_capture::read(folder/"scene.mrrscene");unchanged();
        phase="restored-render";scene_capture::Loaded loaded(renderer,reopened);RgbaImage restored;
        auto restoredScene=loaded.scene();restoredScene.captureSceneOnly=true;
        require(renderer.render(restoredScene,{},&restored),"Restored native presentation deferred");
        require(image.width==restored.width && image.height==restored.height && image.rgba==restored.rgba,"Captured GPU presentation differs from immutable restored scene");unchanged();
        scene_capture::writeScreenshot(folder/"replacement.png",image);unchanged();
        phase="screenshot-native";
        if(scene.originalFrame){const auto native=renderer.captureTexture(scene.originalFrame->texture);require(bool(native),"Native surface copy missing");scene_capture::writeScreenshot(folder/"original.png",native->image);unchanged();}
        auto split=scene;if(split.originalFrame){split.sourceView=split.originalFrame;split.sourceView->mode=SourceViewMode::split;RgbaImage pixels;require(renderer.render(split,{},&pixels),"Native split screenshot deferred");scene_capture::writeScreenshot(folder/"split.png",pixels);unchanged();}
        auto noUi=scene;noUi.ui.reset();RgbaImage clean;require(renderer.render(noUi,{},&clean),"Native no-UI screenshot deferred");scene_capture::writeScreenshot(folder/"no-ui.png",clean);unchanged();
        phase="user-capture-controls";
        auto& controls=session.captureWorkspace();controls.outputDirectory(folder/"controls");controls.requestCapture();
        require(controls.pending(),"Capture button action was not queued");controls.process(renderer,scene,origin);unchanged();
        const auto deadline=Clock::now()+std::chrono::seconds(15);while(controls.writing()&&Clock::now()<deadline)SDL_Delay(1);
        require(!controls.writing()&&std::filesystem::is_regular_file(controls.lastCapture()),"User-facing asynchronous capture did not publish");
        require(scene_capture::read(controls.lastCapture())->completeResources(),"User-facing capture closure incomplete");
        controls.screenshotMode(true,true);SDL_Event hotkey{};hotkey.type=SDL_EVENT_KEY_DOWN;hotkey.key.scancode=SDL_SCANCODE_PRINTSCREEN;
        require(scene_capture::routeCaptureKey(hotkey,controls)&&controls.pending(),"Print Screen did not route to the existing capture workflow");
        controls.process(renderer,scene,origin);unchanged();
        controls.screenshotMode(false,false);controls.screenshot();controls.process(renderer,scene,origin);unchanged();
        auto interfaceScene=scene;interfaceScene.captureSceneOnly=false;RgbaImage interfaceImage;
        require(renderer.render(interfaceScene,[&]{ImGui::SetNextWindowSize({650,600});if(ImGui::Begin("Capture controls acceptance")){ImGui::SetNextItemOpen(true);controls.draw();}ImGui::End();},&interfaceImage),"Capture controls did not render");
        scene_capture::writeScreenshot(folder/"capture-controls.png",interfaceImage);unchanged();
        nlohmann::json report={{"status","passed"},{"system",system},{"capture",(folder/"scene.mrrscene").string()},
            {"frame",authority},{"authorityChecks",checks},{"nativeStateCalls",0},{"nativeStepsForCapture",0},
            {"restoredPresentationByteIdentical",true},{"meshes",packet->scene.meshes.size()},{"sprites",packet->scene.sprites.size()},
            {"textures",packet->textures.size()},{"geometryResources",packet->meshes.size()},{"validation",renderer.validationEnabled()},
            {"worldComplete",false},{"readbackSha256",origin.observationEvidence["expectedReadbackSha256"]}};
        report["captureButtonWorkflow"]=true;report["printScreenWorkflow"]=true;report["screenshotPreviewRendered"]=true;
        report["retailCapture"]=retail;report["geometryClosureAvailable"]=!packet->meshes.empty();
        report["coverageScope"]=packet->scene.meshes.empty()&&packet->scene.sprites.empty()?"static native surface only; no recovered scene geometry or whole-world claim":"captured presentation instances only; no whole-world claim";
        std::ofstream(folder/"report.json")<<report.dump(2)<<'\n';
        if(!reportFile.empty()){const auto output=std::filesystem::absolute(reportFile);project::safeRoot(output.parent_path());require(!std::filesystem::exists(output),"Private capture report exists");project::atomicJson(output.parent_path(),output.filename().generic_string(),report);}
        std::cout<<"M27 capture passed: "<<folder.string()<<'\n';return 0;
    }catch(const std::exception& e){std::ofstream(folder/"failed.json")<<nlohmann::json{{"status","failed"},{"phase",phase},{"error",e.what()}}.dump(2);throw;}
}

int launchWorkflowAcceptance(ConsoleSession&session,IRenderer&renderer,const std::filesystem::path&destination){
    auto&core=session.backend();
    require(core.cartridge()&&core.systemInformation().systemId=="nes-ntsc"&&core.cartridge()->sha256=="9f0eae1d16e1ddb6f08f2c4925e7989d7a6ba7d93987bdb6e04af6b5a67d2421","Launch workflow acceptance requires the existing original NES fixture");
    require(session.launchInspection().ok(),"Positive launch preflight failed");
    require(std::ranges::any_of(session.launchInspection().findings,[](const auto&f){return f.code=="installed-view"&&!f.blocking;}),"Installed exact-target package was not inspected");
    auto hash=[](std::span<const std::byte>b){const auto h=cartridgeSha256({reinterpret_cast<const std::uint8_t*>(b.data()),b.size()});require(bool(h),"Native observation hash");return*h;};
    auto frozen=[&]{std::array<std::byte,2048>ram{};require(success(core.readMemory("cpu-ram",0,ram)),"Published full NES RAM");
        const auto v=std::get<VideoFrame>(core.videoFrame());const auto a=std::get<AudioSamples>(core.audioSamples());
        return nlohmann::json{{"ram",hash(ram)},{"video",hash(v.rgba8)},{"pcm",hash(std::as_bytes(a.interleaved))},
            {"frame",std::get<std::uint64_t>(core.frameNumber())},{"videoFrame",v.frame},{"width",v.width},{"height",v.height},
            {"sampleRate",a.sampleRate},{"channels",a.channels},{"boundary",int(v.boundary)}};
    };
    unsigned frozenChecks{};
    auto presentation=[&]{const auto before=frozen();session.update(std::chrono::nanoseconds{});static_cast<void>(renderer.render(session.scene(),[&]{session.overlay();}));require(frozen()==before,"Launch/package presentation changed native published observations");++frozenChecks;};
    for(unsigned i=0;i<60;++i){session.tick({});presentation();}
    const auto until=Clock::now()+std::chrono::seconds(45);
    while((!session.profileRuntime().active()||session.profileRuntime().active()->profile().id!="signal-yard-modern")&&Clock::now()<until){presentation();SDL_Delay(1);}
    require(session.profileRuntime().active()&&session.profileRuntime().active()->profile().id=="signal-yard-modern","Installed package did not activate: "+session.projectWorkspace().status());
    const auto beforeMismatch=frozen();bool incompatibleRejected=false;
    project::Document wrong;wrong.target={"nes-ntsc","ares","v148","0aafd85789215e84e1e43415c07d4c88461b7899",{std::string(64,'f')}};
    try{session.projectWorkspace().activate({},wrong);}catch(const std::exception&){incompatibleRejected=true;}
    require(incompatibleRejected&&frozen()==beforeMismatch,"Incompatible target was not safely rejected");++frozenChecks;
    std::array<std::byte,36>beforeMovement{},afterMovement{};require(success(core.readMemory("cpu-ram",0x300,beforeMovement)),"Original game telemetry");
    for(unsigned i=0;i<60;++i){session.tick({.right=true});presentation();}
    require(success(core.readMemory("cpu-ram",0x300,afterMovement))&&beforeMovement[9]!=afterMovement[9],"Original native player did not move");
    const auto authority=frozen();RgbaImage original,remaster;
    session.setDisplay(Display::original);for(unsigned i=0;i<4&&original.rgba.empty();++i)static_cast<void>(renderer.render(session.scene(),{},&original));
    session.setDisplay(Display::replacement);for(unsigned i=0;i<4&&remaster.rgba.empty();++i)static_cast<void>(renderer.render(session.scene(),{},&remaster));
    require(!original.rgba.empty()&&!remaster.rgba.empty()&&original.rgba!=remaster.rgba,"Original/remaster presentation comparison failed");require(frozen()==authority,"Presentation switch changed native observations");++frozenChecks;
    auto report=nlohmann::json::parse(session.launchInspection().serialize());report["format"]="mrr-m26-application-launch";report["installedPackageActivated"]=true;
    report["originalNativeGameplayAdvanced"]=true;report["originalAndRemasterDifferent"]=true;report["frozenAuthorityChecks"]=frozenChecks;report["nativeStateCalls"]=0;report["scope"]="Existing original NES fixture, exact pinned backend target, installed M25 package through production launch, registry activation and Vulkan views. Full 2-KiB published main RAM, native RGBA/PCM/frame frozen around presentation updates. No full-game or hidden-state equivalence claim.";
    report["incompatibleTargetRejected"]=incompatibleRejected;
    require(!std::filesystem::exists(destination),"New launch evidence destination required");std::filesystem::create_directories(destination.parent_path());project::atomicJson(destination.parent_path(),destination.filename().generic_string(),report);return 0;
}
#ifdef MRR_CAPTURE_TESTING
int experienceInputAcceptance(ConsoleSession& session,IRenderer& renderer,SDL_Window& window,const std::filesystem::path& report) {
    auto& core=session.backend();
    int gamepadCount{};auto* gamepads=SDL_GetGamepads(&gamepadCount);SDL_free(gamepads);
    require(gamepadCount==0,"Owned M29 keyboard fixture requires no attached physical or virtual gamepads");
    require(ui::applicationUiEnabled()&&core.cartridge()&&core.systemInformation().systemId=="nes-ntsc"&&
        core.cartridge()->sha256=="9f0eae1d16e1ddb6f08f2c4925e7989d7a6ba7d93987bdb6e04af6b5a67d2421",
        "M29 input acceptance requires the existing original Signal Yard NES fixture and real application shell");
    require(!std::filesystem::exists(report),"New M29 input evidence destination required");
    nlohmann::json trace=nlohmann::json::array(),events=nlohmann::json::array();std::string failure;
    const auto frame=[&] {
        const auto value=core.frameNumber();require(std::holds_alternative<std::uint64_t>(value),"Native frame identifier unavailable");
        return std::get<std::uint64_t>(value);
    };
    const auto buttons=[&] {
        // Existing owned source: Buttons is the first ZEROPAGE byte ($0000)
        // in homebrew/nes-demo/demo.s and nrom.cfg. Read only via public API.
        std::array<std::byte,1> value{};require(success(core.readMemory("cpu-ram",0,value)),"Native input-latch observation unavailable");
        return std::to_integer<unsigned>(value[0]);
    };
    const auto routeEvents=[&](std::string_view phase) {
        SDL_Event event;
        while(SDL_PollEvent(&event)){
            ImGui_ImplSDL3_ProcessEvent(&event);session.keyboard(event);
            if(events.size()<128&&(event.type==SDL_EVENT_WINDOW_FOCUS_GAINED||event.type==SDL_EVENT_WINDOW_FOCUS_LOST||
                ((event.type==SDL_EVENT_KEY_DOWN||event.type==SDL_EVENT_KEY_UP)&&
                 (event.key.scancode==SDL_SCANCODE_RIGHT||event.key.scancode==SDL_SCANCODE_F1))))
                events.push_back({{"phase",phase},{"event",event.type},
                    {"frontendFocused",session.inputFocused()},{"windowInputFocus",bool(SDL_GetWindowFlags(&window)&SDL_WINDOW_INPUT_FOCUS)},
                    {"wantKeyboard",ImGui::GetIO().WantCaptureKeyboard},{"wantText",ImGui::GetIO().WantTextInput},
                    {"navigationActive",ImGui::GetIO().NavActive},{"applicationOwnsInput",ui::applicationUiOwnsInput()}});
        }
    };
    const auto iterate=[&](std::string_view phase) {
        routeEvents(phase);
        const auto& io=ImGui::GetIO();
        const auto frontendFocused=session.inputFocused(),wantsKeyboard=io.WantCaptureKeyboard,wantsText=io.WantTextInput;
        session.update(std::chrono::nanoseconds(16666667));
        require(renderer.render(session.scene(),[&]{session.overlay();}),"Actual native UI presentation deferred");
        const auto value=buttons();trace.push_back({{"phase",phase},{"sourceFrame",frame()},
            {"fixtureButtons",value},{"applicationOwnsInput",ui::applicationUiOwnsInput()},
            {"frontendFocused",frontendFocused},{"windowInputFocus",bool(SDL_GetWindowFlags(&window)&SDL_WINDOW_INPUT_FOCUS)},
            {"wantKeyboard",wantsKeyboard},{"wantText",wantsText}});return value;
    };
    const auto key=[&](SDL_Scancode code,bool down,SDL_Keymod modifiers=SDL_KMOD_NONE) {
        SDL_Event event{};event.type=down?SDL_EVENT_KEY_DOWN:SDL_EVENT_KEY_UP;event.key.windowID=SDL_GetWindowID(&window);
        event.key.scancode=code;event.key.key=SDL_GetKeyFromScancode(code,modifiers,true);event.key.mod=modifiers;
        require(SDL_PushEvent(&event),"Owned application input event rejected");
    };
    std::uint64_t begin{},end{};bool rightObserved=false;
    try {
        // Readiness renders only the current scene/UI. It does not update or
        // step the core, preserving the original source-frame test boundaries.
        require(renderer_tests::awaitOwnedWindowFocus(window,[&]{
            routeEvents("window-readiness");
            require(renderer.render(session.scene(),[&]{session.overlay();}),"Owned native UI readiness render deferred");
        }),"Owned native UI test requires actual foreground focus; no source frames were advanced during readiness");
        for(unsigned n=0;n<120;++n)iterate("warmup");
        begin=frame();
        require(ui::applicationUiOwnsInput(),"Application menu did not own initial input");
        key(SDL_SCANCODE_RIGHT,true);
        for(unsigned n=0;n<12;++n)require((iterate("menu-held-right")&1)==0,"Menu navigation leaked Right to the original NES input latch");
        key(SDL_SCANCODE_F1,true,SDL_KMOD_CTRL);iterate("close-menu-held-right");key(SDL_SCANCODE_F1,false);
        for(unsigned n=0;n<12;++n) {
            require((iterate("await-held-release")&1)==0,"Held menu input leaked after closing");
            require(ui::applicationUiOwnsInput(),"Menu release latch cleared while Right remained held");
        }
        key(SDL_SCANCODE_RIGHT,false);
        for(unsigned n=0;n<4;++n)iterate("release");
        require(!ui::applicationUiOwnsInput(),"Game input did not resume after release");
        require(SDL_GetWindowFlags(&window)&SDL_WINDOW_INPUT_FOCUS,"Owned native UI test lost foreground focus before new game input");
        key(SDL_SCANCODE_RIGHT,true);
        for(unsigned n=0;n<12;++n)rightObserved|=(iterate("game-right")&1)!=0;
        require(rightObserved,"A new accepted Right press did not reach the original NES input latch");
        key(SDL_SCANCODE_RIGHT,false);for(unsigned n=0;n<4;++n)iterate("game-release");end=frame();
        require(end>begin,"Native source did not continue through application navigation");
    }catch(const std::exception& e){failure=e.what();end=frame();}
    auto data=nlohmann::json{{"format","mrr-private-startup-report"},{"version",1},
        {"case","M29 native application menu input"},{"status",failure.empty()?"PASS":"FAIL"},{"failure",failure},
        {"fixtureSha256",core.cartridge()->sha256},{"backend","ares"},{"revision","0aafd85789215e84e1e43415c07d4c88461b7899"},
        {"initialObservedSourceFrame",begin},{"finalObservedSourceFrame",end},{"rightObservedInGame",rightObserved},
        {"trace",trace},{"inputEvents",events},{"stateApisRequestedByTest",0},{"validation",renderer.validationEnabled()},
        {"scope","Existing original NES fixture, normal core initialization and scheduled update path, owned SDL keyboard events and read-only input-latch/source-frame observations. No emulator/state/game/timing patch; not retail compatibility or physical controller qualification."}};
    project::atomicJson(report.parent_path(),report.filename().generic_string(),data);
    require(failure.empty(),failure);return 0;
}
#endif
int runConsole(SDL_Window& window, IRenderer& renderer, const std::filesystem::path& root, const ConsoleRunOptions& options) {
    if(!options.experienceReport.empty())require(options.nesDemo&&options.rom.empty()&&options.noSaves&&
        !options.controllerRoot.empty()&&!options.projectRoot.empty()&&!options.stateRoot.empty(),"Owned M29 input acceptance requires explicit isolated UI/controller/project/state roots and no saves");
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
    if(!options.stateSmoke.empty()||!options.stateCase.empty()){sessionRoot=std::filesystem::absolute("out/m235-state-ui")/("profiles-"+std::to_string(Clock::now().time_since_epoch().count()));std::filesystem::create_directories(sessionRoot);for(const auto* folder:{"systems","games","visuals","assets","environments","audio","cinematics"})std::filesystem::copy(root/folder,sessionRoot/folder,std::filesystem::copy_options::recursive);}
    if(options.environmentSmoke||!options.environmentCase.empty()){sessionRoot=std::filesystem::absolute("out/m23-environment-private")/("profiles-"+std::to_string(Clock::now().time_since_epoch().count()));std::filesystem::create_directories(sessionRoot);for(const auto* folder:{"systems","games","visuals","assets","environments","audio"})std::filesystem::copy(root/folder,sessionRoot/folder,std::filesystem::copy_options::recursive);}
    if(options.cinematicSmoke){sessionRoot=std::filesystem::absolute("out/m22-cinematic-ui")/("profiles-"+std::to_string(Clock::now().time_since_epoch().count()));std::filesystem::create_directories(sessionRoot);for(const auto* folder:{"systems","games","visuals","assets","cinematics"})std::filesystem::copy(root/folder,sessionRoot/folder,std::filesystem::copy_options::recursive);}
    if(options.audioSmoke){sessionRoot=std::filesystem::absolute("out/m21-audio-ui")/("profiles-"+std::to_string(Clock::now().time_since_epoch().count()));std::filesystem::create_directories(sessionRoot/"assets");std::filesystem::copy(root/"audio",sessionRoot/"audio",std::filesystem::copy_options::recursive);std::filesystem::copy(root/"assets/audio",sessionRoot/"assets/audio",std::filesystem::copy_options::recursive);}
    if(options.analysisSmoke||!options.reconstructionSmoke.empty()){sessionRoot=std::filesystem::absolute(options.reconstructionSmoke.empty()?"out/m11-authoring-smoke":"out/m12-reconstruction-smoke")/("profiles-"+std::to_string(Clock::now().time_since_epoch().count()));std::filesystem::create_directories(sessionRoot);std::filesystem::copy(root,sessionRoot,std::filesystem::copy_options::recursive);}
    if(options.reconstructionSmoke=="2d"||options.reconstructionSmoke=="reuse"){
        auto game=nlohmann::json::parse(analysis::readLocalJson(sessionRoot/"games/signal-yard.json"));game["id"]="m12-composite-game";game["name"]="Original composite sprite fixture";game["romHashes"]=nlohmann::json::array({signalYardCompositeSha256});game["defaultVisual"]="m12-composite-source";
        auto visual=nlohmann::json::parse(analysis::readLocalJson(sessionRoot/"visuals/signal-yard-hybrid.json"));visual["id"]="m12-composite-source";visual["name"]="Composite source baseline";visual["game"]="m12-composite-game";
        analysis::writeLocalJson(sessionRoot,"games/m12-composite-game.json",game.dump(2));analysis::writeLocalJson(sessionRoot,"visuals/m12-composite-source.json",visual.dump(2));
    }
    // Authoring/audio buffers belong to the application, not the native core's call stack.
    std::unique_ptr<ControllerApplicationAcceptance> controllerCase;
    if(!options.controllerProcess.empty()){
        require((options.controllerProcess=="write"||options.controllerProcess=="read")&&!options.controllerRoot.empty()&&!options.saveRoot.empty()&&!options.rom.empty(),"Controller process acceptance requires write/read and explicit private save/controller/media paths");
        controllerCase=std::make_unique<ControllerApplicationAcceptance>(options.controllerProcess=="write");
    }
    auto sessionStorage=std::make_unique<ConsoleSession>(renderer, sessionRoot, atlas ? &*atlas : nullptr, atlasTexture, options);
    auto& session=*sessionStorage;
    std::filesystem::path demo = options.nesDemo ? "signalyard.nes" : "skydock.gb";
    if(options.uiDemo)demo="interface.nes";
    if(options.audioDemo)demo="audio.nes";
    if(options.cinematicDemo)demo="cinematic.nes";
    if(options.reconstructionSmoke=="2d"||options.reconstructionSmoke=="reuse")demo="signalyard-composite.nes";
    std::string_view relayProfile;
    if (!options.relayDemo.empty()) {
#ifdef MRR_HAS_ARES
        if (options.relayDemo == "n64") {
            demo = "ModernRetro3dRendererN64Demo.z64";
            if(options.cinematicN64)demo="ModernRetro3dRendererN64Cinematic.z64";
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
    auto path = options.rom.empty() ? demoAtlasPath().parent_path().parent_path() / "homebrew" / demo : options.rom;
    if(!options.gameSet.empty()&&options.rom.empty()){
        const auto set=media::parse(project::readFile(options.gameSet,64*1024));path=set.discs.at(set.current).path;
    }
    if(controllerCase)controllerCase->prepare(session.controllerWorkspace(),project::fileSha256(path,2*1024*1024));
    const bool loaded = !options.openLibrary && !options.openHome && session.load(path,!options.launchReport.empty());
    ui::applicationGameActive(loaded);
    if(options.openLibrary)session.showLibrary();
#ifdef MRR_CAPTURE_TESTING
    if(!options.directOpeningCase.empty())return session.qualifyDirectOpening(window,options.directOpeningCase);
    if(!options.experienceLibraryReport.empty()) {
        require(options.openLibrary&&options.noSaves&&!options.projectRoot.empty(),"Owned library-entry scope");
        for(unsigned n=0;n<3;++n){session.update({});require(renderer.render(session.scene(),[&]{session.overlay();}),"Owned library presentation deferred");}
        const auto ready=session.projectWorkspace().storageReady();
        const auto report=nlohmann::json{{"format","mrr-private-startup-report"},{"version",1},{"case","M29 primary library transition"},
            {"projectStorageReady",ready},{"gameLoaded",session.gameLoaded()},{"status",ready&&!session.gameLoaded()?"PASS":"FAIL"},
            {"projectStatus",session.projectWorkspace().status()},{"validation",renderer.validationEnabled()},
            {"scope","Actual primary Home keyboard navigation to existing library; same isolated project-root ownership; no game selected or loaded."}};
        require(!std::filesystem::exists(options.experienceLibraryReport),"New transition evidence required");
        project::atomicJson(options.experienceLibraryReport.parent_path(),options.experienceLibraryReport.filename().generic_string(),report);
        require(ready&&!session.gameLoaded(),"Library transition did not acquire its existing authoring storage or loaded media unexpectedly");return 0;
    }
#endif
    if(!options.launchReport.empty()){
        session.showLaunchInspection();RgbaImage capture;
        for(unsigned i=0;i<4&&capture.rgba.empty();++i)static_cast<void>(renderer.render(session.scene(),[&]{session.overlay();},&capture));
        require(!capture.rgba.empty(),"Launch report Vulkan readback unavailable");
        auto report=nlohmann::json::parse(session.launchInspection().serialize());report["desktopReportRendered"]=true;report["nativeExecution"]=false;report["nativeStateCalls"]=0;
        require(!std::filesystem::exists(options.launchReport),"Launch report destination already exists");std::filesystem::create_directories(options.launchReport.parent_path());
        project::atomicJson(options.launchReport.parent_path(),options.launchReport.filename().generic_string(),report);return 0;
    }
    if(loaded&&options.uiDemo)session.setDisplay(Display::replacement);
    if(loaded&&options.artDemo){session.select(options.relayDemo=="n64"?"n64-art":options.relayDemo=="ps1"?"ps1-art":"interface-art");session.artWorkspace().visible=true;session.setDisplay(Display::replacement);}
    if(loaded&&!options.stateSmoke.empty())session.setDisplay(Display::replacement);
    if(loaded&&options.environmentDemo){session.environmentWorkspace().load(sessionRoot/"environments/n64-authored-environment.json");session.select("n64-sprites");session.setDisplay(Display::replacement);}
    if(loaded&&!options.environmentCase.empty())session.setDisplay(Display::replacement);
    if(loaded&&!options.artCase.empty())session.setDisplay(Display::replacement);
    if(loaded&&options.artCinematicSmoke)session.setDisplay(Display::replacement);
    if(loaded&&!options.artVisual.empty())require(session.select(options.artVisual),"Explicit art visual profile unavailable: "+session.profileRuntime().message());
    if (options.smoke) {
#ifdef MRR_CAPTURE_TESTING
        if(!options.experienceReport.empty()){require(loaded,"Original NES fixture did not load");return experienceInputAcceptance(session,renderer,window,options.experienceReport);}
#endif
#ifdef MRR_HAS_PROJECT_ACCEPTANCE
        if(options.projectSmoke)return projectNativeAcceptance(session.backend(),renderer,session.profileRuntime(),session.reconstructionWorkspace(),session.projectWorkspace(),[&]()->ConsoleAudio&{return session.audioWorkspace();},root,[&](InputState input){session.tick(input);},[&]{return session.scene();},[&]{session.presentationChanged();});
#endif
        require(loaded, "Could not load the packaged homebrew ROM: " + session.message());
        if(!options.sceneCaptureSmoke.empty())return sceneCaptureAcceptance(session,renderer,options.sceneCaptureSmoke,options.sceneCaptureCase,options.sceneCaptureReport);
        if(!options.launchAcceptance.empty())return launchWorkflowAcceptance(session,renderer,options.launchAcceptance);
        if(controllerCase){
            require(session.backend().graphicsCapture(options.progressCapture),"Controller observation selection rejected");
            return controllerCase->run(session.backend(),session.controllerWorkspace(),session.progressWorkspace(),renderer,options.controllerReport,
                [&](const std::array<InputState,4>&ports){session.tick(ports[0],StepMode::running,&ports);},[&]()->const RenderScene&{return session.scene();},[&]{session.overlay();});
        }
        if(options.artCinematicSmoke)return artCinematicAcceptance(session.artWorkspace(),session.cinematicWorkspace(),session.backend(),renderer,[&](InputState input){session.tick(input);},[&]{return session.scene();});
        if(options.artSmoke)return artNativeAcceptance(session.artWorkspace(),session.profileRuntime(),session.statesWorkspace(),session.backend(),renderer,sessionRoot,[&](InputState input){session.tick(input);},[&]{return session.scene();},[&](std::string_view id){return session.select(id);},[&]{return session.frame();});
        if(!options.artCase.empty())return artRetailAcceptance(session.artWorkspace(),session.profileRuntime(),session.statesWorkspace(),session.backend(),renderer,options.artCase,options.artReport,[&](InputState input){session.tick(input);},[&]{return session.scene();},[&]{return session.frame();});
        if(!options.progressProcess.empty()){
            require(loaded,"Progress application loading failed: "+session.message());
            require(session.backend().graphicsCapture(options.progressCapture),"Graphics observation selection rejected");
            if(options.progressProcess=="disc-presentation")return discPresentationAcceptance(session.backend(),renderer,options.progressReport,[&](InputState input){session.tick(input);},[&]()->const RenderScene&{return session.scene();});
            return progressApplicationAcceptance(session.backend(),session.progressWorkspace(),renderer,options.progressReport,options.progressProcess,[&](InputState input){session.tick(input);},[&]()->const RenderScene&{return session.scene();},[&]{session.overlay();});
        }
        if(!options.stateCase.empty())return stateRetailAcceptance(session.statesWorkspace(),session.backend(),renderer,options.stateCase,options.stateReport,[&](InputState input){session.tick(input);},[&]{return session.scene();},[&]{return session.processStateRequest();});
        if(!options.stateSmoke.empty())return stateAcceptance(session.statesWorkspace(),session.audioWorkspace(),session.cinematicWorkspace(),session.environmentWorkspace(),session.backend(),renderer,sessionRoot,options.stateSmoke,[&](InputState input){session.tick(input);},[&]{return session.scene();},[&]{return session.frame();},[&]{return session.processStateRequest();},[&](std::string_view id){return session.select(id);},[&]{return session.timelineGeneration();});
        if(!options.environmentCase.empty())return environmentRetailAcceptance(session.environmentWorkspace(),session.audioWorkspace(),session.backend(),renderer,sessionRoot,options.environmentCase,options.environmentReport,[&](InputState input){session.tick(input);},[&]{return session.scene();});
        if(options.environmentSmoke)return environmentAcceptance(session.environmentWorkspace(),session.audioWorkspace(),session.backend(),renderer,sessionRoot,[&](InputState input){session.tick(input);},[&]{return session.scene();},[&](std::string_view id){return session.select(id);},[&]{return session.frame();});
        if(options.cinematicSmoke)return cinematicAcceptance(session.cinematicWorkspace(),session.audioWorkspace(),session.backend(),renderer,window,sessionRoot,options.cinematicN64,[&](InputState input){session.tick(input);},[&]{return session.scene();},[&](std::string_view id){return session.select(id);});
        if(options.audioSmoke)return audioAcceptance(session.audioWorkspace(),session.backend(),renderer,sessionRoot,[&](InputState input){session.tick(input);},[&]{return session.scene();});
        if(options.uiDemo)return uiNativeGpuSmoke(session,renderer,window);
        if(options.characterSmoke){characterNativeAcceptance(session,renderer,options.relayDemo);return 0;}
        if(options.performanceSmoke)return nativePerformance(session,renderer,window,path,options.relayDemo,options.performanceSeconds,options.performanceOriginal);
        require(loaded, "Could not load the packaged homebrew ROM: " + session.message());
        if(!options.reconstructionSmoke.empty())return reconstructionGpuSmoke(session,renderer,sessionRoot,options.reconstructionSmoke);
        if (options.analysisSmoke) { return analysisGpuSmoke(session,renderer,sessionRoot); }
        if (options.relayDemo == "n64") { return n64GpuSmoke(session, renderer); }
        if (options.relayDemo == "ps1") { return ps1GpuSmoke(session, renderer); }
        return gpuSmoke(session, renderer, options.nesDemo, relayProfile);
    }
    if (!loaded&&!options.openLibrary&&!options.openHome) { std::cerr << "Could not load cartridge: " << session.message() << '\n'; }
    SDL_SetWindowTitle(&window, "ModernRetro3dRenderer | Console");
    bool running = true;
    auto last = Clock::now();
    while (running) {
        const auto inputPolling=Clock::now();
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            const bool mappingInput=session.mappingCapturing()&&
                (event.type==SDL_EVENT_KEY_DOWN||event.type==SDL_EVENT_KEY_UP||event.type==SDL_EVENT_TEXT_INPUT||
                 event.type==SDL_EVENT_GAMEPAD_BUTTON_DOWN||event.type==SDL_EVENT_GAMEPAD_BUTTON_UP||event.type==SDL_EVENT_GAMEPAD_AXIS_MOTION);
            if(mappingInput){static_cast<void>(session.keyboard(event));continue;}
            ImGui_ImplSDL3_ProcessEvent(&event);
            if(scene_capture::routeCaptureKey(event,session.captureWorkspace()))continue;
            if (session.keyboard(event)) { continue; }
            if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED ||
                (event.type == SDL_EVENT_KEY_DOWN && event.key.scancode == SDL_SCANCODE_ESCAPE && !ImGui::GetIO().WantTextInput)) {
                running = !session.requestExit();
            } else if (event.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED || event.type == SDL_EVENT_WINDOW_MINIMIZED ||
                event.type==SDL_EVENT_WINDOW_HDR_STATE_CHANGED||event.type==SDL_EVENT_WINDOW_DISPLAY_CHANGED||
                event.type == SDL_EVENT_WINDOW_RESTORED) { renderer.resize(); }
        }
        if (!running) { break; }
        const auto inputMilliseconds=milliseconds(inputPolling);
        const auto now = Clock::now();
        if(session.captureWorkspace().pending()) {
            session.processPresentationCapture();
            last=Clock::now();
        } else session.update(std::chrono::duration_cast<std::chrono::nanoseconds>(now - std::exchange(last, now)));
        if(session.exitReady())break;
        if(session.compatibilityPresented())continue;
        const auto& scene = session.scene();
        session.observePerformance(inputMilliseconds);
        const auto start = Clock::now();
        if (!renderer.render(scene, [&] { session.overlay(); })) { SDL_Delay(10); }
        session.renderMilliseconds(milliseconds(start));
    }
    return session.flushSaveFiles()?0:1;
}
} // namespace mrr

