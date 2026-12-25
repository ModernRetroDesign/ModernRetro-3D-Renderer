// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/RemasterPackage.hpp>
#include <algorithm>
#include <array>
#include <atomic>
#include <future>
#include <mutex>
#include <optional>

namespace mrr {
class ProjectWorkspace {
  public:
    struct Editor {
        std::string id;
        std::function<std::string()> snapshot;
        std::function<void(std::string_view)> restore;
        std::function<void(std::string_view, const project::Path &)> restoreWithAssets;
    };
    struct Source {
        project::Path root;
        project::Component component;
    };
    explicit ProjectWorkspace(project::Path profileRoot, bool privateStorage = true,
                              project::Path explicitPrivateRoot = {});
    ~ProjectWorkspace();
    void editor(Editor);
    const std::vector<Editor> &editorBindings() const { return editors_; }
    void target(std::optional<project::Target> value) {
        if (target_ != value)
            autoApply_ = true;
        target_ = std::move(value);
    }
    void sources(std::vector<Source> value) { sources_ = std::move(value); }
    void update(); // Between renderer calls; jobs never invoke editor callbacks.
    void draw();
    void openTab(unsigned index) {
        visible = true;
        requestedTab_ = int(std::min(index, 2U));
    }
    void inspect(const project::Path &);
    void startingDirectory(const project::Path&); // Only prefill new-project/package fields; no IO publication.
    bool busy() const { return job_.valid() || bool(pendingJob_) || bool(transaction_) || previewPreparing_; }
    const project::Session *currentProject() const { return busy() ? nullptr : session_.get(); }
    const std::string &status() const { return message_; }
    bool lastProjectOpenSucceeded() const {return !busy()&&projectOpenSucceeded_;}
    project::Preflight launchPreflight(const project::Target&) const;
    void createProject(const project::Path &, project::Document);
    void openProject(const project::Path &);
    void saveProject();
    void attachPrivateCapture(const project::Path&);
    void closeProject(project::Close);
    void undoProject();
    void redoProject();
    void configureAutosave(bool enabled,int intervalSeconds,int idleSeconds);
    void recoverProject(std::string revision);
    void installReviewed();
    void upgradeReviewed();
    void setPackageEnabled(std::string, bool);
    void setPackageOrder(std::string, int);
    void rollbackPackage(std::string);
    void uninstallPackage(std::string);
    void cancelOperation() { cancel_ = true; }
    bool requestExit();
    bool requestCloseForNavigation() {
        if(quitRequested_)return false;
        const bool ready=requestExit();quitRequested_=false;return ready;
    }
    bool closePending() const noexcept {return closeRequested_;}
    bool exitReady() const { return quitRequested_ && !busy() && !session_; }
    bool exitPending() const noexcept {return quitRequested_;}
    bool storageReady() const noexcept {return storageEnabled_&&bool(registry_);}
    bool visible{};
    // Resource publication is owned by the caller, between render calls. Never
    // reloads native content or calls a native state/execution interface.
    std::function<void(const project::Path &, const project::Document &)> activate;
    std::function<void()> original;
    std::function<bool()> activationReady;
    std::function<bool()> activationValid;
    std::function<void()> publishActivation;
    std::function<void()> abortActivation;

  private:
    void launch(std::string, std::function<void(const project::Operation &)>);
    void registryOperation(std::string, project::PackageChange, bool refreshPresentation = true);
    void advanceTransaction();
    void snapshotEditors();
    void prepareEditorAssets(const project::Operation &);
    void restoreEditors(const project::Json &before);
    void diagnostics(std::string_view operation, bool success);
    void projectPanel();
    void packagePanel();
    void recoveryPanel();
    project::Path profileRoot_, privateRoot_;
    project::Path editorAssetRoot_;
    std::unique_ptr<project::Session> session_;
    std::unique_ptr<project::Registry> registry_;
    std::vector<Editor> editors_;
    std::vector<Source> sources_;
    std::optional<project::Target> target_;
    project::Preflight preflight_;
    std::optional<project::Package> reviewedPackage_;
    project::Path reviewedRoot_;
    std::vector<project::Conflict> reviewedConflicts_;
    std::string displayedProject_, displayedName_, displayedCreator_;
    std::vector<std::string> comparison_;
    project::Json lastEditors_ = project::Json::object();
    project::Json baselineEditors_ = project::Json::object();
    std::future<void> job_;
    std::function<void(const project::Operation &)> pendingJob_;
    std::optional<std::pair<project::Path, project::Document>> readyPresentation_;
    std::unique_ptr<project::PackageTransaction> transaction_;
    std::optional<project::Target> transactionTarget_;
    unsigned transactionPhase_{};
    bool transactionRefresh_{};
    std::string transactionNotice_;
    bool autoApply_{};
    bool originalRequested_{}, previewPreparing_{};
    bool quitRequested_{};
    std::atomic_bool cancel_{};
    std::atomic_uint progress_{}, total_{};
    std::mutex phaseMutex_;
    std::string phase_, message_, operation_;
    std::array<char, 1024> projectPath_{}, packagePath_{};
    std::array<char, 128> id_{};
    std::array<char, 97> dependencyId_{}, conflictId_{};
    std::array<char, 32> dependencyVersion_{};
    bool dependencyOptional_{};
    std::array<char, 257> creator_{}, name_{};
    std::array<char, 256> componentPath_{}, componentId_{}, selectedFile_{};
    std::array<char, 1025> rightsCreator_{}, rightsLicense_{};
    std::array<char, 4097> rightsSource_{}, rightsAttribution_{};
    std::vector<char> licenseNotice_ = std::vector<char>(32769);
    int componentKind_{};
    bool rightsReviewed_{}, rightsRedistribute_{}, rightsOriginal_{};
    bool closeRequested_{}, restoreRequested_{}, storageEnabled_{}, projectOpenSucceeded_{};
    unsigned settle_{};
    bool autosaveEnabled_ = true;
    int autosaveSeconds_ = 60, idleSeconds_ = 3;
    float textScale_ = 2;
    int requestedTab_ = -1;
    std::chrono::steady_clock::time_point nextAutosave_ =
                                              std::chrono::steady_clock::now() + std::chrono::seconds(60),
                                          edited_ = std::chrono::steady_clock::now();
};
} // namespace mrr
