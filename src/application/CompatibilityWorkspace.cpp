// SPDX-License-Identifier: MIT
#include "CompatibilityWorkspace.hpp"
#include "AuthoringUiScale.hpp"
#include "SpriteAssets.hpp"
#include <ModernRetro3dRenderer/RemasterProject.hpp>
#include <imgui.h>
#include <algorithm>
#include <cstdio>
#include <tuple>

namespace mrr {
using namespace compatibility;
namespace {
void text(const char *label, std::string &value) {
    std::array<char, 4096> buffer{};
    std::snprintf(buffer.data(), buffer.size(), "%s", value.c_str());
    if (ImGui::InputText(label, buffer.data(), buffer.size()))
        value = buffer.data();
}
void metricText(const Metric &metric) {
    if (metric.value)
        ImGui::Text("%s: %.5g %s", metric.name.c_str(), *metric.value, metric.unit.c_str());
    else
        ImGui::TextDisabled("%s: unavailable (%s)", metric.name.c_str(), metric.unavailable.c_str());
}
constexpr std::array stageNames{"Original emulation", "Graphics extraction",   "Semantic objects",
                                "Usable scene",       "Replacement rendering", "Verified remaster"};
} // namespace
CompatibilityWorkspace::CompatibilityWorkspace(IRenderer &renderer, std::filesystem::path root,
                                               const SpriteAtlas *atlas, TextureId texture)
    : renderer_(renderer), root_(std::move(root)), atlas_(atlas), atlasTexture_(texture) {
    manifestPath_ = (root_.parent_path() / "compatibility/scenarios/nes-ntsc-vulkan.json").string();
    contentRoot_ = (demoAtlasPath().parent_path().parent_path() / "homebrew").string();
    reloadDatabase_ = true;
    try {
        const auto file=std::filesystem::path(libraryOutput_)/"catalog.private.json";
        if(std::filesystem::is_regular_file(file)) {
            library_=LibraryCatalog::parse(analysis::readLocalJson(file,16*1024*1024,2000000));
            libraryPath_=library_.root.string();
            if(std::filesystem::is_directory(library_.root/"BIOS"))firmwarePath_=(library_.root/"BIOS").string();
            if(std::filesystem::is_regular_file(std::filesystem::path(libraryOutput_)/"database.json")) {
                database_=Database::parse(analysis::readLocalJson(std::filesystem::path(libraryOutput_)/"database.json"));
                reloadDatabase_=false;
            }
        }
    } catch(const std::exception &error) {message_=error.what();}
}
CompatibilityWorkspace::~CompatibilityWorkspace() {
    coverageStop_=true;
    if(coverageJob_.valid())coverageJob_.wait();
    libraryStop_=true;
    if(libraryJob_.valid())libraryJob_.wait();
    stop();
    clearImages();
}
void CompatibilityWorkspace::stop() {
    if (runner_.running())
        runner_.cancel();
    host_.reset();
}
void CompatibilityWorkspace::clearImages() {
    for (auto &texture : images_)
        if (texture) {
            renderer_.releaseSpriteTexture(texture);
            texture = 0;
        }
}
const Report *CompatibilityWorkspace::report() const {
    if (selectedRun_ >= 0 && std::size_t(selectedRun_) < history_.size())
        return &history_[selectedRun_];
    if (manifest_)
        return &runner_.report();
    return nullptr;
}
void CompatibilityWorkspace::refreshImages() {
    clearImages();
    const auto &frame = runner_.checkpointFrame();
    if (!frame)
        return;
    std::array<std::optional<RgbaImage>, 3> pictures{frame->original, frame->reconstructed, {}};
    if (frame->original && frame->reconstructed) {
        auto compared = compareImages(*frame->original, *frame->reconstructed);
        if (compared.meanAbsolute)
            pictures[2] = imageMode_ == 1   ? std::move(compared.overlay)
                          : imageMode_ == 2 ? std::move(compared.sideBySide)
                                            : std::move(compared.difference);
    }
    for (unsigned i = 0; i < pictures.size(); ++i)
        if (pictures[i]) {
            images_[i] = renderer_.uploadSpriteTexture(*pictures[i]);
            dimensions_[i] = {float(pictures[i]->width), float(pictures[i]->height)};
        }
}
void CompatibilityWorkspace::update(const std::function<void()> &releaseConsole) {
    presented_ = false;
    try {
        if(std::exchange(createGameSet_,false)){
            if(!groupConfirmed_)throw std::runtime_error("Confirm that the exact selected revisions form one game");
            media::GameSet set;set.id=gameSetId_;set.label=gameSetLabel_;
            for(const auto& hash:selectedHashes_){
                const auto it=std::ranges::find(library_.entries,hash,&LibraryEntry::sha256);
                if(it==library_.entries.end()||it->system!="ps1"||it->backend!="ares"||it->format!="cue"||!it->available||it->member)
                    throw std::runtime_error("Select only available PlayStation CUE descriptors, in disc order");
                set.discs.push_back({it->title,it->sha256,"cue",it->path});
            }
            media::validate(set);gameSet_=std::move(set);
            message_="Ordered game-set draft created. Review order and region before saving; configuration is not compatibility certification.";
        }
        if(std::exchange(readGameSet_,false)){
            gameSet_=media::parse(project::readFile(std::filesystem::u8path(gameSetFile_),64*1024));
            gameSetId_=gameSet_->id;gameSetLabel_=gameSet_->label;
            message_="Loaded private game-set metadata. Media is revalidated at normal loading and insertion.";
        }
        if(std::exchange(saveGameSet_,false)){
            if(!gameSet_||mediaRoot_.empty())throw std::runtime_error("Private media directory or game set unavailable");
            media::validate(*gameSet_);
            std::filesystem::create_directories(mediaRoot_);
            const auto filename=gameSet_->id+".json";
            if(std::filesystem::exists(mediaRoot_/filename))throw std::runtime_error("Existing game-set file retained. Choose a new identifier to save a revision.");
            project::atomicJson(mediaRoot_,filename,nlohmann::json::parse(media::serialize(*gameSet_,true)));
            gameSetFile_=(mediaRoot_/filename).string();message_="Private ordered game set saved; local paths must not be packaged.";
        }
        if(std::exchange(launchGameSet_,false)){
            if(!gameSet_)throw std::runtime_error("Configure a game set before launching");
            media::verifyDisc(*gameSet_,gameSet_->current);
            AuthoringLaunch launch{gameSet_->discs[gameSet_->current].path,firmwarePath_,"ares","ps1"};
            launch.peripherals.ps1GameSet=*gameSet_;launch.sha256=gameSet_->discs[gameSet_->current].sha256;authoringLaunch_=std::move(launch);
        }
        if(coverageJob_.valid()&&coverageJob_.wait_for(std::chrono::seconds(0))==std::future_status::ready) {
            coverage_=coverageJob_.get();coverageRow_=0;
            message_=coverageStop_?"Profile inventory cancelled; completed rows are partial evidence":"Profile inventory completed from a read-only snapshot; refresh after edits";
        }
        if(std::exchange(refreshCoverage_,false)) {
            if(coverageJob_.valid())throw std::runtime_error("A profile inventory is already running");
            coverageStop_=false;coverageDone_=0;coveragePlanned_=unsigned(database_.games().size());
            std::vector<Game> catalog=database_.games();
            if(coverageLibrary_) {
                std::set<std::string> identities;
                for(const auto& game:catalog)identities.insert(game.system+"/"+game.backend.id+"/"+game.sha256);
                for(const auto& entry:library_.entries) {
                    if(entry.member||!entry.executable||!entry.duplicateOf.empty()||entry.sha256.empty()||entry.backend.empty())continue;
                    if(!identities.insert(entry.system+"/"+entry.backend+"/"+entry.sha256).second)continue;
                    if(catalog.size()>=16384)throw std::runtime_error("Readiness catalog limit exceeded");
                    Game game;game.id="library-"+entry.sha256.substr(0,40);game.title=entry.title;game.sha256=entry.sha256;
                    game.system=entry.system;game.region=entry.region;game.revision=entry.revision;game.backend.id=entry.backend;
                    game.license="User-supplied local content; not redistributed";catalog.push_back(std::move(game));
                }
            }
            std::ranges::sort(catalog,{},[](const auto& game){return std::tuple{game.system,game.title,game.sha256,game.id};});
            coverageCatalogRecords_=unsigned(catalog.size());coveragePage_=std::clamp(coveragePage_,0,int((catalog.size()?catalog.size()-1:0)/128));
            const auto start=std::size_t(coveragePage_)*128;
            std::vector<Game> page(catalog.begin()+std::ptrdiff_t(start),catalog.begin()+std::ptrdiff_t(std::min(start+128,catalog.size())));
            // Only bounded verification summaries cross this worker boundary.
            // No adapter, renderer, recording bytes or console state is captured.
            std::vector<Report> evidence;
            for(std::size_t n=history_.size()>32?history_.size()-32:0;n<history_.size();++n) {
                const auto& from=history_[n];Report r;r.system=from.system;r.sha256=from.sha256;r.backend=from.backend;
                r.outcome=from.outcome;r.executed=from.executed;r.planned=from.planned;r.scenario=from.scenario;
                r.gameProfile=from.gameProfile;r.visualProfile=from.visualProfile;r.gameRevision=from.gameRevision;
                r.visualRevision=from.visualRevision;r.stages=from.stages;evidence.push_back(std::move(r));
            }
            coverageJob_=std::async(std::launch::async,[this,catalog=std::move(page),root=root_,evidence=std::move(evidence)] {
                ProfileManager manager(root);
                return authoring::inventory(catalog,manager,evidence,4096,[this]{return coverageStop_.load();},
                    [this](unsigned done,unsigned planned){coverageDone_=done;coveragePlanned_=planned;});
            });
            message_="Inventorying profile coverage from copied catalog/report metadata";
        }
        if(libraryJob_.valid()&&libraryJob_.wait_for(std::chrono::seconds(0))==std::future_status::ready) {
            const auto result=libraryJob_.get();
            message_="Local library job finished with status "+std::to_string(result);
            const auto file=std::filesystem::path(libraryOutput_)/"catalog.private.json";
            if(std::filesystem::is_regular_file(file))library_=LibraryCatalog::parse(analysis::readLocalJson(file,16*1024*1024,2000000));
            if(std::filesystem::is_regular_file(std::filesystem::path(libraryOutput_)/"database.json"))database_=Database::parse(analysis::readLocalJson(std::filesystem::path(libraryOutput_)/"database.json"));
        }
        const bool scanRequested=std::exchange(scanLibrary_,false),runRequested=std::exchange(runLibrary_,false);
        if(scanRequested)++scanRequests_;
        if(scanRequested||runRequested) {
            if(libraryJob_.valid())throw std::runtime_error("A local library job is already active");
            std::vector<std::string> args={"--profiles",std::filesystem::absolute(root_).string(),"--output",libraryOutput_};
            if(scanRequested){args.insert(args.end(),{"--library",libraryPath_,"--scan-only"});}
            else {
                if(selectedHashes_.empty())throw std::runtime_error("Select at least one game");
                std::string hashes;for(const auto &h:selectedHashes_){if(!hashes.empty())hashes+=',';hashes+=h;}
                args.insert(args.end(),{"--catalog",(std::filesystem::path(libraryOutput_)/"catalog.private.json").string(),"--run","--hashes",hashes,
                    "--max-games-per-system",std::to_string(libraryMaximum_),"--timeout",std::to_string(libraryTimeout_)});
                if(resumeLibrary_)args.emplace_back("--resume");
                if(analyzeLibraryProfiles_)args.insert(args.end(),{"--profile-analysis","--profile-output",generatedProfiles_,
                    "--analysis-frames",std::to_string(analysisFrames_),"--analysis-memory-bytes",std::to_string(analysisBytes_)});
                args.insert(args.end(),{"--process-memory-mib",std::to_string(processMemoryMiB_)});
                if(!firmwarePath_.empty())args.insert(args.end(),{"--firmware-root",firmwarePath_});
            }
            libraryStop_=false;
            libraryJob_=std::async(std::launch::async,[this,args=std::move(args)]{
                std::vector<std::string_view> views;for(const auto &arg:args)views.push_back(arg);
                return runLibraryCommand(views,[this]{return libraryStop_.load();});
            });
            message_=scanRequested?"Scanning local content; originals remain read-only":"Running a bounded local batch in isolated emulator processes";
        }
        if (std::exchange(reloadDatabase_, false))
            database_ = Database::parse(analysis::readLocalJson(root_.parent_path() / "compatibility/database.json"));
        if (std::exchange(cancel_, false)) {
            runner_.cancel();
            message_ = "Run cancelled; incomplete checkpoints are not passes";
        }
        if (std::exchange(start_, false)) {
            auto next = Manifest::parse(analysis::readLocalJson(manifestPath_));
            stop();
            releaseConsole();
            clearImages();
            manifest_ = std::move(next);
            manifest_->captureImages = true;
            selectedRun_ = -1;
            shownCheckpoint_ = 0;
            finished_ = false;
            host_ = std::make_unique<NativeScenarioHost>(
                NativeHostOptions{root_, contentRoot_, &renderer_, atlas_, atlasTexture_,
                                  std::filesystem::absolute(manifestPath_).parent_path(), [this] {
                                      presented_ = true;
                                      draw();
                                  },firmwarePath_});
            runner_.start(*manifest_, *host_, {content_, {}});
            message_ = "Running the declared cold-load input timeline";
        }
        if (runner_.running())
            runner_.advance(1);
        // A scene-only checkpoint capture omits UI pixels. Restore the overlay
        // with the normal console render after evaluating/publishing its images.
        if (runner_.latest() && (runner_.latest()->original || runner_.latest()->reconstructed))
            presented_ = false;
        if (manifest_ && selectedRun_ < 0 && runner_.report().checkpoints.size() != shownCheckpoint_) {
            shownCheckpoint_ = unsigned(runner_.report().checkpoints.size());
            refreshImages();
        }
        if (manifest_ && !runner_.running() && !finished_) {
            finished_ = true;
            history_.push_back(runner_.report());
            if (history_.size() > 128)
                history_.erase(history_.begin());
            updateCompatibility(database_, runner_.report());
            message_ = std::string("Run ") + std::string(name(runner_.report().outcome)) +
                       "; export a report to persist its evidence";
        }
        if (std::exchange(importRequested_, false)) {
            auto imported = Report::parse(analysis::readLocalJson(import_));
            history_.push_back(std::move(imported));
            if (history_.size() > 128)
                history_.erase(history_.begin());
            selectedRun_ = int(history_.size() - 1);
            message_ = "Imported a bounded report; captured pixels and RAM were not loaded";
        }
        if (std::exchange(export_, false)) {
            std::filesystem::create_directories(output_);
            ExportPolicy policy{memory_ || captures_, captures_, memory_, confirmed_, false};
            exportRun(output_, runner_.report(), runner_.recording(),
                      runner_.checkpointFrame() ? &*runner_.checkpointFrame() : nullptr, policy);
            analysis::writeLocalJson(output_, "database.json", database_.serialize());
            message_ = "Exported " + (std::filesystem::path(output_) / runner_.report().id).string();
            confirmed_ = false;
        }
        if (std::exchange(saveFix_, false)) {
            std::filesystem::create_directories(output_);
            if (!manifest_)
                throw std::runtime_error("Load a scenario before authoring a correction");
            ProfileManager manager(root_);
            const auto source = manager.prepare(manifest_->visualProfile);
            InstanceAppearanceEdit edit;
            edit.object = ObjectId(object_);
            edit.kind = kind_ == 1 ? AppearanceKind::sprite : AppearanceKind::mesh;
            edit.asset = asset_;
            edit.actor = actor_;
            edit.offset = offset_;
            edit.scale = scale_;
            edit.nativeFeet = feet_;
            const auto saved = manager.saveCopy(*source, copyId_, {}, edit);
            manifest_->visualProfile = copyId_;
            manifest_->visualRevision.clear();
            const auto recipe = reproduction(*manifest_, runner_.report());
            auto rerun = *manifest_;
            rerun.gameRevision = recipe.gameRevision;
            rerun.backendBinaryDigest = recipe.backendBinaryDigest;
            const auto file = "fix-" + copyId_ + ".json";
            analysis::writeLocalJson(output_, file, rerun.serialize());
            manifestPath_ = (std::filesystem::path(output_) / file).string();
            message_ = "Saved validated profile copy " + saved.string() +
                       " and rerun manifest. Start the scenario to verify it.";
        }
    } catch (const std::exception &error) {
        message_ = error.what();
    }
}
void CompatibilityWorkspace::matrix() {
    text("Filter title / system / hash", filter_);
    if (ImGui::Button("Reload public catalog"))
        reloadDatabase_ = true;
    ImGui::TextWrapped("Stages are independent and scoped to exact hashes, backend revisions and named scenarios. "
                       "Planned commercial titles remain untested until local evidence is supplied.");
    if (ImGui::BeginTable("matrix", 8, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY,
                          ImVec2(0, 350))) {
        ImGui::TableSetupColumn("Game / revision");
        ImGui::TableSetupColumn("System");
        for (const auto *stage : stageNames)
            ImGui::TableSetupColumn(stage);
        ImGui::TableHeadersRow();
        for (const auto &game : database_.games()) {
            if (!filter_.empty() && (game.title + game.system + game.sha256).find(filter_) == std::string::npos)
                continue;
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextWrapped("%s\n%s %s", game.title.c_str(), game.region.c_str(), game.revision.c_str());
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("%s\n%s\n%s",
                                  game.sha256.empty() ? "No content identity supplied" : game.sha256.c_str(),
                                  game.backend.version.c_str(), game.backend.commit.c_str());
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(game.system.c_str());
            for (const auto &stage : game.stages) {
                ImGui::TableNextColumn();
                ImGui::TextWrapped("%s", name(stage.status).data());
                if (ImGui::IsItemHovered()) {
                    ImGui::BeginTooltip();
                    for (const auto &evidence : stage.evidence)
                        ImGui::TextWrapped("%s", evidence.c_str());
                    for (const auto &limitation : stage.limitations)
                        ImGui::TextWrapped("%s", limitation.c_str());
                    ImGui::EndTooltip();
                }
            }
        }
        ImGui::EndTable();
    }
}
void CompatibilityWorkspace::scenario() {
    text("Manifest JSON", manifestPath_);
    text("Local content directory", contentRoot_);
    text("Explicit local ROM (optional)", content_);
    text("Report directory", output_);
    ImGui::TextWrapped("Starting releases the currently loaded console and executes the manifest's cold-load/reset "
                       "path. All emulator and GPU work stays on this window's owner thread.");
    ImGui::BeginDisabled(runner_.running());
    if (ImGui::Button("Start / rerun declared scenario"))
        start_ = true;
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!runner_.running());
    if (ImGui::Button("Cancel"))
        cancel_ = true;
    ImGui::EndDisabled();
    if (manifest_) {
        const auto &run = runner_.report();
        ImGui::Text("%s: %u / %u frames; %u repeat comparisons", name(run.outcome).data(), run.executed, run.planned,
                    run.compared);
        if (run.planned)
            ImGui::ProgressBar(float(run.executed) / run.planned);
        ImGui::TextWrapped("%s | %s | %s", run.system.c_str(), run.backend.version.c_str(), run.sha256.c_str());
    }
    ImGui::Separator();
    ImGui::Checkbox("Include captured pixels and observations", &captures_);
    ImGui::Checkbox("Include selected RAM bytes", &memory_);
    ImGui::TextWrapped("Default export contains metadata and redacted diagnostics. Captures can contain private "
                       "game-derived material; inspect this preview before confirming a local export.");
    if (manifest_) {
        ExportPolicy policy{memory_ || captures_, captures_, memory_, confirmed_, false};
        for (const auto &item : exportPreview(runner_.report(), runner_.recording(), policy))
            ImGui::BulletText("%s", item.c_str());
    }
    ImGui::Checkbox("I confirm this local export of the previewed game-derived data", &confirmed_);
    const bool needsConsent = manifest_ && (captures_ || memory_) && !knownPublicContent(manifest_->sha256);
    ImGui::BeginDisabled(!manifest_ || runner_.running() || (needsConsent && !confirmed_));
    if (ImGui::Button("Export report and reproduction"))
        export_ = true;
    ImGui::EndDisabled();
}
void CompatibilityWorkspace::accuracy() {
    const auto *run = report();
    if (!run)
        return;
    ImGui::TextWrapped(
        "Original pixels and reconstructed output can differ intentionally. World transforms, source IDs and camera "
        "references establish alignment; an artistic pixel difference alone does not establish a defect.");
    if (ImGui::Combo("Comparison display", &imageMode_, "Difference\0Overlay\0Side by side\0"))
        shownCheckpoint_ = 0;
    const bool matchingImages = selectedRun_ < 0 || run->id == runner_.report().id;
    if (matchingImages && runner_.checkpointFrame())
        ImGui::Text("Owned images: scenario checkpoint %u / backend %llu. Slider below selects metric records.",
                    runner_.checkpointFrame()->step,
                    static_cast<unsigned long long>(runner_.checkpointFrame()->backendFrame));
    else
        ImGui::TextDisabled("No captured images loaded for this metadata history report");
    constexpr std::array labels{"Original framebuffer", "Reconstructed Vulkan output",
                                "Comparison (matching dimensions required)"};
    for (unsigned i = 0; i < images_.size(); ++i) {
        ImGui::TextUnformatted(labels[i]);
        const auto id = matchingImages && images_[i] ? renderer_.atlasPreview(images_[i]) : 0;
        if (id) {
            const float width =
                std::min(ImGui::GetContentRegionAvail().x,
                         dimensions_[i].x * std::clamp(ImGui::GetIO().DisplaySize.x / 1920.F, 1.F, 2.F));
            ImGui::Image(ImTextureID(id), {width, width * dimensions_[i].y / dimensions_[i].x});
        } else
            ImGui::TextDisabled("Unavailable for this checkpoint / dimensions");
    }
    if (!run->checkpoints.empty()) {
        selectedCheckpoint_ = std::clamp(selectedCheckpoint_, 0, int(run->checkpoints.size() - 1));
        ImGui::SliderInt("Checkpoint", &selectedCheckpoint_, 0, int(run->checkpoints.size() - 1));
        const auto &checkpoint = run->checkpoints[selectedCheckpoint_];
        ImGui::Text("Scenario %u / backend %llu", checkpoint.step, static_cast<unsigned long long>(checkpoint.frame));
        for (const auto &metric : checkpoint.metrics)
            metricText(metric);
    }
}
void CompatibilityWorkspace::objects() {
    const auto *run = report();
    if (!run || run->checkpoints.empty())
        return;
    selectedCheckpoint_ = std::clamp(selectedCheckpoint_, 0, int(run->checkpoints.size() - 1));
    ImGui::TextWrapped("Presentation IDs, selected rules, assets and competing rules are observations. Classification "
                       "accuracy is unavailable without an independent class reference.");
    for (const auto &object : run->checkpoints[selectedCheckpoint_].objects) {
        ImGui::PushID(int(object.source.value_or(0)));
        if (ImGui::TreeNode("Object", "Source %llu / track %llu / %s",
                            static_cast<unsigned long long>(object.source.value_or(0)),
                            static_cast<unsigned long long>(object.track), object.kind.c_str())) {
            ImGui::Text("Position %.3f %.3f %.3f", object.transform.position.x, object.transform.position.y,
                        object.transform.position.z);
            ImGui::Text("Asset %s / actor %s / rule %s", object.asset.c_str(), object.actor.c_str(),
                        object.rule.c_str());
            ImGui::Text("Clip %s / sample %u / direction %u of %u", object.clip.c_str(), object.animationFrame,
                        object.direction, object.directions);
            for (const auto &alternative : object.competing)
                ImGui::TextWrapped("%s", alternative.c_str());
            if (ImGui::Button("Inspect correction for this source"))
                object_ = int(object.source.value_or(1));
            ImGui::TreePop();
        }
        ImGui::PopID();
    }
}
void CompatibilityWorkspace::failures() {
    const auto *run = report();
    if (!run)
        return;
    std::vector<const Issue *> issues;
    for (const auto &issue : run->issues)
        issues.push_back(&issue);
    for (const auto &checkpoint : run->checkpoints)
        for (const auto &issue : checkpoint.issues)
            issues.push_back(&issue);
    ImGui::Text("%zu issues; first raw divergence %s", issues.size(),
                run->firstDivergence ? std::to_string(*run->firstDivergence).c_str() : "not observed");
    if (!issues.empty()) {
        selectedIssue_ = std::clamp(selectedIssue_, 0, int(issues.size() - 1));
        ImGui::SliderInt("Issue", &selectedIssue_, 0, int(issues.size() - 1));
        const auto &issue = *issues[selectedIssue_];
        ImGui::TextWrapped("%s / %s / %s", name(issue.severity).data(), issue.subsystem.c_str(), issue.code.c_str());
        ImGui::TextWrapped("%s", issue.summary.c_str());
        ImGui::TextWrapped("Source %s / rule %s / asset %s", issue.source.c_str(), issue.rule.c_str(),
                           issue.asset.c_str());
        for (const auto &evidence : issue.evidence)
            ImGui::BulletText("%s", evidence.c_str());
        ImGui::TextWrapped("Cause: %s", issue.hypothesis ? "diagnostic hypothesis, inspect evidence"
                                                         : "observed contract violation or capability result");
    }
    ImGui::Separator();
    ImGui::TextUnformatted("Existing profile authoring: save a validated instance override");
    text("New profile ID", copyId_);
    ImGui::InputInt("Verified source ID", &object_);
    object_ = std::max(1, object_);
    ImGui::Combo("Replacement", &kind_, "Mesh\0Sprite\0");
    text("Existing asset ID", asset_);
    text("Atlas actor ID", actor_);
    ImGui::InputFloat3("Offset", &offset_.x);
    ImGui::InputFloat("Scale", &scale_);
    ImGui::Checkbox("Anchor sprite to current native feet", &feet_);
    ImGui::BeginDisabled(!manifest_ || runner_.running());
    if (ImGui::Button("Save profile copy and rerun recipe"))
        saveFix_ = true;
    ImGui::EndDisabled();
    ImGui::TextWrapped("The source profile is preserved. Review animation aliases and style in the existing profile "
                       "inspector before declaring a correction verified.");
}
void CompatibilityWorkspace::history() {
    text("Import report JSON", import_);
    if (ImGui::Button("Import metadata report"))
        importRequested_ = true;
    ImGui::SameLine();
    if (ImGui::Button("Inspect current run"))
        selectedRun_ = -1;
    for (unsigned i = 0; i < history_.size(); ++i) {
        ImGui::PushID(int(i));
        const auto &run = history_[i];
        if (ImGui::Selectable((run.scenario + " / " + std::string(name(run.outcome)) + " / " + run.date).c_str(),
                              selectedRun_ == int(i)))
            selectedRun_ = int(i);
        ImGui::PopID();
    }
    if (history_.size() >= 2 && ImGui::Button("Compare last two reports")) {
        try {
            comparison_ = compareReports(history_[history_.size() - 2], history_.back(),
                                         Manifest::parse(history_.back().manifest).performance, allowProfileChange_);
        } catch (const std::exception &error) {
            message_ = error.what();
        }
    }
    ImGui::Checkbox("Allow a reviewed visual-profile change in this comparison", &allowProfileChange_);
    if (comparison_) {
        ImGui::Text("Comparison: %s", name(comparison_->outcome).data());
        for (const auto &issue : comparison_->issues)
            ImGui::TextWrapped("%s: %s", issue.code.c_str(), issue.summary.c_str());
    }
    const auto *run = report();
    if (run) {
        ImGui::TextWrapped("%s / %s / %s", run->environment.cpu.c_str(), run->environment.gpu.c_str(),
                           run->environment.build.c_str());
        for (const auto &[stage, timing] : run->timings)
            if (timing.samples)
                ImGui::Text("%s: median %.3f / P95 %.3f / P99 %.3f ms (%u)", stage.c_str(), timing.median.value_or(0),
                            timing.p95.value_or(0), timing.p99.value_or(0), timing.samples);
        for (const auto &[stage, usage] : run->memoryBytes)
            if (usage.samples)
                ImGui::Text("%s: P95 %.2f MiB (%u samples)", stage.c_str(), usage.p95.value_or(0) / (1024 * 1024),
                            usage.samples);
        for (const auto &limit : run->limitations)
            ImGui::TextWrapped("Limit: %s", limit.c_str());
    }
}
void CompatibilityWorkspace::gameSets(){
    if(!ImGui::TreeNode("Ordered multi-disc game (private configuration)"))return;
    ImGui::TextWrapped("Select CUE descriptors individually in disc order. A CUE and its tracks describe one disc; this set explicitly associates multiple exact discs of one game/revision. No association is inferred from filenames.");
    text("New set identifier",gameSetId_);text("New set label",gameSetLabel_);
    ImGui::Checkbox("I verified that these exact revisions belong to one ordered game",&groupConfirmed_);
    ImGui::BeginDisabled(!groupConfirmed_||selectedHashes_.size()<2);
    if(ImGui::Button("Create ordered draft from selection"))createGameSet_=true;
    ImGui::EndDisabled();
    text("Existing private game-set JSON",gameSetFile_);
    if(ImGui::Button("Load private game set"))readGameSet_=true;
    if(gameSet_){auto& set=*gameSet_;
        text("Set identifier",set.id);text("Set label",set.label);
        const char*regions[]{"unknown","NTSC-U","NTSC-J","PAL"};int region=0;
        for(int i=0;i<4;++i)if(set.region==regions[i])region=i;
        if(ImGui::Combo("Declared region",&region,regions,4))set.region=regions[region];
        for(unsigned i=0;i<set.discs.size();++i){ImGui::PushID(int(i));
            if(ImGui::RadioButton("Start with this disc",set.current==i))set.current=i;
            ImGui::SameLine();ImGui::Text("%u: %s",i+1,set.discs[i].label.c_str());
            ImGui::TextWrapped("%s",set.discs[i].sha256.c_str());
            ImGui::BeginDisabled(i==0);if(ImGui::Button("Move earlier")){
                if(set.current==i)--set.current;else if(set.current==i-1)++set.current;
                std::swap(set.discs[i],set.discs[i-1]);
            }ImGui::EndDisabled();ImGui::PopID();
        }
        if(ImGui::Button("Save new private game-set revision"))saveGameSet_=true;
        ImGui::SameLine();if(ImGui::Button("Check and launch ordered game set"))launchGameSet_=true;
        ImGui::TextWrapped("Pinned integration currently accepts NTSC-U or unknown only. Disc data access and card continuity have partial qualification; native visuals are inconsistent in the controlled fixture. Retail multi-disc gameplay remains unverified. Production PS1 save states remain disabled.");
    }
    ImGui::TreePop();
}
void CompatibilityWorkspace::library() {
    const bool busy=libraryJob_.valid();
    ImGui::BeginDisabled(busy);
    text("Local game directory",libraryPath_);
    ImGui::TextWrapped("Choose the folder containing your games, not a parent folder that also contains this application's output.");
    text("Local BIOS directory (optional)",firmwarePath_);
    text("Library results folder###Local test output",libraryOutput_);
    try {
        std::u8string utf8;for(const unsigned char byte:libraryOutput_)utf8.push_back(char8_t(byte));
        const auto path=std::filesystem::absolute(std::filesystem::path(utf8)).lexically_normal().u8string();
        ImGui::TextWrapped("Output folder (absolute): %s",reinterpret_cast<const char*>(path.c_str()));
    }catch(const std::exception&){ImGui::TextWrapped("Enter a valid output folder outside the game directory.");}
    ImGui::TextWrapped("Output must stay outside the selected game folder. Relative output paths start in the application's working directory.");
    if(ImGui::Button("Scan library"))scanLibrary_=true;
    ImGui::SameLine();
    if(ImGui::Button("Clear selection"))selectedHashes_.clear();
    ImGui::TextWrapped("After scanning, choose a game from the list below and review it before launch. Scanning alone does not start gameplay.");
    text("Filter system or title",libraryFilter_);
    ImGui::BeginDisabled(selectedHashes_.empty());
    if(ImGui::Button("Review selected game for launch")) {
        const auto it=std::ranges::find(library_.entries,selectedHashes_.front(),&LibraryEntry::sha256);
        if(it!=library_.entries.end()){authoringLaunch_=AuthoringLaunch{it->path,firmwarePath_,it->backend,it->system};authoringLaunch_->sha256=it->sha256;}
    }
    ImGui::EndDisabled();
    if(selectedHashes_.size()>1)ImGui::TextWrapped("Launch review uses the first selected game. Batch tests are available under Advanced compatibility tests.");
    if(ImGui::CollapsingHeader("Advanced compatibility tests")) {
        ImGui::TextWrapped("Optional bounded diagnostic runs. These are separate from reviewing and playing one game.");
        if(ImGui::Button("Select bounded filtered games")) {
            selectedHashes_.clear();std::map<std::string,int> counts;
            for(const auto &e:library_.entries)if(e.available&&e.executable&&!e.member&&e.duplicateOf.empty()&&
                (libraryFilter_.empty()||e.system.find(libraryFilter_)!=std::string::npos||e.title.find(libraryFilter_)!=std::string::npos)&&counts[e.system]++<libraryMaximum_)
                selectedHashes_.push_back(e.sha256);
        }
        ImGui::InputInt("Maximum games per system",&libraryMaximum_);libraryMaximum_=std::clamp(libraryMaximum_,1,10);
        ImGui::InputInt("Per-game timeout (seconds)",&libraryTimeout_);libraryTimeout_=std::clamp(libraryTimeout_,1,600);
        ImGui::Checkbox("Resume matching completed scenarios",&resumeLibrary_);
        ImGui::Checkbox("Analyze bounded observations and save inactive drafts",&analyzeLibraryProfiles_);
        if(analyzeLibraryProfiles_) {
            text("Generated draft directory",generatedProfiles_);
            ImGui::InputInt("Analysis sample frames",&analysisFrames_);analysisFrames_=std::clamp(analysisFrames_,2,128);
            ImGui::InputInt("Memory scan bytes per game",&analysisBytes_);analysisBytes_=std::clamp(analysisBytes_,0,4096);
            ImGui::TextWrapped("A generic input sequence may remain in menus. Drafts contain candidates and missing-data diagnostics; no automatic player/enemy assignments or activation.");
        }
        ImGui::InputInt("Child process memory limit (MiB)",&processMemoryMiB_);processMemoryMiB_=std::clamp(processMemoryMiB_,256,8192);
        ImGui::BeginDisabled(selectedHashes_.empty());
        if(ImGui::Button("Run selected local batch"))runLibrary_=true;
        ImGui::SameLine();
        if(ImGui::Button("Open selected game in scenario runner"))try {
            const auto it=std::ranges::find(library_.entries,selectedHashes_.front(),&LibraryEntry::sha256);
            if(it==library_.entries.end())throw std::runtime_error("Selected content is unavailable");
            std::filesystem::create_directories(libraryOutput_);
            analysis::writeLocalJson(libraryOutput_,"interactive-scenario.json",libraryScenario(*it).serialize());
            manifestPath_=(std::filesystem::path(libraryOutput_)/"interactive-scenario.json").string();
            content_=it->path.string();output_=libraryOutput_;start_=true;
        }catch(const std::exception &error){message_=error.what();}
        ImGui::EndDisabled();
    }
    ImGui::EndDisabled();
    if(busy){ImGui::TextUnformatted("Local library job is active. Emulator work is isolated per game.");if(ImGui::Button("Cancel library job"))libraryStop_=true;}
    ImGui::Text("%u scanned files / %u hashes / %u duplicate files / %zu selected",library_.files,library_.hashed,library_.duplicates,selectedHashes_.size());
    ImGui::TextWrapped("Header recognition does not prove boot or semantic compatibility. Disc tracks are grouped under their CUE. Missing profiles retain original output; accuracy without independent references stays unavailable. Captures remain local.");
    gameSets();
    if(ImGui::BeginChild("library-games",{0,0},true)){
        std::vector<std::size_t> rows;
        for(std::size_t i=0;i<library_.entries.size();++i){const auto &e=library_.entries[i];if(!e.member&&(libraryFilter_.empty()||e.system.find(libraryFilter_)!=std::string::npos||e.title.find(libraryFilter_)!=std::string::npos))rows.push_back(i);}
        ImGuiListClipper clip;clip.Begin(int(rows.size()));
        while(clip.Step())for(int row=clip.DisplayStart;row<clip.DisplayEnd;++row){
            const auto &e=library_.entries[rows[row]];ImGui::PushID(int(rows[row]));
            bool selected=std::ranges::find(selectedHashes_,e.sha256)!=selectedHashes_.end();
            ImGui::BeginDisabled(busy||!e.available||!e.executable||!e.duplicateOf.empty());
            if(ImGui::Checkbox("##select",&selected)){if(selected)selectedHashes_.push_back(e.sha256);else std::erase(selectedHashes_,e.sha256);}
            ImGui::EndDisabled();ImGui::SameLine();
            ImGui::Text("%s | %s | %s | profile: %s",e.system.c_str(),e.title.c_str(),e.status.c_str(),e.profile.empty()?"none":e.profile.c_str());
            if(ImGui::IsItemHovered()){ImGui::BeginTooltip();ImGui::TextUnformatted(e.sha256.c_str());ImGui::TextUnformatted(e.path.string().c_str());for(const auto &issue:e.issues)ImGui::TextWrapped("%s",issue.c_str());ImGui::EndTooltip();}
            ImGui::PopID();
        }
    }ImGui::EndChild();
}
void CompatibilityWorkspace::suggestions() {
    const auto *run=report();
    ImGui::TextWrapped("Candidates explain evidence and regression risk. They do not modify profiles. Review a candidate in F9/F10 or the Failure Inspector, save a profile copy, then rerun the exact scenario and related regressions.");
    ImGui::BeginDisabled(!run);
    if(ImGui::Button("Generate candidates for selected report"))suggestions_=suggestCorrections(*run);
    ImGui::EndDisabled();
    if(!suggestions_.empty()&&ImGui::Button("Save local candidate report"))try {
        std::filesystem::create_directories(output_);
        analysis::writeLocalJson(output_,"fix-candidates.json",serializeSuggestions(suggestions_));
        message_="Saved local candidates; no mapping was changed";
    }catch(const std::exception &error){message_=error.what();}
    for(const auto &candidate:suggestions_)if(ImGui::TreeNode(candidate.id.c_str(),"%s (ranking %.2f)",candidate.problem.c_str(),candidate.ranking)){
        ImGui::TextWrapped("Scope: %s",candidate.scope.c_str());
        ImGui::TextWrapped("Suspected cause: %s",candidate.suspectedCause.c_str());
        for(const auto &evidence:candidate.evidence)ImGui::BulletText("%s",evidence.c_str());
        ImGui::TextWrapped("Candidate correction: %s",candidate.proposedCorrection.c_str());
        ImGui::TextWrapped("Risk: %s",candidate.regressionRisk.c_str());
        ImGui::TextWrapped("Verify: %s",candidate.verification.c_str());
        ImGui::TextDisabled("Ranking is a heuristic, not a probability or verified diagnosis.");
        ImGui::TreePop();
    }
}
void CompatibilityWorkspace::profileCoverage() {
    ImGui::BeginDisabled(coverageJob_.valid());
    ImGui::Checkbox("Include loaded executable library identities",&coverageLibrary_);
    ImGui::InputInt("Readiness page (128 records per page, zero based)",&coveragePage_);coveragePage_=std::max(0,coveragePage_);
    if(ImGui::Button("Refresh profile inventory"))refreshCoverage_=true;
    ImGui::EndDisabled();
    ImGui::SameLine();if(coverageJob_.valid()&&ImGui::Button("Cancel inventory"))coverageStop_=true;
    if(coverageJob_.valid())ImGui::Text("Inventory scan %u / %u records",coverageDone_.load(),coveragePlanned_.load());
    ImGui::Text("Snapshot catalog: %u records | page %d | raw library entries: %zu",coverageCatalogRecords_,coveragePage_,library_.entries.size());
    unsigned identified{},tested{},drafts{},verified{},replacement{},manual{};
    for(const auto& row:coverage_) {identified+=row.identified;tested+=row.tested;drafts+=row.inspection.draft;
        verified+=row.inspection.scenarioVerified;replacement+=row.inspection.replacementVerified;manual+=!row.inspection.scenarioVerified;}
    ImGui::Text("Catalog records %zu | exact identities %u | tested %u | drafts %u",coverage_.size(),identified,tested,drafts);
    ImGui::Text("Scenario-verified profiles %u | tested replacements %u | manual authoring %u",verified,replacement,manual);
    ImGui::TextWrapped("Counts describe catalog records and this snapshot. Profile files, source declarations and boot tests do not certify gameplay mappings. Import or run exact profile/native-revision scenarios to add verification evidence.");
    if(coverage_.empty())return;
    if(ImGui::BeginTable("profile-coverage",3,ImGuiTableFlags_Borders|ImGuiTableFlags_RowBg|ImGuiTableFlags_ScrollY,ImVec2(0,190*authoringUiScale()))) {
        ImGui::TableSetupColumn("System / game");ImGui::TableSetupColumn("Profile");ImGui::TableSetupColumn("Coverage");ImGui::TableHeadersRow();
        for(unsigned n=0;n<coverage_.size();++n) {
            const auto& r=coverage_[n];ImGui::PushID(int(n));ImGui::TableNextRow();ImGui::TableNextColumn();
            if(ImGui::Selectable((r.game.system+" / "+r.game.title).c_str(),coverageRow_==int(n),ImGuiSelectableFlags_SpanAllColumns))coverageRow_=int(n);
            ImGui::TableNextColumn();ImGui::TextUnformatted(r.inspection.profile.empty()?"unavailable":r.inspection.profile.c_str());
            ImGui::TableNextColumn();ImGui::TextUnformatted(r.classification.c_str());ImGui::PopID();
        }
        ImGui::EndTable();
    }
    coverageRow_=std::clamp(coverageRow_,0,int(coverage_.size())-1);const auto& row=coverage_[coverageRow_];
    ImGui::TextWrapped("Exact revision: %s",row.game.sha256.empty()?"unavailable":row.game.sha256.c_str());
    for(const auto& draft:row.availableDrafts)ImGui::TextWrapped("Inactive draft available: %s",draft.c_str());
    if(!row.error.empty())ImGui::TextWrapped("Profile validation: %s",row.error.c_str());
    constexpr std::array modes{"enhanced2d","spritesIn3d","meshesIn3d","roamingSprites","retro3d","enhanced3d"};
    ImGui::Combo("Target rendering mode",&coverageMode_,modes.data(),int(modes.size()));
    ImGui::Checkbox("Selected source model scope",&coverageModelScope_);
    const auto report=authoring::readiness(row.inspection,modes[coverageMode_],coverageModelScope_?"selected-model":"gameplay");
    ImGui::Text("Configuration: %s | Verification: %s",report.configured?"present; inspect evidence":"missing/unsupported requirements",
        report.verified?"qualified for this scope":"further checks required");
    for(const auto& q:report.requirements) {
        ImGui::BulletText("%s [%s] %s",q.capability.key.c_str(),q.required?"required":"optional",authoring::name(q.capability.state).data());
        ImGui::TextWrapped("%s",q.capability.evidence.c_str());
        if(!q.satisfied())ImGui::TextWrapped("Next: %s",q.capability.nextAction.c_str());
    }
    for(const auto& limit:row.inspection.limitations)ImGui::TextWrapped("Scope: %s",limit.c_str());
    if(ImGui::Button("Open selected game in F9/F10")) {
        const auto entry=std::ranges::find_if(library_.entries,[&](const auto& e){return e.sha256==row.game.sha256&&e.available&&e.executable&&!e.member;});
        if(entry==library_.entries.end())message_="Select the actual local content in Game library before opening authoring";
        else{authoringLaunch_=AuthoringLaunch{entry->path,firmwarePath_,entry->backend,entry->system};authoringLaunch_->sha256=entry->sha256;}
    }
}
void CompatibilityWorkspace::draw() {
    if (!visible)
        return;
    const float uiScale = authoringUiScale();
    ImGui::SetNextWindowSize({std::min(1100 * uiScale, ImGui::GetIO().DisplaySize.x * .92F),
                              std::min(760 * uiScale, ImGui::GetIO().DisplaySize.y * .9F)},
                             ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Compatibility workspace (F11)", &visible)) {
        ImGui::SetWindowFontScale(authoringUiFontScale());
        if (!message_.empty())
            ImGui::TextWrapped("%s", message_.c_str());
        if (ImGui::BeginTabBar("compatibility-panels")) {
            if (ImGui::BeginTabItem("Game library",nullptr,std::exchange(selectLibrary_,false)?ImGuiTabItemFlags_SetSelected:0)) {
                library();
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Mapping suggestions")) {
                suggestions();
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Compatibility matrix")) {
                matrix();
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Profile readiness")) {
                profileCoverage();
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Scenario runner")) {
                scenario();
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Rendering accuracy")) {
                accuracy();
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Object diagnostics")) {
                objects();
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Failure inspector")) {
                failures();
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Regression history")) {
                history();
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }
    }
    ImGui::End();
}
} // namespace mrr
