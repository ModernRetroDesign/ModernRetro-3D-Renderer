#pragma once

#include <filesystem>
#include <string>

struct SDL_Window;
namespace mrr {
class IRenderer;
struct ConsoleRunOptions {
    std::filesystem::path rom;
    std::filesystem::path firmwareRoot;
    std::filesystem::path saveRoot;
    std::filesystem::path stateRoot;
    std::filesystem::path controllerRoot;
    std::filesystem::path gameSet;
    std::filesystem::path progressReport;
    std::string progressProcess;
    bool progressCapture=true;
    std::string controllerProcess;
    std::filesystem::path controllerReport;
    std::filesystem::path projectRoot,launchReport,launchAcceptance;
    std::filesystem::path experienceReport; // Owned test mode only; no production state/serialization capability.
    std::filesystem::path experienceLibraryReport;
    std::filesystem::path directOpeningCase; // Owned UI/drop qualification only.
    bool noSaves{};
    bool openLibrary{}; // Menu-only entry; does not initialize native media.
    bool openHome{}; // Normal start screen; no implicit demo, game or library scan.
    std::string gameProfile, backend, system, relayDemo, reconstructionSmoke;
    std::string stateSmoke;
    bool smoke{}, nesDemo{}, analysisSmoke{}, characterSmoke{},audioSmoke{},audioDemo{};
    bool performanceSmoke{};
    bool uiDemo{};
    bool cinematicDemo{},cinematicN64{},cinematicSmoke{};
    bool environmentDemo{},environmentSmoke{};
    bool artDemo{},artSmoke{};
    bool artCinematicSmoke{};
    bool projectSmoke{};
    std::string sceneCaptureSmoke;
    std::filesystem::path sceneCaptureCase,sceneCaptureReport;
    std::string artVisual;
    std::filesystem::path artCase,artReport,artProfiles;
    std::filesystem::path environmentCase,environmentReport;
    std::filesystem::path stateCase,stateReport;
    bool performanceOriginal{};
    unsigned performanceSeconds=10;
};
int runConsole(SDL_Window& window, IRenderer& renderer, const std::filesystem::path& profiles, const ConsoleRunOptions& options);
} // namespace mrr
