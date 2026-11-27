#pragma once
#include <ModernRetro3dRenderer/DeclarativeDecoder.hpp>
#include <ModernRetro3dRenderer/ProfileWizard.hpp>
#include <ModernRetro3dRenderer/ProfileExchange.hpp>
#include <array>

namespace mrr {
// Owns copied observations only. All adapter calls stay on ConsoleSession's thread.
class GameAnalysisUi {
  public:
    using Graphics = std::function<std::vector<analysis::GraphicsReference>()>;
    bool visible{}, timelineChanged{};
    bool requestCompatibility{};
    void selectTab(unsigned index) {
        requestedTab_ = index;
    }
    analysis::DecoderProgram draft;
    std::string projectDraft() const;
    void restoreProjectDraft(std::string_view);
    void bind(analysis::Context);
    void discontinuity();
    void update(ICartridgeBackend &, const std::filesystem::path &, const Graphics &,
                const std::function<void(const analysis::AuthoringBundle &)> &activate,
                const std::function<void(InputState)> &step,
                const std::function<std::shared_ptr<const Graphics3DFrame>()> &geometry);
    void observed(ICartridgeBackend &, const InputState &, const Graphics &);
    void draw(const ICartridgeBackend &);
    bool drivesFrames() const {
        return replaying_ || trialRemaining_ || trial_;
    }
    void beginSearch(ICartridgeBackend &, const Graphics &);
    void refineSearch(ICartridgeBackend &, const Graphics &);
    analysis::MemorySearch search;
    analysis::Experiment experiment;
    std::vector<analysis::Candidate> candidates;
    analysis::SearchSpec spec;
    analysis::Query query;
    analysis::Action action = analysis::Action::still;
    analysis::Meaning meaning = analysis::Meaning::horizontal;
    std::string status;

  private:
    analysis::Context context_;
    analysis::RankWeights weights_;
    std::vector<analysis::AssetAssignment> assets_;
    bool trial_{}, trialRefine_{};
    unsigned trialFrames_ = 8, trialRemaining_{};
    InputState trialInput_;
    std::vector<std::string> groupIds_;
    std::string groupName_ = "authored-group", animationReference_ = "sprite/0";
    int recordingFrame_{};
    std::shared_ptr<const analysis::Snapshot> snapshot_;
    std::vector<analysis::GraphicsReference> graphics_;
    analysis::ObjectTracker tracker_;
    std::vector<analysis::Association> associations_;
    analysis::AnimationPattern animation_;
    std::vector<analysis::ObjectObservation> previewObjects_;
    bool rawScreenMappings_{};
    float anchorX_{}, anchorY_{};
    unsigned previewWidth_ = 320, previewHeight_ = 240;
    std::vector<analysis::AnimationTransition> transitions_;
    analysis::Recording recording_;
    analysis::StudioImport studio_;
    analysis::DomainMapping domain_;
    bool importCandidates_{}, exportCandidates_{}, importStudio_{}, exportStudio_{};
    std::size_t replayIndex_{};
    unsigned verifiedOutputs_{};
    InputState lastInput_;
    bool recordingActive_{}, replaying_{}, includeBytes_{};
    bool begin_{}, refine_{}, capture_{}, rank_{}, preview_{}, save_{}, activate_{}, loadDraft_{}, saveDraft_{},
        saveRecording_{}, loadRecording_{}, record_{}, replay_{}, cancel_{};
    unsigned object_{}, candidate_{}, predicate_{}, actionIndex_{}, meaningIndex_{}, replacement_{};
    std::string value_ = "0", upper_ = "255", label_ = "Controlled observation", notes_ = "", field_ = "x",
                cameraField_ = "eyeX";
    std::string id_ = "analyzed-game", name_ = "Analyzed game", local_ = "analysis/session.json", importPath_,
                savedDraft_;
    std::vector<analysis::DecoderProgram> undo_, redo_;
    std::optional<unsigned> requestedTab_;
    analysis::Mapping fieldDraft_;
    std::string selectedField_ = "x";
    std::string globalRole_="scene";
    bool cameraMapping_{};
    bool reconsiderVerified_{};
    authoring::WizardProgress wizard_;
    bool saveWizard_{},loadWizard_{};
    std::string wizardFile_="analysis/profile-wizard.json";
    bool packageExport_{},packageImport_{},revisionHead_{},revisionSave_{},revisionRestore_{},revisionExport_{},revisionCompare_{};
    bool redistribution_{},originalAssets_{};
    std::string exchangeVisual_,exchangeAuthor_,exchangeLicense_="MIT",exchangeSource_,exchangeAttribution_,
        exchangeFile_="analysis/community-package.json",quarantine_="community-quarantine",revisionId_,otherRevision_,revisionHeadBytes_;
    std::vector<std::string> revisionChanges_;
    void captureObservation(ICartridgeBackend &, const Graphics &);
    void checkpoint();
};
} // namespace mrr
