#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <backends/imgui_impl_sdl3.h>
#include <imgui.h>

#include "MockEmulator.hpp"
#include "Mock3D.hpp"
#include "ArenaInput.hpp"
#include "PresentationUi.hpp"
#include "ProfileUi.hpp"
#include "ProfileGpuTest.hpp"
#include "ConsoleSession.hpp"
#include "SpriteAssets.hpp"
#include "SpriteGpuTest.hpp"
#include "VulkanRenderer.hpp"
#include "GraphicsDemo.hpp"
#include <ModernRetro3dRenderer/NativeCompatibility.hpp>
#ifdef MRR_HAS_COMPATIBILITY_ACCEPTANCE
#include "CompatibilityAcceptance.hpp"
#endif
#include <ModernRetro3dRenderer/FixedStep.hpp>

#include <array>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string_view>

namespace mrr {
namespace {

using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

struct SdlSession {
    SdlSession() {
        SDL_SetMainReady();
        if (!SDL_Init(SDL_INIT_VIDEO)) { throw std::runtime_error(std::string("SDL video: ") + SDL_GetError()); }
        if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD)) { SDL_LogWarn(SDL_LOG_CATEGORY_INPUT, "Gamepad initialization: %s", SDL_GetError()); }
    }
    ~SdlSession() { SDL_Quit(); }
};

void check(EmulatorResult<> result, const char* operation) {
    if (const auto* error = std::get_if<EmulatorError>(&result)) {
        throw std::runtime_error(std::string(operation) + " failed (emulator error " +
            std::to_string(static_cast<int>(*error)) + ")");
    }
}

struct Commands { bool togglePause{}, step{}, reset{}; };

class Demo {
public:
    Demo(IEmulatorBackend& backend, const IStateDecoder& decoder, std::string_view game) : backend_(backend), decoder_(decoder),
        timing_(system().frameRateNumerator, system().frameRateDenominator) {
        check(backend_.initialize(), "Initializing emulator");
        check(backend_.loadGame(game), "Loading mock game");
        previous = current = decoder_.decode().value();
    }
    ~Demo() { backend_.shutdown(); }

    template<class NextInput, class OnTick>
    void update(std::chrono::nanoseconds elapsed, Commands& commands, NextInput nextInput, OnTick onTick) {
        simulationMs = 0;
        if (commands.reset) {
            check(backend_.reset(), "Resetting simulation");
            previous = current = decoder_.decode().value();
            onTick(current, 0);
        }
        if (commands.togglePause) {
            check(paused ? backend_.resume() : backend_.pause(), "Changing simulation pause");
            paused = !paused;
            previous = current;
        }
        if (commands.reset || commands.togglePause) {
            timing_.clear();
            elapsed = 0ns;
        }
        const auto systemInfo = system();
        const float seconds = static_cast<float>(systemInfo.frameRateDenominator) / static_cast<float>(systemInfo.frameRateNumerator);
        if (paused && commands.step) {
            step(StepMode::singleFrame, nextInput());
            previous = current;
            onTick(current, seconds);
        }
        const auto count = timing_.advance(elapsed);
        for (unsigned i = 0; i < count; ++i) {
            if (!paused) { step(StepMode::running, nextInput()); }
            onTick(current, seconds);
        }
        commands = {};
    }

    float alpha() const { return paused ? 1.0F : timing_.alpha(); }
    SystemInformation system() const { return backend_.systemInformation(); }
    FrameState previous, current;
    bool paused = false;
    double simulationMs{};

private:
    void step(StepMode mode, InputState input) {
        const auto start = Clock::now();
        check(backend_.setInput(input), "Forwarding input");
        check(backend_.stepFrame(mode), "Stepping simulation");
        previous = std::move(current);
        current = decoder_.decode().value();
        simulationMs += std::chrono::duration<double, std::milli>(Clock::now() - start).count();
    }

    IEmulatorBackend& backend_;
    const IStateDecoder& decoder_;
    FixedStep timing_;
};

