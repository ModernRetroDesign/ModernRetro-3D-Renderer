#include "GameAnalysisUi.hpp"
#include "AuthoringUiScale.hpp"
#include <imgui.h>
#include <algorithm>
#include <cstdio>
#include <cmath>
#include <stdexcept>
#include <utility>
#include <cfloat>

namespace mrr {
namespace {
using namespace analysis;
constexpr double zeroWeight = 0, tenWeight = 10;
bool text(const char *label, std::string &value, std::size_t maximum = 512) {
    std::array<char, 1024> buffer{};
    std::snprintf(buffer.data(), buffer.size(), "%s", value.c_str());
    if (ImGui::InputText(label, buffer.data(), std::min(buffer.size(), maximum + 1))) {
        value = buffer.data();
        return true;
    }
    return false;
}
void u64(const char *label, std::uint64_t &value) {
    ImGui::InputScalar(label, ImGuiDataType_U64, &value);
}
void uint(const char *label, unsigned &value, unsigned minimum, unsigned maximum) {
    int v = int(value);
    if (ImGui::InputInt(label, &v))
        value = unsigned(std::clamp(v, int(minimum), int(maximum)));
}
void encoding(Encoding &e) {
    int kind = int(e.kind);
    if (ImGui::Combo("Storage type", &kind, "Unsigned\0Signed\0Float\0Fixed point\0Bit field\0Boolean\0Bytes\0"))
        e.kind = ValueKind(kind);
    uint("Width (bytes)", e.width, 1, e.kind == ValueKind::bytes ? 64 : 8);
    bool big = e.order == ByteOrder::big;
    if (ImGui::Checkbox("Big endian", &big))
        e.order = big ? ByteOrder::big : ByteOrder::little;
    if (e.kind == ValueKind::fixed) {
        uint("Fraction bits", e.fractionalBits, 0, 63);
        ImGui::Checkbox("Signed fixed storage", &e.signedStorage);
    }
    if (e.kind == ValueKind::bitfield) {
        u64("Mask", e.mask);
        uint("Shift", e.shift, 0, 63);
    }
    ImGui::InputDouble("Scale", &e.scale);
    ImGui::InputDouble("Bias", &e.bias);
}
void mappingEditor(Mapping &m) {
    bool isConstant = m.constant.has_value();
    if (ImGui::Checkbox("Presentation constant", &isConstant)) {
        if (isConstant)
            m = constant(0);
        else
            m.constant.reset();
    }
    if (m.constant) {
        double v = number(*m.constant).value_or(0);
        if (ImGui::InputDouble("Constant", &v))
            m.constant = v;
    } else {
        text("Region", m.location.region, 64);
        u64("Offset", m.location.offset);
        bool bank = m.location.bank.has_value();
        if (ImGui::Checkbox("Qualify bank", &bank))
            m.location.bank = bank ? std::optional(0U) : std::nullopt;
        if (m.location.bank)
            uint("Bank", *m.location.bank, 0, 65535);
        ImGui::Checkbox("Indexed by object stride", &m.indexed);
        uint("Prior memory observation (frames)", m.frameDelay, 0, 8);
        ImGui::TextDisabled("Copied presentation evidence only. Missing prior frames retain native output.");
        encoding(m.encoding);
        if (ImGui::TreeNode("Pointer chain (bounded)")) {
            if (m.pointers.size() < 8 && ImGui::Button("Add pointer step"))
                m.pointers.emplace_back();
            for (unsigned i = 0; i < m.pointers.size(); ++i) {
                ImGui::PushID(int(i));
                auto &p = m.pointers[i];
                ImGui::Text("Step %u", i);
                text("Target region", p.targetRegion, 64);
                uint("Pointer bytes", p.encoding.width, 1, 8);
                bool big = p.encoding.order == ByteOrder::big;
                if (ImGui::Checkbox("Pointer big endian", &big))
                    p.encoding.order = big ? ByteOrder::big : ByteOrder::little;
                u64("Address mask", p.addressMask);
                u64("Target base", p.targetBase);
                ImGui::InputScalar("Displacement", ImGuiDataType_S64, &p.displacement);
                bool banked = p.bank.has_value();
                if (ImGui::Checkbox("Target bank", &banked))
                    p.bank = banked ? std::optional(0U) : std::nullopt;
                if (p.bank)
                    uint("Target bank number", *p.bank, 0, 65535);
                ImGui::PopID();
            }
            if (!m.pointers.empty() && ImGui::Button("Remove last pointer"))
                m.pointers.pop_back();
            ImGui::TreePop();
        }
    }
    text("Mapping evidence", m.evidence);
    bool verified = m.review == Review::userVerified;
    if (ImGui::Checkbox("I verified this mapping", &verified))
        m.review = verified ? Review::userVerified : Review::candidate;
}
void conditions(std::vector<Condition> &list, const ObjectRule &rule) {
    if (list.size() < 16 && ImGui::Button("Add condition") && !rule.fields.empty())
        list.push_back({rule.fields.begin()->first, ConditionOp::equal, std::uint64_t{}});
    for (unsigned i = 0; i < list.size(); ++i) {
        ImGui::PushID(int(i));
        auto &c = list[i];
        if (ImGui::BeginCombo("Field", c.field.c_str())) {
            for (const auto &[role, m] : rule.fields) {
                static_cast<void>(m);
                if (ImGui::Selectable(role.c_str(), c.field == role))
                    c.field = role;
            }
            ImGui::EndCombo();
        }
        int op = int(c.op);
        if (ImGui::Combo("Comparison", &op, "Equal\0Not equal\0Less\0Less or equal\0Greater\0Greater or equal\0"))
            c.op = ConditionOp(op);
        double v = number(c.value).value_or(0);
        if (ImGui::InputDouble("Compared value", &v))
            c.value = v;
        ImGui::PopID();
    }
    if (!list.empty() && ImGui::Button("Remove last condition"))
        list.pop_back();
}
void requireResult(const EmulatorResult<> &r) {
    if (!std::holds_alternative<std::monostate>(r))
        throw std::runtime_error("Emulator rejected analysis playback action");
}
} // namespace
void GameAnalysisUi::bind(analysis::Context context) {
    const bool open = visible;
    *this = GameAnalysisUi{};
    visible = open;
    context_ = std::move(context);
    draft.scene = "analyzed-game";
    savedDraft_ = analysis::serializeProgram(draft);
}
void GameAnalysisUi::checkpoint() {
    undo_.push_back(draft);
    if (undo_.size() > 16)
        undo_.erase(undo_.begin());
    redo_.clear();
}
void GameAnalysisUi::discontinuity() {
    trial_=trialRefine_=recordingActive_=replaying_=false;trialRemaining_=0;replayIndex_=0;
    begin_=refine_=capture_=rank_=preview_=record_=replay_=cancel_=false;
    snapshot_.reset();graphics_.clear();tracker_.clear();associations_.clear();previewObjects_.clear();transitions_.clear();
    search=analysis::MemorySearch{};experiment.clear();lastInput_={};timelineChanged=false;
    status="Native timeline restored: transient observations/playback cleared; authored drafts and saved evidence retained";
}
void GameAnalysisUi::captureObservation(ICartridgeBackend &core, const Graphics &graphics) {
    using namespace analysis;
    Selection selection{spec.region, spec.offset, spec.size, spec.bank};
    snapshot_ = std::make_shared<Snapshot>(capture(core, context_, std::span(&selection, 1)));
    graphics_ = graphics();
    experiment.append({snapshot_, lastInput_, action, label_, graphics_, {}});
    status =
        "Captured frame " + std::to_string(snapshot_->frame) + "; owned bytes " + std::to_string(snapshot_->byteSize());
}
void GameAnalysisUi::beginSearch(ICartridgeBackend &core, const Graphics &graphics) {
    experiment.clear();
    captureObservation(core, graphics);
    search.begin(snapshot_, spec, query);
    candidates.clear();
    candidate_ = 0;
}
void GameAnalysisUi::refineSearch(ICartridgeBackend &core, const Graphics &graphics) {
    captureObservation(core, graphics);
    search.refine(snapshot_, query);
    candidates.clear();
    candidate_ = 0;
}
void GameAnalysisUi::observed(ICartridgeBackend &core, const InputState &input, const Graphics &graphics) {
    lastInput_ = input;
    if(core.controllerMask()!=1&&recordingActive_){recordingActive_=false;
        status="INTEGRATION_LIMITATION: analysis recordings contain player one only; multiplayer recording is unavailable";}
    if (!recordingActive_)
        return;
    try {
        std::shared_ptr<analysis::Snapshot> snap;
        try {
            snap = std::make_shared<analysis::Snapshot>(analysis::capture(core, context_, recording_.selections));
        } catch (const std::exception &) {
            const auto frame = std::get<std::uint64_t>(core.frameNumber());
            if (frame > 32)
                throw;
            snap = std::make_shared<analysis::Snapshot>();
            snap->context = context_;
            snap->frame = frame;
        }
        recording_.append({snap,
                           input,
                           action,
                           label_,
                           snap->regions.empty() ? std::vector<analysis::GraphicsReference>{} : graphics(),
                           {}});
    } catch (const std::exception &e) {
        recordingActive_ = false;
        status = e.what();
    }
}
void GameAnalysisUi::update(ICartridgeBackend &core, const std::filesystem::path &root, const Graphics &graphics,
                            const std::function<void(const analysis::AuthoringBundle &)> &activate,
                            const std::function<void(InputState)> &step,
                            const std::function<std::shared_ptr<const Graphics3DFrame>()> &geometry) {
    using namespace analysis;
    if(core.controllerMask()!=1&&(record_||replay_||trial_||trialRemaining_||recordingActive_||replaying_)){
        record_=replay_=trial_=recordingActive_=replaying_=false;trialRemaining_=0;
        status="INTEGRATION_LIMITATION: single-player analysis tapes/trials require only native port one; live multiplayer remains available";
    }
    try {
        if(std::exchange(packageImport_,false)) {
            const auto package=authoring::parsePackage(readLocalJson(importPath_,16*1024*1024,2000000));
            const std::filesystem::path relative(quarantine_);
            if(relative.empty()||relative.is_absolute()||relative.has_root_path()||relative.string().find(':')!=std::string::npos)
                throw std::runtime_error("Quarantine must be a new relative directory inside the profile root");
            for(const auto& part:relative)if(part=="..")throw std::runtime_error("Quarantine directory escapes profile root");
            authoring::quarantinePackage(root/relative,package);
            status="Imported "+package.id+"; external quality claim: "+package.quality+". No local verification or activation. Inspect the isolated root and explicitly reopen with --profiles.";
        }
        if(packageExport_||revisionSave_) {
            const bool exporting=std::exchange(packageExport_,false),saving=std::exchange(revisionSave_,false);
            ProfileManager manager(root);const auto visual=exchangeVisual_.empty()?id_+"-visual":exchangeVisual_;
            const auto profile=manager.prepare(visual);
            authoring::Attribution provenance{exchangeAuthor_,exchangeLicense_,exchangeSource_,exchangeAttribution_,redistribution_,originalAssets_};
            std::map<std::string,authoring::Attribution> assets;
            for(const auto& [path,unused]:profile->dependencies) {
                static_cast<void>(unused);const auto relative=path.lexically_relative(std::filesystem::canonical(root)).generic_string();
                if(relative.starts_with("assets/"))assets.emplace(relative,provenance);
            }
            if(exporting) {
                const auto package=authoring::collectPackage(manager,visual,provenance,assets);
                if(std::filesystem::exists(root/exchangeFile_))throw std::runtime_error("Package file already exists; select a new filename");
                writeLocalJson(root,exchangeFile_,authoring::serializePackage(package),2000000);status="Exported a local portable data package; no content uploaded";
            }
            if(saving) {
                const auto package=authoring::collectSnapshot(manager,visual,exchangeAuthor_);
                const auto directory=root/"analysis"/"revisions"/package.id;std::filesystem::create_directories(directory);
                authoring::RevisionStore store(directory);const auto revision=store.save(package,exchangeAuthor_,revisionHeadBytes_);
                revisionId_=revision.id;revisionHeadBytes_=store.head();status="Saved revision "+revision.id+" with "+std::to_string(revision.changed.size())+" changed paths; active presentation unchanged";
            }
        }
        if(revisionHead_||revisionRestore_||revisionExport_||revisionCompare_) {
            const bool refresh=std::exchange(revisionHead_,false),restore=std::exchange(revisionRestore_,false);
            const bool exporting=std::exchange(revisionExport_,false),comparing=std::exchange(revisionCompare_,false);
            ProfileManager manager(root);const auto profile=manager.prepare(exchangeVisual_.empty()?id_+"-visual":exchangeVisual_);
            const auto directory=root/"analysis"/"revisions"/profile->game;std::filesystem::create_directories(directory);authoring::RevisionStore store(directory);
            if(refresh){revisionHeadBytes_=store.head();status="Read current revision head; subsequent saves check for conflicting edits";}
            if(comparing)revisionChanges_=store.compare(revisionId_,otherRevision_);
            if(exporting) {
                if(std::filesystem::exists(root/exchangeFile_))throw std::runtime_error("Package file already exists; choose a new export filename");
                writeLocalJson(root,exchangeFile_,authoring::serializePackage(store.read(revisionId_).snapshot),2000000);
                status="Exported immutable revision snapshot; import into a new isolated root for explicit activation";
            }
            if(restore) {
                const auto restored=store.restore(revisionId_,exchangeAuthor_,revisionHeadBytes_);revisionHeadBytes_=store.head();revisionId_=restored.id;
                status="Restored snapshot as new revision "+restored.id+". Use a private checkout for review and explicit activation; current presentation preserved.";
            }
        }
        if(saveWizard_) {
            saveWizard_=false;wizard_.context=context_;wizard_.program=draft;wizard_.assets=assets_;
            wizard_.id=id_;wizard_.name=name_;wizard_.replacement=replacement_;
            writeLocalJson(root,wizardFile_,authoring::serializeWizard(wizard_));
            status="Saved wizard progress; no profile activated";
        }
        if(loadWizard_) {
            loadWizard_=false;const auto loaded=authoring::parseWizard(readLocalJson(root/wizardFile_),context_);
            checkpoint();wizard_=loaded;draft=loaded.program;assets_=loaded.assets;id_=loaded.id;name_=loaded.name;replacement_=loaded.replacement;
            savedDraft_=serializeProgram(draft);status="Resumed wizard for the exact loaded content and observation configuration";
        }
        if (cancel_) {
            cancel_ = false;
            search.cancel();
            recordingActive_ = replaying_ = false;
            trialRemaining_ = 0;
            trial_ = false;
            status = "Cancelled; published results retained";
        }
        if (trial_) {
            trial_ = false;
            trialRemaining_ = trialFrames_;
            trialInput_ = {};
            switch (action) {
            case Action::left:
                trialInput_.left = true;
                break;
            case Action::right:
                trialInput_.right = true;
                break;
            case Action::forward:
                trialInput_.up = true;
                break;
            case Action::backward:
                trialInput_.down = true;
                break;
            case Action::jump:
                trialInput_.primary = true;
                break;
            case Action::attack:
            case Action::fire:
                trialInput_.secondary = true;
                break;
            case Action::camera:
                trialInput_.cameraRight = true;
                trialInput_.shoulderR = true;
                break;
            default:
                break;
            }
        }
        if (trialRemaining_) {
            step(trialInput_);
            if (!--trialRemaining_) {
                if (trialRefine_)
                    refineSearch(core, graphics);
                else
                    captureObservation(core, graphics);
                status = "Controlled emulator-input trial captured. Release/settle before a stillness trial.";
            }
        }
        if (begin_) {
            begin_ = false;
            beginSearch(core, graphics);
        }
        if (refine_) {
            refine_ = false;
            refineSearch(core, graphics);
        }
        if (capture_) {
            capture_ = false;
            captureObservation(core, graphics);
        }
        if (search.running() && search.advance(4096)) {
            candidates.clear();
            for (unsigned i = 0; i < std::min<std::size_t>(search.count(), 4096); ++i)
                candidates.push_back(search.candidate(i));
            status = "Scan complete; " + std::to_string(search.count()) + " survivors";
        }
        if (rank_) {
            rank_ = false;
            candidates = rank(search, experiment, meaning, weights_);
            candidate_ = 0;
            status = "Ranked surviving candidates; score is evidence support, not probability";
        }
        if (record_ || replay_) {
            const bool startRecord = std::exchange(record_, false);
            replay_ = false;
            recordingActive_ = replaying_ = false;
            if (!core.cartridge())
                throw std::runtime_error("Load a cartridge first");
            if (!startRecord && (recording_.context != context_ || !recording_.resetAnchored ||
                                 recording_.initialState != "reload" || recording_.frames.empty()))
                throw std::runtime_error("Replay requires a matching cold-load anchored recording");
            if (startRecord) {
                if (spec.region.empty() || !spec.size || spec.size > 16 * 1024 * 1024)
                    throw std::runtime_error("Choose a bounded recording memory window first");
            } else {
                bool output = false;
                for (unsigned i = 0; i < recording_.frames.size(); ++i) {
                    if (recording_.frames[i].snapshot->frame != i + 1)
                        throw std::runtime_error("Replay requires consecutive inputs from frame one");
                    output |=
                        recording_.frames[i].snapshot->videoDigest || !recording_.frames[i].snapshot->regions.empty();
                }
                if (!output)
                    throw std::runtime_error("No comparable outputs in recording");
            }
            const auto path = core.cartridge()->path;
            requireResult(core.loadRom(path));
            timelineChanged = true;
            if (!core.cartridge() || core.cartridge()->sha256 != context_.romHash)
                throw std::runtime_error("ROM changed during cold load");
            if (startRecord) {
                recording_ = {};
                recording_.context = context_;
                recording_.id = id_;
                recording_.initialState = "reload";
                recording_.resetAnchored = true;
                recording_.selections = {{spec.region, spec.offset, spec.size, spec.bank}};
                recordingActive_ = true;
                status = "Recording from cold load (bounded to 4096 frames / 64 MiB)";
            } else {
                replayIndex_ = 0;
                verifiedOutputs_ = 0;
                replaying_ = true;
                status = "Cold-load replay: comparing original outputs";
            }
        }
        if (replaying_) {
            const auto &expected = recording_.frames.at(replayIndex_);
            requireResult(core.setInput(expected.input));
            requireResult(core.stepFrame(core.paused() ? StepMode::singleFrame : StepMode::running));
            timelineChanged = true;
            Recording a, b;
            a.context = b.context = context_;
            a.frames.push_back(expected);
            Observation actual;
            actual.input = expected.input;
            if (expected.snapshot->regions.empty()) {
                auto snap = std::make_shared<Snapshot>();
                snap->context = context_;
                snap->frame = std::get<std::uint64_t>(core.frameNumber());
                if (expected.snapshot->videoDigest) {
                    const auto v = core.videoFrame();
                    if (const auto *frame = std::get_if<VideoFrame>(&v))
                        snap->videoDigest = contentDigest(frame->rgba8);
                }
                actual.snapshot = snap;
            } else
                actual.snapshot = std::make_shared<Snapshot>(capture(core, context_, recording_.selections));
            b.frames.push_back(actual);
            const auto comparison = compareRecordings(a, b);
            if (comparison.compared)
                ++verifiedOutputs_;
            const bool unavailable = !expected.snapshot->videoDigest && expected.snapshot->regions.empty();
            if (!comparison.equal && !unavailable) {
                replaying_ = false;
                status = "Replay diverged at sample " + std::to_string(replayIndex_) + ": " +
                         (comparison.differences.empty() ? "output unavailable" : comparison.differences.front());
            } else if (++replayIndex_ == recording_.frames.size()) {
                replaying_ = false;
                status = "Replay completed " + std::to_string(replayIndex_) + " inputs; verified " +
                         std::to_string(verifiedOutputs_) + " output frames";
            }
        }
        if (saveRecording_) {
            saveRecording_ = false;
            writeLocalJson(root, local_, serializeRecording(recording_, {includeBytes_}));
            status = "Saved recording: " + local_;
        }
        if (loadRecording_) {
            loadRecording_ = false;
            recordingActive_ = replaying_ = false;
            recording_ = parseRecording(readLocalJson(std::filesystem::path(importPath_)));
            status = "Loaded recording; identity checked before replay";
        }
        if (saveDraft_) {
            saveDraft_ = false;
            const auto json = serializeProgram(draft);
            validateProgram(json);
            writeLocalJson(root, local_, json);
            savedDraft_ = json;
            status = "Saved validated decoder draft";
        }
        if (loadDraft_) {
            loadDraft_ = false;
            auto loaded = parseProgram(readLocalJson(std::filesystem::path(importPath_)));
            checkpoint();
            draft = std::move(loaded);
            savedDraft_ = serializeProgram(draft);
            status = "Loaded declarative draft";
        }
        if (preview_) {
            preview_ = false;
            auto program = draft;
            program.complete = true;
            DecoderMemory memory;
            memory.id = std::string(declarativeDecoderId);
            memory.version = 1;
            memory.rules = serializeProgram(program);
            DeclarativeDecoder preview(core, context_, memory);
            if (program.existingGeometry || program.camera.existing ||
                std::ranges::any_of(program.objects, [](const auto &o) { return o.graphicsSource.has_value(); }))
                preview.graphics(geometry());
            const auto frame = preview.decode();
            if (!frame)
                throw std::runtime_error(std::string(preview.diagnostic()));
            std::vector<ObjectObservation> observed;
            const auto video = core.videoFrame();
            if (const auto *v = std::get_if<VideoFrame>(&video)) {
                previewWidth_ = v->width;
                previewHeight_ = v->height;
            }
            graphics_ = graphics();
            const bool screen =
                std::ranges::any_of(graphics_, [](const auto &g) { return g.space == CoordinateSpace::screen; });
            for (const auto &o : frame->objects) {
                auto position = o.transform.position;
                auto space = CoordinateSpace::world;
                if (screen) {
                    space = CoordinateSpace::screen;
                    if (!rawScreenMappings_) {
                        if (!frame->camera)
                            throw std::runtime_error("Projection preview requires a camera");
                        const auto ndc = projectToNdc(
                            clipFromWorld(*frame->camera, float(previewWidth_) / previewHeight_), position);
                        if (!ndc)
                            continue;
                        position = {(ndc->x + 1) * .5F * previewWidth_, (1 + ndc->y) * .5F * previewHeight_, 0};
                    }
                    position.x -= anchorX_;
                    position.y -= anchorY_;
                }
                observed.push_back({o.id, "authored " + std::to_string(o.id.value_or(0)), "", "", position, space,
                                    Review::userVerified, o.visible});
            }
            previewObjects_ = observed;
            if (!tracker_.tracks().empty() && frame->number <= tracker_.tracks().back().last)
                tracker_.clear();
            tracker_.update(frame->number, observed);
            associations_ = associate(tracker_.tracks(), graphics_,
                                      screen ? CoordinateSpace::screen : CoordinateSpace::world, screen ? 16.F : 1.F);
            status = "Read-only live preview: " + std::to_string(frame->objects.size()) +
                     " objects. Compare raw pixel coordinates before presentation scaling.";
        }
        if (importCandidates_) {
            importCandidates_ = false;
            auto imported = parseCandidates(readLocalJson(std::filesystem::path(importPath_)));
            for (auto &c : imported) {
                if (c.context != context_)
                    throw std::runtime_error("Candidate ROM/backend/revision/configuration differs");
                if (c.review == Review::automaticallyValidated || c.review == Review::userVerified) {
                    c.review = Review::inferred;
                    c.evidence.push_back("Imported review claim requires local verification");
                }
            }
            candidates = std::move(imported);
            candidate_ = 0;
            status = "Imported matching local candidates";
        }
        if (exportCandidates_) {
            exportCandidates_ = false;
            writeLocalJson(root, local_, serializeCandidates(candidates));
            status = "Saved discoveries with typed evidence and provenance";
        }
        if (importStudio_) {
            importStudio_ = false;
            studio_ = analysis::importStudio(readLocalJson(std::filesystem::path(importPath_)), std::span(&domain_, 1),
                                             context_);
            candidates = studio_.candidates;
            candidate_ = 0;
            status = "Studio import: " + std::to_string(candidates.size()) + " scalar candidates; " +
                     std::to_string(studio_.issues.size()) + " issues. Original document retained.";
        }
        if (exportStudio_) {
            exportStudio_ = false;
            writeLocalJson(root, local_, analysis::exportStudio(studio_));
            status = "Losslessly exported retained Studio source document";
        }
        if (save_ || activate_) {
            const bool use = std::exchange(activate_, false);
            save_ = false;
            const auto video = core.videoFrame();
            const auto *native = std::get_if<VideoFrame>(&video);
            const auto bundle = assignAssets(authorProfile(draft, context_, id_, name_,
                                                           replacement_ == 0   ? "sprite"
                                                           : replacement_ == 1 ? "mesh"
                                                                               : "original",
                                                           native ? native->width : 320, native ? native->height : 240),
                                             assets_);
            const auto gameFile=root/"games"/(bundle.gameId+".json"),visualFile=root/"visuals"/(bundle.gameId+"-visual.json");
            if((std::filesystem::exists(gameFile)&&readLocalJson(gameFile)!=bundle.gameJson)||
               (std::filesystem::exists(visualFile)&&readLocalJson(visualFile)!=bundle.visualJson))
                throw std::runtime_error("This profile ID already contains different mappings. Choose a new Save-as ID; use immutable revisions for history and restoration.");
            exportProfile(root, bundle);
            savedDraft_ = serializeProgram(draft);
            if (use)
                activate(bundle);
            status = use ? "Exported and reloaded; live activation requested. Copied-history profiles may remain staged; see console status. Gameplay was not reset."
                         : "Exported valid game and visual JSON profiles";
        }
    } catch (const std::exception &e) {
        replaying_ = false;
        status = e.what();
    }
}
void GameAnalysisUi::draw(const ICartridgeBackend &core) {
    using namespace analysis;
    if (!visible)
        return;
    const float uiScale=authoringUiScale();
    ImGui::SetNextWindowPos({16*uiScale, 16*uiScale}, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize({std::min(920*uiScale,ImGui::GetIO().DisplaySize.x*.94F),std::min(670*uiScale,ImGui::GetIO().DisplaySize.y*.92F)}, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowBgAlpha(.98F);
    if (!ImGui::Begin("Game analysis and profile authoring", &visible)) {
        ImGui::End();
        return;
    }
    ImGui::SetWindowFontScale(authoringUiFontScale());
    ImGui::TextWrapped("%s / %s / ROM %s", context_.backend.c_str(), context_.console.c_str(),
                       context_.romHash.c_str());
    ImGui::TextWrapped("%s", status.c_str());
    if (ImGui::Button("Cancel scan / recording / replay"))
        cancel_ = true;
    std::optional<unsigned> navigation;
    if (ImGui::BeginTabBar("Analysis tools")) {
        if(ImGui::BeginTabItem("Profile wizard",nullptr,requestedTab_==8?ImGuiTabItemFlags_SetSelected:0)) {
            static constexpr std::array stages{"A - Identify game","B - Gameplay interpretation","C - Graphics interpretation",
                "D - Visual configuration","E - Validate scenarios","F - Save and export"};
            int stage=int(wizard_.stage);
            if(ImGui::Combo("Authoring stage",&stage,stages.data(),int(stages.size())))wizard_.stage=unsigned(stage);
            ImGui::TextWrapped("Progress notes record work to do or review. They do not certify semantic mappings or mark a game compatible.");
            switch(wizard_.stage) {
            case 0:
                ImGui::TextWrapped("Loaded cartridge hash: %s | system: %s | backend: %s | revision: %s",context_.romHash.c_str(),context_.console.c_str(),context_.backend.c_str(),context_.revision.c_str());
                ImGui::TextWrapped("Use F11 to select a different local game and the readiness dashboard to inspect its compatible profile.");break;
            case 1:
                ImGui::TextWrapped("Use controlled memory experiments, bind reviewed player/enemy/projectile structures and compare independent frame-matched references. Missing semantics may remain absent.");
                if(ImGui::Button("Open memory discovery"))navigation=0;
                ImGui::SameLine();if(ImGui::Button("Open object structures"))navigation=1;
                ImGui::SameLine();if(ImGui::Button("Open camera mappings"))navigation=2;break;
            case 2:
                ImGui::TextWrapped("Inspect copied sprites, groups, textures and geometry. Source slots and draw order remain source identities until independently associated with gameplay objects.");
                if(ImGui::Button("Open graphics associations"))navigation=4;break;
            case 3:
                ImGui::TextWrapped("Choose sprite, mesh or original presentation; configure camera, animation, offsets and per-instance assets. F10 provides environment, material and reconstruction editing.");
                if(ImGui::Button("Open assets and profile settings"))navigation=5;
                ImGui::SameLine();if(ImGui::Button("Open animation conditions"))navigation=3;break;
            case 4:
                ImGui::TextWrapped("Run a controlled scenario and inspect alignment, tracking, animation, camera and suppression. A preview success alone is not verification. Use F11 for regression evidence and rendering-mode readiness.");
                if(ImGui::Button("Preview current mappings"))preview_=true;
                ImGui::SameLine();if(ImGui::Button("Open recording and replay"))navigation=7;
                ImGui::Text("%u native replay outputs compared; %zu mapping candidates",verifiedOutputs_,candidates.size());break;
            case 5:
                ImGui::TextWrapped("Export validates the game and visual schemas and referenced assets. Activation is explicit; failed activation preserves the working profile. Save progress below to resume unfinished work.");
                if(ImGui::Button("Open export and activation controls"))navigation=5;break;
            }
            if(wizard_.stage==0||wizard_.stage==4)if(ImGui::Button("Open game library / scenario validation (F11)"))requestCompatibility=true;
            if(wizard_.stage==5&&ImGui::Button("Open package and revision controls"))navigation=9;
            text("Stage evidence / next steps",wizard_.notes[wizard_.stage],1024);
            ImGui::Checkbox("Stage unavailable / intentionally skipped",&wizard_.skipped[wizard_.stage]);
            if(wizard_.stage>0) {
                if(ImGui::Button("Previous stage"))--wizard_.stage;
                if(wizard_.stage<5)ImGui::SameLine();
            }
            if(wizard_.stage<5&&ImGui::Button("Next stage"))++wizard_.stage;
            text("Wizard project path inside profile root",wizardFile_,240);
            if(ImGui::Button("Save wizard progress"))saveWizard_=true;
            ImGui::SameLine();if(ImGui::Button("Resume wizard progress"))loadWizard_=true;
            ImGui::EndTabItem();
        }
        if(ImGui::BeginTabItem("Community and revisions",nullptr,requestedTab_==9?ImGuiTabItemFlags_SetSelected:0)) {
            text("Saved visual profile ID (blank uses authored ID)",exchangeVisual_,96);
            text("Profile / asset author",exchangeAuthor_,256);text("License identifier or conditions",exchangeLicense_,256);
            text("Original source and provenance",exchangeSource_,1024);text("Required attribution",exchangeAttribution_,1024);
            ImGui::Checkbox("I have redistribution permission for the profile and every included asset",&redistribution_);
            ImGui::Checkbox("Included assets are original replacements, not extracted commercial content",&originalAssets_);
            ImGui::TextWrapped("This form applies the stated license/provenance to all referenced replacement assets. Use the exchange CLI for individual asset licenses. ROMs, firmware, recordings and save states are excluded.");
            text("New package file inside profile root",exchangeFile_,240);
            if(ImGui::Button("Export saved profile package"))packageExport_=true;
            text("Package JSON to import",importPath_,1000);text("New isolated quarantine directory",quarantine_,240);
            if(ImGui::Button("Validate and import into quarantine"))packageImport_=true;
            ImGui::TextWrapped("Imported quality remains an external claim. The active catalog is preserved. Inspect the isolated root, then explicitly reopen the application with --profiles and select the matching game.");
            ImGui::Separator();
            if(ImGui::Button("Read revision head before editing"))revisionHead_=true;
            ImGui::SameLine();if(ImGui::Button("Save validated immutable revision"))revisionSave_=true;
            text("Revision ID to restore",revisionId_,96);
            if(ImGui::Button("Restore snapshot as a new revision"))revisionRestore_=true;
            ImGui::SameLine();if(ImGui::Button("Export this revision snapshot"))revisionExport_=true;
            text("Other revision to compare",otherRevision_,96);
            if(ImGui::Button("Compare revision mappings and metadata"))revisionCompare_=true;
            for(const auto& change:revisionChanges_)ImGui::BulletText("%s",change.c_str());
            ImGui::TextWrapped("Revision saves check the exact stored head for conflicts. Old revisions and the current presentation remain available. Restoring creates a new snapshot without silently activating or replacing mappings.");
            ImGui::TextWrapped("Private revisions require an author and valid data, without redistribution declarations. Community export requires separate rights review. Use the exchange CLI checkout action to restore a private snapshot into a new isolated profile root.");
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Memory discovery", nullptr, requestedTab_ == 0 ? ImGuiTabItemFlags_SetSelected : 0)) {
            const auto descriptors = core.memoryRegions();
            if (const auto *list = std::get_if<std::span<const MemoryRegion>>(&descriptors)) {
                if (ImGui::BeginCombo("Snapshot region", spec.region.c_str())) {
                    for (const auto &r : *list)
                        if (ImGui::Selectable(std::string(r.id).c_str(), r.id == spec.region)) {
                            spec.region = r.id;
                            spec.offset = 0;
                            spec.size = r.size;
                            spec.bank = r.selectedBank;
                        }
                    ImGui::EndCombo();
                }
            }
            u64("Window offset", spec.offset);
            u64("Window bytes", spec.size);
            uint("Alignment", spec.alignment, 1, 4096);
            encoding(spec.encoding);
            int predicate = int(query.predicate);
            if (ImGui::Combo("Filter", &predicate,
                             "Unknown / any\0Equal\0Not equal\0Changed\0Unchanged\0Increased\0Decreased\0Increased "
                             "by\0Decreased by\0Range\0Original baseline equal\0Original baseline different\0"))
                query.predicate = Predicate(predicate);
            text("Value", value_, 128);
            text("Upper bound", upper_, 128);
            ImGui::InputDouble("Tolerance", &query.tolerance);
            if (ImGui::Button("Initial scan")) {
                try {
                    query.value = parseValue(value_, spec.encoding);
                    query.upper = parseValue(upper_, spec.encoding);
                    begin_ = true;
                } catch (const std::exception &e) {
                    status = e.what();
                }
            }
            ImGui::SameLine();
            ImGui::BeginDisabled(search.running() || !search.count());
            if (ImGui::Button("Refine from current frame")) {
                try {
                    query.value = parseValue(value_, spec.encoding);
                    query.upper = parseValue(upper_, spec.encoding);
                    refine_ = true;
                } catch (const std::exception &e) {
                    status = e.what();
                }
            }
            ImGui::EndDisabled();
            ImGui::ProgressBar(float(search.progress()));
            ImGui::Text("%zu survivors | %.3f ms accumulated scan work | %s", search.count(), search.milliseconds(),
                        search.truncated() ? "TRUNCATED: narrow window" : "within candidate limit");
            int a = int(action);
            if (ImGui::BeginCombo("Action label", std::string(actionName(action)).c_str())) {
                for (int i = 0; i <= int(Action::custom); ++i)
                    if (ImGui::Selectable(std::string(actionName(Action(i))).c_str(), i == a))
                        action = Action(i);
                ImGui::EndCombo();
            }
            text("Trial note", label_);
            uint("Trial emulator frames", trialFrames_, 1, 600);
            ImGui::Checkbox("Refine with selected filter after trial", &trialRefine_);
            if (ImGui::Button("Run labeled controller trial")) {
                try {
                    query.value = parseValue(value_, spec.encoding);
                    query.upper = parseValue(upper_, spec.encoding);
                    trial_ = true;
                } catch (const std::exception &e) {
                    status = e.what();
                }
            }
            ImGui::Text("Trial frames remaining: %u", trialRemaining_);
            ImGui::TextWrapped(
                "Repeat left/right, release and settle, then stillness; jump/fall/land for Y; camera-only for camera; "
                "real damage/heal for health. Labels describe a trial and do not assert its outcome.");
            if (ImGui::Button("Capture observation"))
                capture_ = true;
            int m = int(meaning);
            if (ImGui::Combo("Hypothesis", &m, "Horizontal\0Vertical\0Depth\0Camera\0Health\0State / animation\0"))
                meaning = Meaning(m);
            if (ImGui::Button("Rank evidence"))
                rank_ = true;
            if (ImGui::TreeNode("Scoring weights")) {
                ImGui::SliderScalar("Direction weight", ImGuiDataType_Double, &weights_.direction, &zeroWeight,
                                    &tenWeight);
                ImGui::SliderScalar("Still weight", ImGuiDataType_Double, &weights_.still, &zeroWeight, &tenWeight);
                ImGui::SliderScalar("Reverse weight", ImGuiDataType_Double, &weights_.reverse, &zeroWeight, &tenWeight);
                ImGui::SliderScalar("Graphics weight", ImGuiDataType_Double, &weights_.graphics, &zeroWeight,
                                    &tenWeight);
                ImGui::TreePop();
            }
            ImGui::Text("%zu observation snapshots / %zu bytes / %llu evictions", experiment.observations().size(),
                        experiment.bytes(), static_cast<unsigned long long>(experiment.evictions()));
            ImGui::BeginChild("Candidates", {0, 150*uiScale}, true);
            ImGuiListClipper clipper;
            clipper.Begin(int(candidates.size()));
            while (clipper.Step())
                for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
                    const auto &c = candidates[i];
                    const auto row = c.region.id + " + " + std::to_string(c.offset) + " | " +
                                     std::string(reviewName(c.review)) + " | score " + std::to_string(c.score);
                    if (ImGui::Selectable(row.c_str(), candidate_ == unsigned(i)))
                        candidate_ = unsigned(i);
                }
            ImGui::EndChild();
            if (candidate_ < candidates.size()) {
                auto &c = candidates[candidate_];
                for (const auto &e : c.evidence)
                    ImGui::BulletText("%s", e.c_str());
                for (const auto &e : c.contradictions)
                    ImGui::TextWrapped("Contradiction: %s", e.c_str());
                text("Verification evidence", notes_);
                if (ImGui::Button("Mark user verified")) {
                    try {
                        review(c, Review::userVerified, notes_);
                    } catch (const std::exception &e) {
                        status = e.what();
                    }
                }
                ImGui::SameLine();
                if (ImGui::Button("Reject candidate")) {
                    try {
                        review(c, Review::rejected, notes_);
                    } catch (const std::exception &e) {
                        status = e.what();
                    }
                }
                if (ImGui::Button("Copy candidate to mapping editor")) {
                    fieldDraft_ = mapping(c);
                    cameraMapping_ = false;
                }
            }
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Objects and structures", nullptr,
                                requestedTab_ == 1 ? ImGuiTabItemFlags_SetSelected : 0)) {
            if (draft.objects.size() < 64 && ImGui::Button("Add object definition")) {
                checkpoint();
                ObjectRule o;
                o.name = "object-" + std::to_string(draft.objects.size() + 1);
                o.id = ObjectId(draft.objects.size() + 1);
                draft.objects.push_back(o);
                object_ = unsigned(draft.objects.size() - 1);
            }
            if (!draft.objects.empty()) {
                object_ = std::min(object_, unsigned(draft.objects.size() - 1));
                if (ImGui::BeginCombo("Object", draft.objects[object_].name.c_str())) {
                    for (unsigned i = 0; i < draft.objects.size(); ++i)
                        if (ImGui::Selectable(draft.objects[i].name.c_str(), i == object_))
                            object_ = i;
                    ImGui::EndCombo();
                }
                auto &o = draft.objects[object_];
                text("Object name", o.name, 64);
                int type = int(o.type);
                if (ImGui::Combo("Class", &type,
                                 "Player\0Enemy\0Collectible\0Platform\0Other\0Projectile\0Health "
                                 "pickup\0Gate\0Checkpoint\0Switch\0"))
                    o.type = ObjectType(type);
                int actor = int(o.actor);
                if (ImGui::Combo("Actor class", &actor, "Player\0Patrol\0Ranged\0Flying\0"))
                    o.actor = ActorKind(actor);
                u64("First stable ID", o.id);
                bool source = o.graphicsSource.has_value();
                if (ImGui::Checkbox("Verified source geometry association", &source))
                    o.graphicsSource = source ? std::optional(o.id) : std::nullopt;
                if (o.graphicsSource)
                    u64("First source draw ID", *o.graphicsSource);
                uint("Array count", o.count, 1, 256);
                uint("Array stride", o.stride, 0, 65536);
                text("Object evidence", o.evidence);
                bool v = o.review == Review::userVerified;
                if (ImGui::Checkbox("I verified this object definition", &v))
                    o.review = v ? Review::userVerified : Review::candidate;
                text("Field role", selectedField_, 64);
                ImGui::TextWrapped("Roles: id, x/y/z, yaw/pitch/roll, sx/sy/sz, vx/vy/vz, health, maxHealth, active, "
                                   "action, grounded, sprite, collectibles, type, count. Count is a non-indexed scalar bounded by Array count. Type requires an explicit conversion to the object-type enum.");
                cameraMapping_ = false;
                if (ImGui::Button("Load selected object field")) {
                    if (o.fields.contains(selectedField_))
                        fieldDraft_ = o.fields.at(selectedField_);
                }
                mappingEditor(fieldDraft_);
                const auto existing=o.fields.find(selectedField_);
                const bool protectedMapping=existing!=o.fields.end()&&(existing->second.review==Review::userVerified||existing->second.review==Review::automaticallyValidated);
                if(protectedMapping)ImGui::Checkbox("Explicitly reconsider this verified mapping",&reconsiderVerified_);
                ImGui::BeginDisabled(protectedMapping&&!reconsiderVerified_);
                if (ImGui::Button("Apply mapping to object")) {
                    checkpoint();
                    o.fields[selectedField_] = fieldDraft_;
                    reconsiderVerified_=false;
                }
                ImGui::EndDisabled();
                ImGui::SameLine();
                ImGui::BeginDisabled(protectedMapping&&!reconsiderVerified_);
                if (ImGui::Button("Remove field")) {
                    checkpoint();
                    o.fields.erase(selectedField_);
                    reconsiderVerified_=false;
                }
                ImGui::EndDisabled();
                if (ImGui::TreeNode("Visibility / activity conditions")) {
                    conditions(o.conditions, o);
                    ImGui::TreePop();
                }
                if (ImGui::Button("Suggest repeated strides") && snapshot_) {
                    try {
                        const auto proposals = discoverStrides(*snapshot_, spec.region, search.offsets());
                        status = "Stride proposals (unverified): ";
                        for (const auto &p : proposals)
                            status += std::to_string(p.layout.stride) + "x" + std::to_string(p.layout.count) + " ";
                    } catch (const std::exception &e) {
                        status = e.what();
                    }
                }
                const bool protectedObject=o.review==Review::userVerified||o.review==Review::automaticallyValidated;
                if(protectedObject)ImGui::Checkbox("Explicitly reconsider deleting this verified object",&reconsiderVerified_);
                ImGui::BeginDisabled(protectedObject&&!reconsiderVerified_);
                if (ImGui::Button("Delete object")) {
                    checkpoint();
                    draft.objects.erase(draft.objects.begin() + object_);
                    reconsiderVerified_=false;
                }
                ImGui::EndDisabled();
            }
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Camera", nullptr, requestedTab_ == 2 ? ImGuiTabItemFlags_SetSelected : 0)) {
            int projection = int(draft.camera.projection);
            if (ImGui::Combo("Projection", &projection, "Perspective\0Orthographic\0"))
                draft.camera.projection = Projection(projection);
            ImGui::Checkbox("Use verified source 3D camera", &draft.camera.existing);
            text("Camera role", cameraField_, 64);
            ImGui::TextWrapped("eyeX/Y/Z, targetX/Y/Z, upX/Y/Z, fov, orthoHeight, near, far. Use camera-only and "
                               "player-still trials to separate scrolling from movement.");
            if (ImGui::Button("Load camera field") && draft.camera.fields.contains(cameraField_))
                fieldDraft_ = draft.camera.fields.at(cameraField_);
            if (candidate_ < candidates.size() && ImGui::Button("Use selected memory candidate"))
                fieldDraft_ = mapping(candidates[candidate_]);
            mappingEditor(fieldDraft_);
            const auto existingCamera=draft.camera.fields.find(cameraField_);
            const bool protectedCamera=existingCamera!=draft.camera.fields.end()&&
                (existingCamera->second.review==Review::userVerified||existingCamera->second.review==Review::automaticallyValidated);
            if(protectedCamera)ImGui::Checkbox("Explicitly reconsider this verified camera mapping",&reconsiderVerified_);
            ImGui::BeginDisabled(protectedCamera&&!reconsiderVerified_);
            if (ImGui::Button("Apply camera mapping")) {
                checkpoint();
                draft.camera.fields[cameraField_] = fieldDraft_;
                reconsiderVerified_=false;
            }
            if (ImGui::Button("Remove camera mapping")) {
                checkpoint();
                draft.camera.fields.erase(cameraField_);
                reconsiderVerified_=false;
            }
            ImGui::EndDisabled();
            ImGui::Separator();
            ImGui::TextUnformatted("Scene and presentation event selectors");
            text("Global role (scene / event / eventObject)",globalRole_,64);
            ImGui::TextWrapped("Scene is a numeric namespace under this profile's scene ID. Event 0 means none; 1..10 select the documented event enum + 1 on value changes. Event object must match a current mapped object. These selectors only drive presentation.");
            if(ImGui::Button("Load global selector")&&draft.globals.contains(globalRole_))fieldDraft_=draft.globals.at(globalRole_);
            const auto existingGlobal=draft.globals.find(globalRole_);
            const bool protectedGlobal=existingGlobal!=draft.globals.end()&&(existingGlobal->second.review==Review::userVerified||existingGlobal->second.review==Review::automaticallyValidated);
            if(protectedGlobal)ImGui::Checkbox("Explicitly reconsider this verified global selector",&reconsiderVerified_);
            ImGui::BeginDisabled(protectedGlobal&&!reconsiderVerified_);
            if(ImGui::Button("Apply non-indexed global selector")) {
                if(globalRole_=="scene"||globalRole_=="event"||globalRole_=="eventObject") {
                    checkpoint();auto m=fieldDraft_;m.indexed=false;draft.globals[globalRole_]=m;reconsiderVerified_=false;
                }else status="Global role must be scene, event or eventObject";
            }
            if(ImGui::Button("Remove global selector")){checkpoint();draft.globals.erase(globalRole_);reconsiderVerified_=false;}
            ImGui::EndDisabled();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Animation", nullptr, requestedTab_ == 3 ? ImGuiTabItemFlags_SetSelected : 0)) {
            if (!draft.objects.empty()) {
                auto &o = draft.objects[std::min(object_, unsigned(draft.objects.size() - 1))];
                ImGui::Text("Object %s", o.name.c_str());
                text("Fallback clip", o.fallbackAnimation, 64);
                if (o.animations.size() < 32 && ImGui::Button("Add animation rule")) {
                    checkpoint();
                    o.animations.emplace_back();
                }
                for (unsigned i = 0; i < o.animations.size(); ++i) {
                    ImGui::PushID(int(i));
                    auto &a = o.animations[i];
                    if (ImGui::TreeNode("Composite rule")) {
                        text("Clip", a.clip, 64);
                        ImGui::SliderFloat("Playback rate", &a.rate, .01F, 8);
                        int dirs = a.directions == 1 ? 0 : a.directions == 4 ? 1 : a.directions == 8 ? 2 : 3;
                        if (ImGui::Combo("Direction count", &dirs,
                                         "1\0"
                                         "4\0"
                                         "8\0"
                                         "16\0")) {
                            constexpr unsigned values[]{1, 4, 8, 16};
                            a.directions = values[dirs];
                        }
                        ImGui::Checkbox("Loop", &a.loop);
                        ImGui::Checkbox("One shot (clamp last frame)", &a.oneShot);
                        int actorAction = int(a.action);
                        if (ImGui::Combo("Actor action", &actorAction,
                                         "Idle\0Walk\0Run\0Jump\0Fall\0Land\0Attack\0Hurt\0Death\0"))
                            a.action = ActorAction(actorAction);
                        conditions(a.when, o);
                        ImGui::TreePop();
                    }
                    ImGui::PopID();
                }
                if (!o.animations.empty() && ImGui::Button("Remove last animation")) {
                    checkpoint();
                    o.animations.pop_back();
                }
            }
            if (ImGui::BeginCombo("Animation graphics reference", animationReference_.c_str())) {
                for (const auto &g : graphics_)
                    if (ImGui::Selectable(g.identity.c_str(), animationReference_ == g.identity))
                        animationReference_ = g.identity;
                ImGui::EndCombo();
            }
            if (snapshot_ && candidate_ < candidates.size() && ImGui::Button("Add observed state transition")) {
                try {
                    const auto &c = candidates[candidate_];
                    const auto value =
                        interpret(snapshot_->view(c.region.id, c.offset, c.encoding.width, c.region.bank), c.encoding);
                    if (value) {
                        if (transitions_.size() >= 4096)
                            throw std::runtime_error("Animation timeline limit reached");
                        const auto reference =
                            std::ranges::find(graphics_, animationReference_, &GraphicsReference::identity);
                        transitions_.push_back(
                            {snapshot_->frame, valueText(*value),
                             reference == graphics_.end()
                                 ? "unavailable"
                                 : reference->source + "/" + std::to_string(reference->appearanceSignature),
                             std::string(actionName(action))});
                        animation_ = analyzeAnimation(transitions_);
                    }
                } catch (const std::exception &e) {
                    status = e.what();
                }
            }
            ImGui::Text("%zu transitions | repeated period %u | one-shot hypothesis %s", animation_.transitions.size(),
                        animation_.period.value_or(0), animation_.oneShot ? "yes" : "no");
            for (const auto &t : animation_.transitions)
                ImGui::BulletText("Frame %llu: %s / %s", static_cast<unsigned long long>(t.frame), t.state.c_str(),
                                  t.graphics.c_str());
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Graphics and preview", nullptr,
                                requestedTab_ == 4 ? ImGuiTabItemFlags_SetSelected : 0)) {
            ImGui::Checkbox("3D world coordinates", &draft.volume);
            ImGui::Checkbox("Retain verified source geometry", &draft.existingGeometry);
            ImGui::Checkbox("Mappings already use raw screen pixels", &rawScreenMappings_);
            ImGui::DragFloat("Source anchor X pixels", &anchorX_, .25F, -256, 256);
            ImGui::DragFloat("Source anchor Y pixels", &anchorY_, .25F, -256, 256);
            if (ImGui::Button("Preview reviewed mappings / associations"))
                preview_ = true;
            ImGui::TextWrapped("Raw sprite origins are screen pixels. World mappings require authored camera "
                               "compensation. Proximity is evidence, not persistent identity.");
            for (const auto &a : associations_) {
                ImGui::Text("Track %llu | error %.3f | %s", static_cast<unsigned long long>(a.track), a.error,
                            a.ambiguous ? "AMBIGUOUS" : "candidate association");
                for (const auto &g : a.graphics)
                    ImGui::BulletText("%s", g.c_str());
            }
            const auto origin = ImGui::GetCursorScreenPos();
            const float width = std::min(600.F, ImGui::GetContentRegionAvail().x),
                        height = width * previewHeight_ / previewWidth_;
            ImGui::InvisibleButton("Alignment canvas", {width, height});
            auto *draw = ImGui::GetWindowDrawList();
            draw->AddRectFilled(origin, {origin.x + width, origin.y + height}, IM_COL32(10, 15, 25, 255));
            for (const auto &g : graphics_)
                if (g.space == CoordinateSpace::screen)
                    draw->AddCircle({origin.x + g.position.x / previewWidth_ * width,
                                     origin.y + g.position.y / previewHeight_ * height},
                                    3, IM_COL32(80, 180, 255, 255));
            for (const auto &o : previewObjects_)
                if (o.space == CoordinateSpace::screen) {
                    const ImVec2 p{origin.x + o.position.x / previewWidth_ * width,
                                   origin.y + o.position.y / previewHeight_ * height};
                    draw->AddCircle(p, 6, IM_COL32(255, 190, 50, 255));
                }
            ImGui::TextUnformatted(
                "Blue: raw sprite origins. Gold: mapped/projected object positions minus authored anchor.");
            ImGui::BeginChild("Graphics references", {0, 200*uiScale}, true);
            for (const auto &g : graphics_) {
                bool selected = std::ranges::find(groupIds_, g.identity) != groupIds_.end();
                if (ImGui::Checkbox(g.identity.c_str(), &selected)) {
                    if (selected && groupIds_.size() < 64)
                        groupIds_.push_back(g.identity);
                    else
                        std::erase(groupIds_, g.identity);
                }
                ImGui::SameLine();
                ImGui::Text("%.2f %.2f %.2f | shape %llu", g.position.x, g.position.y, g.position.z,
                            static_cast<unsigned long long>(g.shapeSignature));
            }
            ImGui::EndChild();
            text("Composite sprite name", groupName_, 128);
            if (ImGui::Button("Group selected hardware sprites")) {
                try {
                    if (graphics_.size() >= 4096)
                        throw std::runtime_error("Graphics reference limit reached");
                    auto group = groupSprites(graphics_, groupIds_, 64, groupName_);
                    graphics_.insert(graphics_.end(), group.begin(), group.end());
                    groupIds_.clear();
                } catch (const std::exception &e) {
                    status = e.what();
                }
            }
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Profile authoring", nullptr, requestedTab_ == 5 ? ImGuiTabItemFlags_SetSelected : 0)) {
            text("Scene", draft.scene, 64);
            text("Save-as profile ID", id_, 56);
            text("Profile name", name_, 140);
            int asset = int(replacement_);
            if (ImGui::Combo("Replacement asset", &asset,
                             "Packaged directional robots\0Primitive mesh\0Original source\0"))
                replacement_ = unsigned(asset);
            ImGui::TextWrapped("After activation the existing visual inspector supports per-instance assets, actor "
                               "clips, materials, scale and offsets, with save-copy and reload.");
            if (assets_.size() < 256 && ImGui::Button("Add per-instance asset assignment"))
                assets_.emplace_back();
            for (unsigned i = 0; i < assets_.size(); ++i) {
                ImGui::PushID(int(i));
                auto &a = assets_[i];
                if (ImGui::TreeNode("Replacement asset assignment")) {
                    u64("Object ID", a.object);
                    int kind = a.kind == "sprite" ? 0 : a.kind == "mesh" ? 1 : 2;
                    if (ImGui::Combo("Asset kind", &kind, "Sprite atlas\0Mesh\0Original\0"))
                        a.kind = kind == 0 ? "sprite" : kind == 1 ? "mesh" : "original";
                    text("File inside profile root", a.file, 240);
                    text("Atlas actor", a.actor, 64);
                    ImGui::DragFloat("Asset scale", &a.scale, .01F, .01F, 1000);
                    ImGui::DragFloat3("Asset offset", &a.offset.x, .05F, -1000, 1000);
                    ImGui::DragFloat3("Asset rotation (radians)",&a.rotation.x,.01F,-6.283185F,6.283185F);
                    ImGui::TreePop();
                }
                ImGui::PopID();
            }
            if (!assets_.empty() && ImGui::Button("Remove last asset assignment"))
                assets_.pop_back();
            ImGui::TextWrapped("Blank sprite file uses packaged robots; blank mesh file uses a box. File assets use "
                               "the existing confined atlas (.json + .rgba), mesh JSON, or glTF reader.");
            ImGui::Checkbox("Complete reviewed mapping (enables replacement)", &draft.complete);
            if (ImGui::Button("Checkpoint draft"))
                checkpoint();
            ImGui::SameLine();
            if (ImGui::Button("Undo") && !undo_.empty()) {
                redo_.push_back(draft);
                draft = undo_.back();
                undo_.pop_back();
            }
            ImGui::SameLine();
            if (ImGui::Button("Redo") && !redo_.empty()) {
                undo_.push_back(draft);
                draft = redo_.back();
                redo_.pop_back();
            }
            if (ImGui::Button("Revert to saved draft")) {
                checkpoint();
                draft = parseProgram(savedDraft_);
            }
            if (ImGui::Button("Export validated profile bundle"))
                save_ = true;
            ImGui::SameLine();
            if (ImGui::Button("Export, reload and activate"))
                activate_ = true;
            text("Local relative JSON path", local_);
            if (ImGui::Button("Save decoder draft"))
                saveDraft_ = true;
            text("Import JSON file path", importPath_, 1000);
            if (ImGui::Button("Load decoder draft"))
                loadDraft_ = true;
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Interchange", nullptr, requestedTab_ == 6 ? ImGuiTabItemFlags_SetSelected : 0)) {
            text("Import file", importPath_, 1000);
            text("Export relative JSON path", local_);
            if (ImGui::Button("Import matching renderer discoveries"))
                importCandidates_ = true;
            ImGui::SameLine();
            if (ImGui::Button("Export renderer discoveries"))
                exportCandidates_ = true;
            ImGui::Separator();
            ImGui::TextWrapped(
                "RAM Discovery Studio 1.0 / 1.1 / 1.2. Explicit domain mapping is mandatory. External verified claims "
                "become inferred; structured unsupported bindings remain in the lossless source document.");
            text("Studio domain", domain_.external, 128);
            text("Adapter region", domain_.region, 64);
            text("Studio bank string", domain_.externalBank, 64);
            u64("External domain base", domain_.externalBase);
            u64("Region offset", domain_.regionOffset);
            u64("Mapped size", domain_.size);
            bool bank = domain_.bank.has_value();
            if (ImGui::Checkbox("Adapter bank qualifier", &bank))
                domain_.bank = bank ? std::optional(0U) : std::nullopt;
            if (domain_.bank)
                uint("Adapter bank", *domain_.bank, 0, 65535);
            if (ImGui::Button("Import Studio document"))
                importStudio_ = true;
            if (ImGui::Button("Round-trip retained Studio document"))
                exportStudio_ = true;
            for (const auto &issue : studio_.issues)
                ImGui::BulletText("%s", issue.c_str());
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Recording and replay", nullptr,
                                requestedTab_ == 7 ? ImGuiTabItemFlags_SetSelected : 0)) {
            ImGui::TextWrapped(
                "Cold-load recording restarts this cartridge explicitly. Reference exports include input, typed "
                "metadata and output digests; memory bytes are opt-in. Soft reset determinism is not assumed.");
            if (ImGui::Button("Record from cold load"))
                record_ = true;
            ImGui::SameLine();
            if (ImGui::Button("Stop recording"))
                recordingActive_ = false;
            ImGui::Text("%zu frames | %s | replay sample %zu", recording_.frames.size(),
                        recordingActive_ ? "RECORDING" : "stopped", replayIndex_);
            if (!recording_.frames.empty()) {
                recordingFrame_ = std::clamp(recordingFrame_, 0, int(recording_.frames.size() - 1));
                ImGui::SliderInt("Observation sample", &recordingFrame_, 0, int(recording_.frames.size() - 1));
                const auto &item = recording_.frames[recordingFrame_];
                ImGui::Text("Frame %llu | %s | left %d right %d primary %d | %zu memory regions | %zu graphics refs",
                            static_cast<unsigned long long>(item.snapshot->frame),
                            std::string(actionName(item.action)).c_str(), item.input.left, item.input.right,
                            item.input.primary, item.snapshot->regions.size(), item.graphics.size());
                ImGui::TextWrapped("%s", item.label.c_str());
                if (candidate_ < candidates.size()) {
                    std::vector<float> values;
                    const auto &c = candidates[candidate_];
                    for (const auto &sample : recording_.frames) {
                        try {
                            const auto value =
                                interpret(sample.snapshot->view(c.region.id, c.offset, c.encoding.width, c.region.bank),
                                          c.encoding);
                            if (value)
                                if (const auto n = number(*value))
                                    values.push_back(float(*n));
                        } catch (const std::exception &) {
                        }
                    }
                    if (!values.empty())
                        ImGui::PlotLines("Selected candidate history", values.data(), int(values.size()), 0, nullptr,
                                         FLT_MAX, FLT_MAX, {0, 90});
                    else
                        ImGui::TextDisabled(
                            "No copied memory for this candidate (reference-only export or different window)");
                }
            }
            text("Recording relative JSON path", local_);
            ImGui::Checkbox("Include copied RAM bytes in export", &includeBytes_);
            if (ImGui::Button("Export recording"))
                saveRecording_ = true;
            text("Recording import path", importPath_, 1000);
            if (ImGui::Button("Load recording"))
                loadRecording_ = true;
            if (ImGui::Button("Replay cold load and compare outputs"))
                replay_ = true;
            ImGui::EndTabItem();
        }
        requestedTab_=navigation;
        ImGui::EndTabBar();
    }
    ImGui::End();
}
} // namespace mrr
