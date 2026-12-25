// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/UiPreferences.hpp>
#include <ModernRetro3dRenderer/UiInputOwnership.hpp>
#include <ModernRetro3dRenderer/LocalDiagnostics.hpp>
#include <ModernRetro3dRenderer/RecentFiles.hpp>
#include <SDL3/SDL.h>
#include <initializer_list>
#include <memory>
#include <optional>
#include <array>
#include <span>

namespace mrr::ui {
enum class Action { library, projects, graphics, profiles, analysis, reconstruction, audio,
                    cinematics, environment, art, capture, controllers, preflight, recording, openGame, openProject };
enum class ControlRole { button, menuItem, slider, checkbox, choice, text };
struct ControlObservation {
    std::string key,label,value;
    ControlRole role=ControlRole::button;
    std::array<float,4> rectangle{};
    bool focused{},visible{},enabled=true,active{};
};
// UI ownership is independent of native execution. Returning to game requires
// releasing held input, not changing emulator timing or sampled source state.
class Shell {
public:
    Shell(SDL_Window&,bool enabled,std::filesystem::path preferenceRoot={});
    ~Shell();
    Shell(const Shell&)=delete;
    Shell& operator=(const Shell&)=delete;
    void frame(); // Before ImGui::NewFrame; style changes never rebuild font atlas.
    void draw();
    bool event(const SDL_Event&,bool mappingOwnsEvent=false);
    bool blocksGame()const noexcept;
    void actions(std::initializer_list<Action>);
    void actionAvailable(Action,bool);
    std::optional<Action> takeAction();
    void chooseFile(FileKind);
    std::optional<RecentFile> takeSelectedFile();
    void openedFile(const RecentFile&);
    void gameActive(bool);
    void home(std::string message={});
    void focusWorkspace(std::string);
    void diagnosticSummary(diagnostics::Summary);
    void diagnosticEvent(diagnostics::Stage,diagnostics::Error=diagnostics::Error::none);
    diagnostics::Summary diagnosticSnapshot() const; // Typed local metadata only; no paths/logs/media.
    void diagnosticDisplay(bool hdrEnabled);
    void mappingCapture(bool);
    float scale()const noexcept;
    const Preferences& preferences()const noexcept;
    std::filesystem::path preferenceRoot()const;
    // Main-thread snapshot of actual ImGui items, valid until the next draw.
    // This is not a native accessibility provider or a screen-reader claim.
    std::span<const ControlObservation> controls()const noexcept;
    bool completeControlObservation()const noexcept;
private:
    struct State;
    std::unique_ptr<State> state_;
};
bool routeApplicationUi(const SDL_Event&,bool mappingOwnsEvent=false);
bool applicationMenuShortcut(const SDL_Event&,const Preferences&);
void focusApplicationWorkspace(std::string);
void applicationDiagnosticEvent(diagnostics::Stage,diagnostics::Error=diagnostics::Error::none);
bool applicationUiOwnsInput() noexcept;
void applicationMappingCapture(bool);
void applicationActions(std::initializer_list<Action>);
void applicationActionAvailable(Action,bool);
std::optional<Action> takeApplicationAction();
void chooseApplicationFile(FileKind);
std::optional<RecentFile> takeApplicationFile();
void applicationOpenedFile(const RecentFile&);
void applicationGameActive(bool);
void applicationHome(std::string message={});
std::optional<Preferences> applicationPreferences();
std::span<const ControlObservation> applicationControls() noexcept;
float applicationUiScale() noexcept;
bool applicationUiEnabled() noexcept;
bool reducedUiMotion() noexcept;
bool launchOfflineInspector(); // Installed sibling executable; fixed argv, no shell or private media arguments.
}