void overlay(const Demo& demo, IRenderer& renderer, const RenderScene& scene, float fps, Commands& commands,
             PresentationUi& ui, const SpriteAtlas* atlas, double spriteMs, std::uint64_t renderFrame, double renderCpuMs,
             const ArenaPresentation* arena, ArenaInput& arenaInput, ProfileUi* profiles,
             const ProfileRuntime* runtime) {
    renderer.graphicsControls(scene);
    ImGui::SetNextWindowPos({16, 16}, ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(0.94F);
    constexpr auto flags = ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoCollapse;
    if (ImGui::Begin("Simulation", nullptr, flags)) {
        ImGui::Text("%s  |  Sim %llu  |  Render %llu", demo.paused ? "Paused" : "Running",
            static_cast<unsigned long long>(demo.current.number), static_cast<unsigned long long>(renderFrame));
        const auto system = demo.system();
        const auto hz = static_cast<double>(system.frameRateNumerator) / system.frameRateDenominator;
        ImGui::Text("%.0f Hz simulation  /  %.0f FPS render", hz, static_cast<double>(fps));
        if (!arena) { ImGui::Text("Collectible %u/1", demo.current.player->collectibles); }
        ImGui::Text("CPU sim %.3f ms  |  submit %.2f ms", demo.simulationMs, renderCpuMs);
        ImGui::Separator();
        commands.togglePause |= ImGui::Button(demo.paused ? "Resume" : "Pause");
        ImGui::SameLine();
        ImGui::BeginDisabled(!demo.paused);
        commands.step |= ImGui::Button("Step");
        ImGui::EndDisabled();
        ImGui::SameLine();
        commands.reset |= ImGui::Button("Reset");
        ImGui::Spacing();
        if (!arena) { ImGui::TextUnformatted("A/D or arrows  Move   Space  Jump"); }
        ImGui::TextUnformatted("F2 Hybrid  F3 2D  F4 Scripted  F5 Arena");
        ImGui::TextUnformatted("M Mesh/Sprite  C Camera  O Projection");
        if (profiles) {
            ImGui::Spacing();
            profiles->selector(*runtime, system.systemId, arena ? mock3DGame : mockGame);
        }
        ImGui::Spacing();
        presentationPanel(ui, scene, renderer, atlas, spriteMs);
        if (arena) { arenaPanel(ui, demo.current, *arena, arenaInput); }
    }
    ImGui::End();
}

struct Keyboard {
    InputState input;
    std::array<bool, SDL_SCANCODE_COUNT> held{};

    float axis(SDL_Scancode positive, SDL_Scancode negative) const {
        return static_cast<float>(static_cast<int>(held[positive]) - static_cast<int>(held[negative]));
    }

    void event(const SDL_KeyboardEvent& key) {
        auto& pressed = held.at(static_cast<std::size_t>(key.scancode));
        if (key.down && !pressed && key.scancode == SDL_SCANCODE_SPACE) { input.jumpPressed = true; }
        pressed = key.down;
        input.left = held[SDL_SCANCODE_A] || held[SDL_SCANCODE_LEFT];
        input.right = held[SDL_SCANCODE_D] || held[SDL_SCANCODE_RIGHT];
    }
};

void pushKey(SDL_Window* window, SDL_Scancode scancode, bool down) {
    SDL_Event event{};
    event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    event.key.windowID = SDL_GetWindowID(window);
    event.key.scancode = scancode;
    event.key.down = down;
    if (!SDL_PushEvent(&event)) { throw std::runtime_error(std::string("Pushing test input: ") + SDL_GetError()); }
}

// Drive the same SDL event loop used when playing, then verify the displayed run's state.
class SmokeTest {
public:
    void send(unsigned tick, SDL_Window* window) const {
        const auto tap = [window](SDL_Scancode key) { pushKey(window, key, true); pushKey(window, key, false); };
        switch (tick) {
        case 0: pushKey(window, SDL_SCANCODE_D, true); break;
        case 14: tap(SDL_SCANCODE_M); break;
        case 22: tap(SDL_SCANCODE_M); break;
        case 34: tap(SDL_SCANCODE_SPACE); break;
        case 70: pushKey(window, SDL_SCANCODE_D, false); break;
        case 73: tap(SDL_SCANCODE_F3); tap(SDL_SCANCODE_V); break;
        case 76: tap(SDL_SCANCODE_O); break;
        case 80:
            if (!SDL_SetWindowSize(window, 960, 640)) { throw std::runtime_error(SDL_GetError()); }
            break;
        case 84: tap(SDL_SCANCODE_F4); tap(SDL_SCANCODE_V); break;
        case 90: tap(SDL_SCANCODE_C); break;
        case 91: tap(SDL_SCANCODE_C); tap(SDL_SCANCODE_C); pushKey(window, SDL_SCANCODE_W, true); break;
        case 95: tap(SDL_SCANCODE_O); break;
        case 97: pushKey(window, SDL_SCANCODE_W, false); tap(SDL_SCANCODE_C); tap(SDL_SCANCODE_F2); break;
        case 100: tap(SDL_SCANCODE_P); break;
        case 104: tap(SDL_SCANCODE_PERIOD); break;
        case 108: tap(SDL_SCANCODE_R); break;
        case 114: tap(SDL_SCANCODE_P); break;
        default: break;
        }
    }

    void observe(unsigned tick, const Demo& demo, const RenderScene& scene, bool presented, bool overlayDrawn,
                 bool resized, const PresentationUi& ui) {
        if (presented) {
            ++presentations_;
            perspective_ |= scene.camera.projection == Projection::perspective;
            orthographic_ |= scene.camera.projection == Projection::orthographic;
            resized_ |= resized;
            overlay_ |= overlayDrawn;
            switch (ui.scene.mode) {
            case PresentationMode::hybrid:
                hybrid_ |= scene.meshes.size() > 10 && scene.sprites.size() == 2 && scene.sprites[0].directionCount == 8 &&
                    scene.sprites[1].directionCount == 4;
                if (hybrid_ && !scene.sprites.empty()) {
                    if (!firstSpriteFrame_) { firstSpriteFrame_ = scene.sprites[0].frame; }
                    animated_ |= *firstSpriteFrame_ != scene.sprites[0].frame;
                }
                break;
            case PresentationMode::meshes: meshes_ |= scene.meshes.size() > 10 && scene.sprites.empty(); break;
            case PresentationMode::flat:
                flat_ |= scene.meshes.empty() && scene.pixels.lowResolution && !scene.sprites.empty() &&
                    scene.sprites.back().space == SpriteSpace::screen;
                break;
            case PresentationMode::roaming:
                if (!scene.sprites.empty() && scene.sprites[0].directionCount == 16) {
                    if (!labOrigin_) { labOrigin_ = scene.sprites[0].position; }
                    const auto shift = scene.sprites[0].position - *labOrigin_;
                    roaming_ |= std::abs(shift.x) > 0.04F && std::abs(shift.z) > 0.04F;
                }
                if (ui.camera.mode == CameraMode::free) {
                    if (!freeOrigin_) { freeOrigin_ = scene.camera.eye; }
                    freeMoved_ |= dot(scene.camera.eye - *freeOrigin_, scene.camera.eye - *freeOrigin_) > 0.0025F;
                }
                break;
            case PresentationMode::arena: break;
            }
        }
        jumped_ |= demo.current.objects.front().transform.position.y > 1.5F;
        collected_ |= demo.current.player->collectibles == 1;
        moved_ |= demo.current.objects.front().transform.position.x > 6.0F && demo.current.camera->target.x > 6.0F;
        patrolled_ |= demo.current.objects[1].transform.position.x > 12.0F;
        if (tick == 100) { pausedAt_ = demo.current.number; }
        if (tick == 103) { paused_ = demo.paused && demo.current.number == pausedAt_; }
        if (tick == 104) { stepped_ = demo.paused && demo.current.number == pausedAt_ + 1; }
        if (tick == 108) { reset_ = demo.paused && demo.current.number == 0 && demo.current.player->collectibles == 0; }
        if (tick == 129) { resumed_ = !demo.paused && demo.current.number > 0; }
    }

    void verify() const {
        std::cout << "Vulkan smoke: " << presentations_ << " presentations, movement=" << moved_ << ", jump=" << jumped_
            << ", patrol=" << patrolled_ << ", collectible=" << collected_ << ", pause=" << paused_ << ", step=" << stepped_
            << ", reset=" << reset_ << ", resume=" << resumed_ << ", perspective=" << perspective_
            << ", orthographic=" << orthographic_ << ", resize=" << resized_ << ", overlay=" << overlay_
            << ", hybrid=" << hybrid_ << ", animated=" << animated_ << ", mesh-switch=" << meshes_
            << ", 2D=" << flat_ << ", courtyard=" << roaming_ << ", free-camera=" << freeMoved_ << '\n';
        if (presentations_ < 100 || !moved_ || !jumped_ || !patrolled_ || !collected_ || !paused_ || !stepped_ || !reset_ || !resumed_ ||
            !perspective_ || !orthographic_ || !resized_ || !overlay_ || !hybrid_ || !animated_ || !meshes_ || !flat_ ||
            !roaming_ || !freeMoved_) {
            throw std::runtime_error("The Vulkan demonstration failed its smoke assertions");
        }
    }

    static constexpr unsigned ticks = 130;

private:
    unsigned presentations_{};
    std::uint64_t pausedAt_{};
    bool moved_{}, jumped_{}, patrolled_{}, collected_{}, paused_{}, stepped_{}, reset_{}, resumed_{};
    bool perspective_{}, orthographic_{}, resized_{}, overlay_{};
    bool hybrid_{}, animated_{}, meshes_{}, flat_{}, roaming_{}, freeMoved_{};
    std::optional<unsigned> firstSpriteFrame_;
    std::optional<Vec3> labOrigin_, freeOrigin_;
};

class ArenaSmokeTest {
public:
    static constexpr unsigned ticks = 146;

    void send(unsigned tick, SDL_Window* window) const {
        const auto key = [window](SDL_Scancode code, bool down) { pushKey(window, code, down); };
        const auto tap = [&](SDL_Scancode code) { key(code, true); key(code, false); };
        switch (tick) {
        case 0: key(SDL_SCANCODE_W, true); break;
        case 12: tap(SDL_SCANCODE_X); break;
        case 16: case 24: case 32: tap(SDL_SCANCODE_M); break;
        case 39: key(SDL_SCANCODE_W, false); key(SDL_SCANCODE_D, true); break;
        case 46: tap(SDL_SCANCODE_SPACE); break;
        case 53: case 59: case 65: case 73: tap(SDL_SCANCODE_C); break;
        case 64: tap(SDL_SCANCODE_F); break;
        case 69: key(SDL_SCANCODE_HOME, true); break;
        case 72: key(SDL_SCANCODE_HOME, false); break;
        case 76: key(SDL_SCANCODE_D, false); key(SDL_SCANCODE_N, true); break;
        case 81: tap(SDL_SCANCODE_O); break;
        case 86: key(SDL_SCANCODE_N, false); break;
        case 89:
            if (!SDL_SetWindowSize(window, 960, 640)) { throw std::runtime_error(SDL_GetError()); }
            break;
        case 98: tap(SDL_SCANCODE_P); break;
        case 103: tap(SDL_SCANCODE_PERIOD); break;
        case 108: tap(SDL_SCANCODE_P); break;
        case 133: tap(SDL_SCANCODE_R); break;
        default: break;
        }
    }

    void observe(unsigned tick, const Demo& demo, const RenderScene& scene, const PresentationUi& ui, bool presented, bool resized) {
        const auto& frame = demo.current;
        const auto& player = frame.objects.front();
        const auto p = player.transform.position;
        if (presented) {
            ++presentations_;
            resized_ |= resized;
            cameraModes_[static_cast<unsigned>(ui.camera.mode)] = true;
            ortho_ |= scene.camera.projection == Projection::orthographic;
            const auto actorSprite = std::ranges::find(scene.sprites, player.id, &SpriteInstance::source);
            const auto enemySprite = std::ranges::any_of(scene.sprites, [&](const SpriteInstance& s) { return s.source && s.source != player.id; });
            const auto playerMesh = std::ranges::any_of(scene.meshes, [&](const MeshInstance& m) { return m.source == player.id; });
            if (ui.arena.mode == CharacterMode::sprites) {
                sprites_ |= actorSprite != scene.sprites.end() && enemySprite && actorSprite->directionCount == 16;
                if (actorSprite != scene.sprites.end()) {
                    if (!startDirection_) { startDirection_ = actorSprite->direction; }
                    directionChanged_ |= actorSprite->direction != *startDirection_;
                }
            }
            if (ui.arena.mode == CharacterMode::meshes) { meshes_ |= playerMesh && actorSprite == scene.sprites.end() && !enemySprite; }
            if (ui.arena.mode == CharacterMode::mixed) { mixed_ |= actorSprite != scene.sprites.end() && !enemySprite; }
            airborneShadow_ |= p.y > 0.5F && player.actor->surfaceBelow && std::ranges::any_of(scene.sprites, [&](const SpriteInstance& s) {
                return s.billboard == Billboard::fixed && !s.source && std::abs(s.position.x - p.x) < 0.16F &&
                    std::abs(s.position.z - p.z) < 0.16F && std::abs(s.position.y - *player.actor->surfaceBelow - 0.024F) < 0.005F;
            });
        }
        moved_ |= p.x > 0.7F && p.z < 7.5F;
        jumped_ |= p.y > 1.2F;
        collected_ |= frame.player->collectibles > 0;
        projectile_ |= frame.world->activeProjectiles > 0;
        attacked_ |= std::ranges::any_of(frame.events, [](const GameplayEvent& e) { return e.type == GameplayEventType::melee && e.object == 1; });
        if (tick < 98) { trajectory_ &= frame.number == tick + 1; }
        if (tick == 98) { pauseFrame_ = frame.number; }
        if (tick == 102) { paused_ = demo.paused && frame.number == pauseFrame_; }
        if (tick == 103) { stepped_ = demo.paused && frame.number == pauseFrame_ + 1; }
        if (tick == 133) { reset_ = frame.number == 0 && p == Vec3{0, 0, 8.5F}; }
    }

    void verify() const {
        const bool cameras = std::ranges::all_of(cameraModes_, [](bool seen) { return seen; });
        std::cout << "Arena smoke: " << presentations_ << " presentations, XZ=" << moved_ << ", jump=" << jumped_
                  << ", pickup=" << collected_ << ", projectile=" << projectile_ << ", melee=" << attacked_
                  << ", shadow=" << airborneShadow_ << ", 4 cameras=" << cameras << ", orthographic=" << ortho_
                  << ", views=" << directionChanged_ << ", sprites=" << sprites_ << ", meshes=" << meshes_ << ", mixed=" << mixed_
                  << ", trajectory=" << trajectory_ << ", pause=" << paused_ << ", step=" << stepped_ << ", reset=" << reset_
                  << ", resize=" << resized_ << '\n';
        if (presentations_ < 120 || !moved_ || !jumped_ || !collected_ || !projectile_ || !attacked_ || !airborneShadow_ ||
            !cameras || !ortho_ || !directionChanged_ || !sprites_ || !meshes_ || !mixed_ || !trajectory_ || !paused_ || !stepped_ || !reset_ || !resized_) {
            throw std::runtime_error("The playable 3D arena failed its windowed smoke assertions");
        }
    }
private:
    unsigned presentations_{};
    std::uint64_t pauseFrame_{};
    std::array<bool, 4> cameraModes_{};
    std::optional<unsigned> startDirection_;
    bool moved_{}, jumped_{}, collected_{}, projectile_{}, attacked_{}, airborneShadow_{}, ortho_{}, directionChanged_{};
    bool sprites_{}, meshes_{}, mixed_{}, trajectory_ = true, paused_{}, stepped_{}, reset_{}, resized_{};
};

struct ManualPresentation {
    PresentationSettings scene;
    CameraSettings camera;
    ArenaVisualSettings visuals;
    ArenaCameraSettings follow;
};

void turnFollow(ArenaCameraSettings& camera, Vec2 turn, float seconds) {
    const float yaw = camera.yaw + turn.x * seconds * 1.65F;
    camera.yaw = camera.yawLimits ? std::clamp(yaw, camera.yawLimits->x, camera.yawLimits->y) : std::remainder(yaw, 6.2831853F);
    camera.pitch = std::clamp(camera.pitch + turn.y * seconds * 1.20F, camera.pitchLimits.x, camera.pitchLimits.y);
}

int run(bool smoke, bool spriteSmoke, bool arenaSmoke, bool profileSmoke, const std::filesystem::path& profileRoot,
        const ConsoleRunOptions* console, bool graphicsDemo=false, bool graphicsSmoke=false,
        const compatibility::CommandOptions* compatibilityTest=nullptr, bool compatibilityAcceptance=false) {
    const SdlSession sdl;
    constexpr int initialWidth = 1152, initialHeight = 720;
    const std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)> window(
        SDL_CreateWindow("ModernRetro3dRenderer", initialWidth, initialHeight,
            SDL_WINDOW_VULKAN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY), SDL_DestroyWindow);
    if (!window) { throw std::runtime_error(std::string("SDL Vulkan window: ") + SDL_GetError()); }
    SDL_SetWindowMinimumSize(window.get(), 480, 360);
    const auto renderer = makeVulkanRenderer(*window);
    std::cout << "Vulkan device: " << renderer->deviceName() << " (validation "
              << (renderer->validationEnabled() ? "enabled" : "unavailable or disabled") << ")\n";
    if (spriteSmoke) { testSpriteGpu(*renderer); return 0; }
    if (graphicsDemo || graphicsSmoke) { return runGraphicsDemo(*renderer,*window,graphicsSmoke); }
    const auto appDirectory = demoAtlasPath().parent_path().parent_path().parent_path();
    const auto root = profileRoot.empty() ? appDirectory / "profiles" : profileRoot;
#ifdef MRR_HAS_COMPATIBILITY_ACCEPTANCE
    if(compatibilityAcceptance){const auto atlas=loadSpriteAtlas(demoAtlasPath());const auto texture=renderer->uploadSpriteTexture(loadAtlasImage(atlas));
        try{const auto status=compatibility::acceptance(renderer.get(),root,appDirectory/"compatibility/scenarios",appDirectory/"assets/homebrew",&atlas,texture);renderer->releaseSpriteTexture(texture);return status;}
        catch(...){renderer->releaseSpriteTexture(texture);throw;}}
#else
    static_cast<void>(compatibilityAcceptance);
#endif
#ifdef MRR_HAS_CONSOLES
    if(compatibilityTest){auto options=*compatibilityTest;if(options.profiles.empty())options.profiles=root;
        const auto atlas=loadSpriteAtlas(demoAtlasPath());const auto texture=renderer->uploadSpriteTexture(loadAtlasImage(atlas));
        try{const auto status=compatibility::runCommand(options,renderer.get(),&atlas,texture,[]{SDL_Event event;while(SDL_PollEvent(&event)){ImGui_ImplSDL3_ProcessEvent(&event);if(event.type==SDL_EVENT_QUIT)return true;}return false;});renderer->releaseSpriteTexture(texture);return status;}
        catch(...){renderer->releaseSpriteTexture(texture);throw;}
    }
#else
    static_cast<void>(compatibilityTest);
#endif
    if (profileSmoke) { testProfileGpu(*renderer, root); return 0; }
    if (console) {
#ifdef MRR_HAS_CONSOLES
        return runConsole(*window, *renderer, root, *console);
#else
        throw std::runtime_error("Console sessions require an ares or SameBoy build");
#endif
    }
    if (arenaSmoke) { testArenaControllerInput(); }
    auto& style = ImGui::GetStyle();
    style.WindowPadding = {12, 10};
    style.WindowRounding = 7;
    style.FrameRounding = 4;
    style.Colors[ImGuiCol_WindowBg] = {0.018F, 0.027F, 0.043F, 1};
    style.Colors[ImGuiCol_TitleBgActive] = {0.036F, 0.072F, 0.084F, 1};
    style.Colors[ImGuiCol_Button] = {0.026F, 0.13F, 0.13F, 1};

    MockEmulator platformerBackend;
    MockDecoder decoder(platformerBackend);
    Demo platformer(platformerBackend, decoder, mockGame);
    Mock3D arenaBackend;
    Demo arena(arenaBackend, arenaBackend, mock3DGame);
    Keyboard keyboard;
    ArenaInput arenaInput;
    Commands commands;
    SmokeTest test;
    ArenaSmokeTest arenaTest;
    PresentationUi ui;
    if (!smoke) { ui.scene.mode = PresentationMode::arena; }
    CameraRig cameraRig;
    ArenaCamera arenaCamera;
    std::optional<SpriteAtlas> atlas;
    TextureId texture{};
    std::optional<DemoPresentation> presentation;
    std::optional<ArenaPresentation> arenaPresentation;
    try {
        atlas = loadSpriteAtlas(demoAtlasPath());
        texture = renderer->uploadSpriteTexture(loadAtlasImage(*atlas));
        presentation.emplace(*atlas, texture);
        arenaPresentation.emplace(&*atlas, texture);
    } catch (const std::exception& error) {
        if (smoke || arenaSmoke) { throw; }
        std::cerr << "Sprite assets unavailable: " << error.what() << '\n';
        renderer->releaseSpriteTexture(texture);
        texture = 0;
        presentation.reset();
        atlas.reset();
        arenaPresentation.emplace(nullptr, 0);
        ui.arena.mode = CharacterMode::meshes;
    }
    const bool useProfiles = !smoke && !arenaSmoke;
    ProfileRuntime profiles(root, *renderer, atlas ? &*atlas : nullptr, texture);
    ProfileUi profileUi;
    if (useProfiles) { profileUi.refresh(profiles.manager()); }
    std::optional<ManualPresentation> manual;
    ArenaCamera controlCamera;
    CameraRig controlRig;
    auto lastCameraMode = ui.camera.mode;
    auto lastCamera = cameraRig.resolve(ui.camera, platformer.current.camera.value(), false);
    arenaCamera.advance(arena.current, ui.arenaCamera, 0);
    auto tickCamera = arenaCamera.resolve(cameraRig, ui.camera, ui.arenaCamera, arena.current, arena.current, 1);
    arenaPresentation->advance(arena.current, tickCamera);
    double spriteMs = 0;
    const auto advance = [&](const FrameState& frame) {
        if (!presentation) { return; }
        const auto start = Clock::now();
        const CameraState screenDirection{{0, 0, 1}, {}, Projection::orthographic};
        const auto side = ui.scene.mode == PresentationMode::flat ? screenDirection :
            cameraRig.resolve(ui.camera, frame.camera.value(), false);
        const auto lab = cameraRig.resolve(ui.camera, scriptedRoamingCamera(frame.simulationSeconds), true);
        presentation->advance(frame, side, lab);
        spriteMs += std::chrono::duration<double, std::milli>(Clock::now() - start).count();
    };
    advance(platformer.current);

    bool running = true, showOverlay = true, resized = false, focused = true;
    std::uint64_t renderFrames = 0;
    double renderCpuMs = 0;
    auto last = Clock::now();
    for (unsigned tick = 0; running && (!smoke || tick < SmokeTest::ticks) && (!arenaSmoke || tick < ArenaSmokeTest::ticks); ++tick) {
        if (smoke) { test.send(tick, window.get()); }
        if (arenaSmoke) { arenaTest.send(tick, window.get()); }
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            ImGui_ImplSDL3_ProcessEvent(&event);
            const bool activeArena = ui.scene.mode == PresentationMode::arena;
            const bool captureKeys = ImGui::GetIO().WantCaptureKeyboard || ImGui::GetIO().WantTextInput;
            arenaInput.gamepadEvent(event, activeArena && focused && !captureKeys);
            switch (event.type) {
            case SDL_EVENT_QUIT:
            case SDL_EVENT_WINDOW_CLOSE_REQUESTED: running = false; break;
            case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED: {
                renderer->resize();
                int width = 0, height = 0;
                resized |= SDL_GetWindowSize(window.get(), &width, &height) && width == 960 && height == 640;
                break;
            }
            case SDL_EVENT_WINDOW_MINIMIZED:
            case SDL_EVENT_WINDOW_RESTORED: renderer->resize(); break;
            case SDL_EVENT_WINDOW_FOCUS_GAINED: focused = true; break;
            case SDL_EVENT_WINDOW_FOCUS_LOST:
                focused = false;
                if (!smoke && !arenaSmoke) { keyboard = {}; arenaInput.clearActions(); }
                break;
            case SDL_EVENT_KEY_UP: keyboard.event(event.key); arenaInput.keyboardEvent(event.key, false); break;
            case SDL_EVENT_KEY_DOWN:
                if (event.key.repeat) { break; }
                if (activeArena && arenaInput.keyboardEvent(event.key, !captureKeys)) { break; }
                if (event.key.scancode == SDL_SCANCODE_ESCAPE) { running = false; break; }
                if (captureKeys) { break; }
                keyboard.event(event.key);
                switch (event.key.scancode) {
                case SDL_SCANCODE_P: if (!activeArena) { commands.togglePause = !commands.togglePause; } break;
                case SDL_SCANCODE_PERIOD: commands.step = true; break;
                case SDL_SCANCODE_R: if (!activeArena) { commands.reset = true; } break;
                case SDL_SCANCODE_O: ui.camera.projection = ui.camera.projection == Projection::perspective
                    ? Projection::orthographic : Projection::perspective; break;
                case SDL_SCANCODE_C: if (!activeArena) { ui.camera.mode = static_cast<CameraMode>((static_cast<unsigned>(ui.camera.mode) + 1) % 4); } break;
                case SDL_SCANCODE_F2: ui.scene.mode = atlas ? PresentationMode::hybrid : PresentationMode::meshes; break;
                case SDL_SCANCODE_F3: if (atlas) { ui.scene.mode = PresentationMode::flat; } break;
                case SDL_SCANCODE_F4: if (atlas) { ui.scene.mode = PresentationMode::roaming; } break;
                case SDL_SCANCODE_F5: ui.scene.mode = PresentationMode::arena; break;
                case SDL_SCANCODE_F6: if (useProfiles) { profileUi.reload = true; } break;
                case SDL_SCANCODE_M: if (atlas && !activeArena) { ui.scene.mode = ui.scene.mode == PresentationMode::meshes
                    ? PresentationMode::hybrid : PresentationMode::meshes; } break;
                case SDL_SCANCODE_V: ui.scene.pixels.lowResolution = !ui.scene.pixels.lowResolution; break;
                case SDL_SCANCODE_T: ui.scene.style.filter = ui.scene.style.filter == SpriteFilter::nearest
                    ? SpriteFilter::linear : SpriteFilter::nearest; break;
                case SDL_SCANCODE_G: ui.guides = !ui.guides; break;
                case SDL_SCANCODE_F1: showOverlay = !showOverlay; break;
                default: break;
                }
                break;
            default: break;
            }
        }
        if (!running) { break; }
        const bool inArena = ui.scene.mode == PresentationMode::arena;
        auto& demo = inArena ? arena : platformer;
        const auto context = inArena ? mock3DGame : mockGame;
        const auto backend = demo.system().systemId;
        if (useProfiles) {
            const auto* active = profiles.active();
            if (active && (profileUi.deactivate || active->profile().presentation.mode != ui.scene.mode)) {
                const auto newMode = profileUi.deactivate && (manual->scene.mode == PresentationMode::arena) == inArena
                    ? manual->scene.mode : ui.scene.mode;
                const auto relative = ui.arenaCamera.cameraRelativeMovement;
                ui.scene = manual->scene;
                ui.scene.mode = newMode;
                ui.camera = manual->camera;
                ui.arena = manual->visuals;
                ui.arenaCamera = manual->follow;
                ui.arenaCamera.cameraRelativeMovement = relative;
                profiles.deactivate();
                manual.reset();
                arenaCamera.clear();
            }
            profileUi.deactivate = false;
            bool activated{};
            if (profileUi.selected) {
                activated = profiles.activate(*profileUi.selected, backend, context);
                profileUi.selected.reset();
            }
            if (std::exchange(profileUi.reload, false)) {
                if (!activated && profiles.active()) { activated = profiles.reload(backend, context); }
                profileUi.refresh(profiles.manager());
            }
            if (activated) {
                if (!manual) {
                    manual = ManualPresentation{ui.scene, ui.camera, ui.arena, ui.arenaCamera};
                    controlRig = cameraRig;
                    controlCamera = arenaCamera;
                }
                const auto& profile = profiles.active()->profile();
                const auto relative = ui.arenaCamera.cameraRelativeMovement;
                auto overrides = std::move(ui.arena.spriteOverrides);
                const auto collisionGuides = ui.arena.collisionGuides;
                ui.scene = profile.presentation;
                ui.camera = profile.camera;
                ui.arena = profile.arena;
                ui.arena.spriteOverrides = std::move(overrides);
                ui.arena.collisionGuides = collisionGuides;
                ui.arenaCamera = profile.arenaCamera;
                ui.arenaCamera.cameraRelativeMovement = relative;
                arenaCamera.clear();
                arenaCamera.advance(demo.current, ui.arenaCamera, 0);
                const bool lab = ui.scene.mode == PresentationMode::roaming;
                const auto seed = inArena || (!profile.decodedCamera && !lab)
                    ? arenaCamera.resolve(cameraRig, ui.camera, ui.arenaCamera, demo.current, demo.current, 1)
                    : cameraRig.resolve(ui.camera, lab ? scriptedRoamingCamera(demo.current.simulationSeconds) :
                        interpolateCamera(demo.current, demo.current, 1), lab);
                if (lab) { profiles.active()->advance(scriptedRoamingFrame(demo.current.number, demo.current.simulationSeconds), seed); }
                else { profiles.active()->advance(demo.current, seed); }
            }
            profileUi.save(profiles);
            profileUi.poll(profiles, std::chrono::duration<double>(Clock::now().time_since_epoch()).count());
        }
        auto* activeProfile = profiles.active();
        const bool profileFollow = activeProfile && !activeProfile->profile().decodedCamera && ui.scene.mode != PresentationMode::roaming &&
            ui.scene.mode != PresentationMode::flat;
        const bool blocked = (!focused && !arenaSmoke) || ImGui::GetIO().WantTextInput || ImGui::GetIO().WantCaptureKeyboard;
        if (inArena && !blocked) {
            if (arenaInput.take(ArenaAction::pause)) { commands.togglePause = !commands.togglePause; }
            commands.reset |= arenaInput.take(ArenaAction::reset);
            if (arenaInput.take(ArenaAction::camera)) { ui.camera.mode = static_cast<CameraMode>((static_cast<unsigned>(ui.camera.mode) + 1) % 4); }
            if (arenaInput.take(ArenaAction::representation)) {
                ui.arena.mode = static_cast<CharacterMode>((static_cast<unsigned>(ui.arena.mode) + 1) % 3);
                ui.arena.spriteOverrides.clear();
            }
        }
        const auto now = Clock::now();
        const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(now - last);
        last = now;
        if (ui.camera.mode == CameraMode::free && lastCameraMode != CameraMode::free) { cameraRig.seedFree(lastCamera); }
        lastCameraMode = ui.camera.mode;
        if (commands.reset) {
            keyboard.input.jumpPressed = false;
            if (inArena) {
                arenaInput.clearActions();
                arenaPresentation->reset();
                arenaCamera.clear();
                controlCamera.clear();
                ui.arena.spriteOverrides.clear();
            } else if (presentation) { presentation->reset(); }
            if (activeProfile) { activeProfile->reset(); }
        }
        spriteMs = 0;
        if (inArena) { tickCamera = arenaCamera.resolve(cameraRig, ui.camera, ui.arenaCamera, arena.current, arena.current, 1); }
        const auto nextInput = [&] {
            if (inArena) {
                auto inputCamera = tickCamera;
                if (manual && ui.arenaCamera.cameraRelativeMovement) {
                    inputCamera = controlCamera.resolve(controlRig, manual->camera, manual->follow, arena.current, arena.current, 1);
                }
                return arenaInput.consume(inputCamera, ui.arenaCamera.cameraRelativeMovement, blocked);
            }
            const auto pending = keyboard.input;
            keyboard.input.jumpPressed = false;
            return pending;
        };
        const auto onTick = [&](const FrameState& frame, float seconds) {
            if (inArena) {
                const auto turn = arenaInput.turn(blocked);
                if (manual) {
                    auto& follow = manual->follow;
                    if (manual->camera.mode == CameraMode::follow) {
                        turnFollow(follow, turn, seconds);
                    } else if (manual->camera.mode == CameraMode::free) { controlRig.moveFree({}, turn, seconds); }
                    controlCamera.advance(frame, follow, seconds);
                }
                if (ui.camera.mode == CameraMode::free && !blocked) {
                    cameraRig.moveFree({keyboard.axis(SDL_SCANCODE_L, SDL_SCANCODE_J), keyboard.axis(SDL_SCANCODE_PAGEUP, SDL_SCANCODE_PAGEDOWN),
                                        keyboard.axis(SDL_SCANCODE_HOME, SDL_SCANCODE_END)}, turn, seconds);
                } else if (ui.camera.mode == CameraMode::follow) {
                    turnFollow(ui.arenaCamera, turn, seconds);
                }
                arenaCamera.advance(frame, ui.arenaCamera, seconds);
                tickCamera = arenaCamera.resolve(cameraRig, ui.camera, ui.arenaCamera, frame, frame, 1);
                const auto start = Clock::now();
                arenaPresentation->advance(frame, tickCamera, activeProfile);
                if (activeProfile) { activeProfile->advance(frame, tickCamera); }
                spriteMs += std::chrono::duration<double, std::milli>(Clock::now() - start).count();
                return;
            }
            if (ui.camera.mode == CameraMode::free) {
                cameraRig.moveFree({keyboard.axis(SDL_SCANCODE_L, SDL_SCANCODE_J), keyboard.axis(SDL_SCANCODE_E, SDL_SCANCODE_Q),
                                    keyboard.axis(SDL_SCANCODE_W, SDL_SCANCODE_S)},
                                   {keyboard.axis(SDL_SCANCODE_N, SDL_SCANCODE_U), keyboard.axis(SDL_SCANCODE_I, SDL_SCANCODE_K)}, seconds);
            }
            advance(frame);
            if (activeProfile) {
                if (ui.scene.mode == PresentationMode::roaming) {
                    activeProfile->advance(scriptedRoamingFrame(frame.number, frame.simulationSeconds),
                        cameraRig.resolve(ui.camera, scriptedRoamingCamera(frame.simulationSeconds), true));
                } else if (profileFollow) {
                    arenaCamera.advance(frame, ui.arenaCamera, seconds);
                    activeProfile->advance(frame, arenaCamera.resolve(cameraRig, ui.camera, ui.arenaCamera, frame, frame, 1));
                } else { activeProfile->advance(frame, cameraRig.resolve(ui.camera, interpolateCamera(frame, frame, 1), false)); }
            }
        };
        demo.update(smoke || arenaSmoke ? 16'666'667ns : elapsed, commands, nextInput, onTick);
        const float alpha = ui.interpolate ? demo.alpha() : 1;
        const auto fraction = presentationAlpha(demo.previous, demo.current, alpha);
        const bool lab = ui.scene.mode == PresentationMode::roaming;
        const double time = std::lerp(demo.previous.simulationSeconds, demo.current.simulationSeconds, static_cast<double>(fraction));
        const auto decoded = lab ? scriptedRoamingCamera(time) : interpolateCamera(demo.previous, demo.current, alpha);
        lastCamera = inArena || profileFollow ? arenaCamera.resolve(cameraRig, ui.camera, ui.arenaCamera, demo.previous, demo.current, alpha)
                                            : cameraRig.resolve(ui.camera, decoded, lab);
        RenderScene sideScene;
        const RenderScene* scene = nullptr;
        if (inArena) {
            scene = &arenaPresentation->compose(demo.previous, demo.current, alpha, lastCamera, ui.scene, ui.arena, activeProfile);
        } else {
            sideScene = presentation ? presentation->compose(demo.previous, demo.current, alpha, ui.scene, lastCamera,
                                                   activeProfile ? std::optional{ui.arena.mode} : std::nullopt)
                                     : reconstructPlatformer(demo.previous, demo.current, alpha);
            sideScene.camera = lastCamera;
            sideScene.pixels = ui.scene.pixels;
            if (activeProfile) {
                if (lab) {
                    activeProfile->apply(sideScene,
                        scriptedRoamingFrame(demo.previous.number, demo.previous.simulationSeconds),
                        scriptedRoamingFrame(demo.current.number, demo.current.simulationSeconds), alpha);
                } else { activeProfile->apply(sideScene, demo.previous, demo.current, alpha, ui.scene.mode == PresentationMode::flat); }
            }
            scene = &sideScene;
        }
        bool overlayDrawn = false;
        const auto renderStart = Clock::now();
        const bool presented = renderer->render(*scene, [&] {
            if (showOverlay) {
                overlay(demo, *renderer, *scene, ImGui::GetIO().Framerate, commands, ui, atlas ? &*atlas : nullptr, spriteMs,
                        renderFrames + 1, renderCpuMs, inArena ? &*arenaPresentation : nullptr, arenaInput,
                        useProfiles ? &profileUi : nullptr, &profiles);
                presentationGuides(ui, *scene, *renderer, atlas ? &*atlas : nullptr, texture, inArena ? &demo.current : nullptr);
                if (useProfiles) { profileUi.inspector(profiles, demo.current); }
                overlayDrawn = true;
            }
        });
        renderCpuMs = std::chrono::duration<double, std::milli>(Clock::now() - renderStart).count();
        renderFrames += presented;
        if (smoke) { test.observe(tick, demo, *scene, presented, overlayDrawn, resized, ui); }
        if (arenaSmoke) { arenaTest.observe(tick, demo, *scene, ui, presented, resized); }
        if (!presented) { SDL_Delay(10); }
    }
    if (smoke) { test.verify(); }
    if (arenaSmoke) { arenaTest.verify(); }
    return 0;
}

}  // namespace
}  // namespace mrr

