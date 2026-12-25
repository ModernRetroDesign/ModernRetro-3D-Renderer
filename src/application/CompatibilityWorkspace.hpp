// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/NativeCompatibility.hpp>
#include <ModernRetro3dRenderer/ProfileRuntime.hpp>
#include <ModernRetro3dRenderer/GameLibrary.hpp>
#include <ModernRetro3dRenderer/CompatibilitySuggestions.hpp>
#include <ModernRetro3dRenderer/ProfileWorkbench.hpp>
#include <ModernRetro3dRenderer/CartridgeBackend.hpp>
#include <future>
#include <atomic>

namespace mrr {
// All native stepping, GPU work and publishing run between renderer calls on
// the console owner thread. draw() only queues actions.
class CompatibilityWorkspace {
  public:
    struct AuthoringLaunch {
        std::filesystem::path content, firmware;
        std::string backend, system;
        PeripheralConfiguration peripherals;
        std::string sha256;
    };
    CompatibilityWorkspace(IRenderer &, std::filesystem::path, const SpriteAtlas *, TextureId);
    ~CompatibilityWorkspace();
    void update(const std::function<void()> &releaseConsole);
    void draw();
    void stop();
    std::optional<AuthoringLaunch> takeAuthoringLaunch() { return std::exchange(authoringLaunch_, {}); }
    bool presented() const {
        return presented_;
    }
    bool visible{};
    void showLibrary(){visible=true;selectLibrary_=true;}
    void startingLibrary(std::string path){if(!path.empty())libraryPath_=std::move(path);} // No scan or native execution.
    void mediaRoot(std::filesystem::path path){mediaRoot_=std::move(path);}
    unsigned scanRequests() const noexcept {return scanRequests_;} // Frontend observation, not emulator state.

  private:
    IRenderer &renderer_;
    std::filesystem::path root_;
    const SpriteAtlas *atlas_{};
    TextureId atlasTexture_{};
    std::unique_ptr<compatibility::NativeScenarioHost> host_;
    compatibility::Runner runner_;
    compatibility::Database database_;
    std::optional<compatibility::Manifest> manifest_;
    std::vector<compatibility::Report> history_;
    std::optional<compatibility::Differential> comparison_;
    std::array<TextureId, 3> images_{};
    std::array<Vec2, 3> dimensions_{};
    std::string manifestPath_, contentRoot_, content_, output_ = "out/compatibility-ui", import_, filter_, message_;
    std::string copyId_ = "reviewed-compatibility-fix", asset_ = "robots", actor_ = "player";
    int object_ = 1, kind_ = 1, selectedRun_ = -1, selectedCheckpoint_ = 0, selectedIssue_ = 0, imageMode_ = 0;
    Vec3 offset_{};
    float scale_ = 1;
    bool feet_{}, captures_{}, memory_{}, confirmed_{}, allowProfileChange_{};
    bool start_{}, cancel_{}, export_{}, importRequested_{}, saveFix_{}, reloadDatabase_{};
    unsigned shownCheckpoint_{};
    bool finished_{}, presented_{};
    compatibility::LibraryCatalog library_;
    std::string libraryPath_, firmwarePath_, libraryOutput_ = "test-results/milestone14", libraryFilter_;
    std::vector<std::string> selectedHashes_;
    std::future<int> libraryJob_;
    std::atomic_bool libraryStop_{};
    bool scanLibrary_{}, runLibrary_{};
    unsigned scanRequests_{};
    int libraryMaximum_ = 5, libraryTimeout_ = 90;
    bool resumeLibrary_ = true;
    bool analyzeLibraryProfiles_{};
    int analysisFrames_=32,analysisBytes_=512,processMemoryMiB_=2048;
    std::string generatedProfiles_="profiles/generated";
    std::vector<compatibility::FixSuggestion> suggestions_;
    std::optional<AuthoringLaunch> authoringLaunch_;
    std::filesystem::path mediaRoot_;
    std::optional<media::GameSet> gameSet_;
    std::string gameSetFile_,gameSetId_="my-disc-game",gameSetLabel_="My disc game";
    bool createGameSet_{},saveGameSet_{},readGameSet_{},launchGameSet_{},groupConfirmed_{};
    void gameSets();
    void clearImages();
    void refreshImages();
    const compatibility::Report *report() const;
    void matrix();
    void scenario();
    void accuracy();
    void objects();
    void failures();
    void history();
    void library();
    bool coverageLibrary_{};
    bool selectLibrary_{};
    int coveragePage_{};
    unsigned coverageCatalogRecords_{};
    void suggestions();
    std::vector<authoring::CoverageRow> coverage_;
    std::future<std::vector<authoring::CoverageRow>> coverageJob_;
    std::atomic_bool coverageStop_{};
    std::atomic_uint coverageDone_{},coveragePlanned_{};
    bool refreshCoverage_{},coverageModelScope_{};
    int coverageRow_{},coverageMode_{};
    void profileCoverage();
};
} // namespace mrr