int main(int argc, char* argv[]) {
#ifdef MRR_HAS_COMPATIBILITY_ACCEPTANCE
    if(argc==2&&std::string_view(argv[1])=="--compatibility-acceptance"){
        try{return mrr::run(false,false,false,false,{},nullptr,false,false,nullptr,true);}catch(const std::exception& error){std::cerr<<"M13 acceptance: "<<error.what()<<'\n';return 1;}
    }
#endif
#ifdef MRR_HAS_CONSOLES
    if(argc>=3&&(std::string_view(argv[1])=="--compatibility-test"||std::string_view(argv[1])=="--compatibility-suite")){
        try{std::vector<std::string_view> args;args.push_back(std::string_view(argv[1])=="--compatibility-test"?"--manifest":"--suite");for(int i=2;i<argc;++i)args.push_back(argv[i]);const auto options=mrr::compatibility::parseCommand(args);return mrr::run(false,false,false,false,options.profiles,nullptr,false,false,&options);}catch(const std::exception& error){std::cerr<<"Compatibility: "<<error.what()<<'\n';return 2;}
    }
#endif
    const bool smoke = argc == 2 && std::string_view(argv[1]) == "--smoke";
    const bool spriteSmoke = argc == 2 && std::string_view(argv[1]) == "--sprite-smoke";
    const bool arenaSmoke = argc == 2 && std::string_view(argv[1]) == "--arena-smoke";
    const bool profileSmoke = argc == 2 && std::string_view(argv[1]) == "--profile-smoke";
    const bool graphicsSmoke = argc == 2 && std::string_view(argv[1]) == "--graphics-smoke";
    const bool graphicsDemo = argc == 2 && std::string_view(argv[1]) == "--graphics-demo";
    if ((argc == 3 || argc == 5) && std::string_view(argv[1]) == "--validate-profile" &&
        (argc == 3 || std::string_view(argv[3]) == "--profiles")) {
        return mrr::profileValidationMain(argv[2], argc == 5 ? argv[4] : "");
    }
    std::filesystem::path profileRoot;
    std::optional<mrr::ConsoleRunOptions> console;
    bool valid = true;
    if (!smoke && !spriteSmoke && !arenaSmoke && !profileSmoke && !graphicsSmoke && !graphicsDemo) {
        for (int i = 1; i < argc && valid; ++i) {
            const std::string_view option = argv[i];
            if (option == "--profiles" && i + 1 < argc && profileRoot.empty()) { profileRoot = argv[++i]; }
            else if(option=="--reconstruction-smoke"&&!console){auto& run=console.emplace();run.smoke=true;run.reconstructionSmoke=i+1<argc&&!std::string_view(argv[i+1]).starts_with("--")?argv[++i]:"2d";run.nesDemo=run.reconstructionSmoke=="2d"||run.reconstructionSmoke=="reuse";if(!run.nesDemo)run.relayDemo=run.reconstructionSmoke;}
            else if (option == "--analysis-smoke" && !console) { auto& run=console.emplace();run.smoke=true;run.nesDemo=true;run.analysisSmoke=true; }
            else if ((option == "--gb-demo" || option == "--gb-smoke" || option == "--nes-demo" || option == "--nes-smoke") && !console) {
                auto& run = console.emplace();
                run.smoke = option.ends_with("-smoke");
                run.nesDemo = option.starts_with("--nes-");
            } else if ((option == "--console-demo" || option == "--console-smoke") && !console && i + 1 < argc) {
                auto& run = console.emplace();
                run.smoke = option == "--console-smoke";
                run.relayDemo = argv[++i];
            } else if (option == "--rom" && !console && i + 1 < argc) { console.emplace().rom = argv[++i]; }
            else if (option == "--game-profile" && console && i + 1 < argc && console->gameProfile.empty()) {
                console->gameProfile = argv[++i];
            } else if (option == "--backend" && console && i + 1 < argc && console->backend.empty()) {
                console->backend = argv[++i];
            } else if (option == "--system" && console && i + 1 < argc && console->system.empty()) {
                console->system = argv[++i];
            } else if (option == "--firmware-root" && console && i + 1 < argc && console->firmwareRoot.empty()) {
                console->firmwareRoot = argv[++i];
            } else { valid = false; }
        }
    }
    if (!valid) {
        std::cerr << "Usage: ModernRetro3dRenderer [--gb-demo | --nes-demo | --console-demo SYSTEM | --rom PATH] [--profiles ROOT]\n"
                     "       Cartridge options: [--backend ID] [--system ID] [--game-profile ID]\n"
                     "       ModernRetro3dRenderer --validate-profile PATH [--profiles ROOT]\n"
                     "       ModernRetro3dRenderer [--smoke | --sprite-smoke | --arena-smoke | --profile-smoke | --gb-smoke | --nes-smoke]\n";
        return 2;
    }
    try {
#ifndef MRR_HAS_CONSOLES
        if (console) { throw std::runtime_error("Console sessions require MRR_ARES_SDK or MRR_SAMEBOY_ROOT"); }
#endif
        return mrr::run(smoke, spriteSmoke, arenaSmoke, profileSmoke, profileRoot, console ? &*console : nullptr,graphicsDemo,graphicsSmoke);
    } catch (const std::exception& error) {
        std::cerr << "ModernRetro3dRenderer: " << error.what() << '\n';
        return 1;
    }
}
