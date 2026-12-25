// SPDX-License-Identifier: MIT
#include "ProjectWorkspace.hpp"
#include "ApplicationUi.hpp"
#include <ModernRetro3dRenderer/SceneCapture.hpp>
#include <ModernRetro3dRenderer/AnalysisStorage.hpp>
#include <SDL3/SDL.h>
#include <algorithm>
#include <cstdio>
#include <set>
#include <imgui.h>

namespace mrr {
void ProjectWorkspace::attachPrivateCapture(const project::Path& input) {
    if(busy() || !session_)throw std::runtime_error("Open an idle unified project before attaching a capture");
    const auto packet=scene_capture::read(input);const auto& target=session_->document().target;
    if(packet->origin.backend!=target.backend || packet->origin.backendRevision!=target.backendCommit ||
       std::ranges::find(target.sha256,packet->origin.gameSha256)==target.sha256.end())
        throw std::runtime_error("Capture source does not match the active project");
    const auto file=session_->vault().import(input);
    const auto key="private/offline/captures/"+file.sha256+".mrrscene";
    session_->edit("Attach immutable private scene capture",[&](auto& d){
        d.files[key]=file;d.authoring["offlineCaptures"].push_back({{"file",key},{"capture",packet->origin.id},
            {"frame",packet->origin.observationFrame},{"private",true}});
    });
    message_="Private capture attached to project history and autosave; excluded from packages";
}
using namespace project;
namespace {
struct DisabledScope {
    explicit DisabledScope(bool disabled) { ImGui::BeginDisabled(disabled); }
    ~DisabledScope() { ImGui::EndDisabled(); }
};
struct IdScope {
    explicit IdScope(const char *id) { ImGui::PushID(id); }
    ~IdScope() { ImGui::PopID(); }
};
struct TreeScope {
    bool open;
    explicit TreeScope(const char *label, ImGuiTreeNodeFlags flags = 0)
        : open(ImGui::TreeNodeEx(label, flags)) {}
    ~TreeScope() {
        if (open)
            ImGui::TreePop();
    }
};
struct TabBarScope {
    bool open;
    explicit TabBarScope(const char *label) : open(ImGui::BeginTabBar(label)) {}
    ~TabBarScope() {
        if (open)
            ImGui::EndTabBar();
    }
};
struct TabScope {
    bool open;
    TabScope(const char *label, bool selected)
        : open(ImGui::BeginTabItem(label, nullptr, selected ? ImGuiTabItemFlags_SetSelected : 0)) {}
    ~TabScope() {
        if (open)
            ImGui::EndTabItem();
    }
};
Path path(const char *p) { return std::filesystem::u8path(p); }
std::string utf8(const Path &p) {
    auto s = p.u8string();
    return {s.begin(), s.end()};
}
template <class B> void text(B &b, std::string_view value) {
    if (value.size() >= b.size())
        throw std::runtime_error("Path/text exceeds editor bounds");
    std::fill(b.begin(), b.end(), 0);
    std::copy(value.begin(), value.end(), b.begin());
}
} // namespace
void ProjectWorkspace::startingDirectory(const Path& directory) {
    safeRoot(directory);
    // Validate both candidates before changing either field. The private vault,
    // installed-package registry and recovery roots retain their existing owners.
    auto projectPath=projectPath_,packagePath=packagePath_;
    text(projectPath,utf8(directory/"my-remaster"));text(packagePath,utf8(directory/"my-remaster-package"));
    projectPath_=projectPath;packagePath_=packagePath;
}
ProjectWorkspace::ProjectWorkspace(Path profiles, bool storage, Path explicitPrivateRoot)
    : profileRoot_(std::move(profiles)), storageEnabled_(storage) {
    text(id_, "my-remaster");
    text(name_, "My remaster");
    text(creator_, "Local creator");
    if (!storage)
        return;
    try {
        if (explicitPrivateRoot.empty()) {
            char *root = SDL_GetPrefPath("ModernRetro3dRenderer", "ModernRetro3dRenderer");
            if (!root)
                throw std::runtime_error("Private user storage is unavailable");
            privateRoot_ = std::filesystem::u8path(root) / "remaster-authoring";
            SDL_free(root);
        } else
            privateRoot_ = std::move(explicitPrivateRoot);
        safeRoot(privateRoot_.parent_path());
        std::filesystem::create_directory(privateRoot_);
        safeRoot(privateRoot_);
        text(projectPath_, utf8(privateRoot_ / "my-remaster"));
        text(packagePath_, utf8(privateRoot_ / "my-remaster-package"));
        const auto registry = privateRoot_ / "installed-remasters";
        std::filesystem::create_directory(registry);
        registry_ = std::make_unique<Registry>(registry);
        const auto recent = privateRoot_ / "recent-project.json";
        if (std::filesystem::exists(recent)) {
            const auto j = Json::parse(analysis::readLocalJson(recent, 4096));
            const auto savedPath = j.at("path").get<std::string>();
            if (!savedPath.empty()) {
                auto p = std::filesystem::u8path(savedPath);
                text(projectPath_, utf8(p));
                visible = true;
                launch("Inspect startup recovery", [this, p](const Operation &op) {
                    session_ = Session::open(p, {}, op);
                    prepareEditorAssets(op);
                    restoreRequested_ = true;
                });
            }
        }
    } catch (const std::exception &e) {
        message_ = e.what();
        visible = true;
    }
}
ProjectWorkspace::~ProjectWorkspace() {
    cancel_ = true;
    if (job_.valid())
        job_.wait();
    if (session_) {
        try {
            if (session_->dirty())
                session_->autosave();
            else
                session_->close(Close::discard);
        } catch (
            const std::exception &) { /* Leave active marker and last valid autosave for startup recovery. */
        }
    }
}
void ProjectWorkspace::editor(Editor e) { editors_.push_back(std::move(e)); }
bool ProjectWorkspace::requestExit() {
    if (busy()) {
        quitRequested_ = closeRequested_ = visible = true;
        message_ = "Wait for the active operation or cancel it before closing.";
        return false;
    }
    if (!job_.valid() && !pendingJob_ && session_)
        try {
            snapshotEditors();
        } catch (const std::exception &e) {
            message_ = e.what();
            visible = true;
            return false;
        }
    if (!session_ && !job_.valid() && !pendingJob_)
        return true;
    if (session_ && !session_->dirty() && !job_.valid() && !pendingJob_) {
        session_->close(Close::discard);
        session_.reset();
        return true;
    }
    quitRequested_ = true;
    closeRequested_ = true;
    visible = true;
    message_ = "Close requested. Save or discard working project edits, or cancel closing.";
    return false;
}
void ProjectWorkspace::diagnostics(std::string_view operation, bool success) {
    if (privateRoot_.empty())
        return;
    try {
        Json events = Json::array();
        const auto file = privateRoot_ / "operations.json";
        if (std::filesystem::exists(file))
            events = Json::parse(analysis::readLocalJson(file, 1024 * 1024));
        if (!events.is_array())
            events = Json::array();
        events.push_back({{"operation", operation},
                          {"success", success},
                          {"time", std::chrono::system_clock::now().time_since_epoch().count()}});
        while (events.size() > 256)
            events.erase(events.begin());
        analysis::writeLocalJson(privateRoot_, "operations.json", events.dump());
    } catch (const std::exception &) {
    }
}
void ProjectWorkspace::launch(std::string label, std::function<void(const Operation &)> action) {
    if (job_.valid() || pendingJob_)
        return;
    operation_ = std::move(label);
    cancel_ = false;
    progress_ = total_ = 0;
    message_.clear();
    pendingJob_ = std::move(action);
}
void ProjectWorkspace::snapshotEditors() {
    if (editors_.size() > 1 && (!target_ || session_->document().target != *target_))
        return;
    Json next = session_->document().authoring;
    for (const auto &e : editors_)
        next[e.id] = e.snapshot();
    if (next == lastEditors_)
        return;
    if (lastEditors_.empty()) {
        baselineEditors_ = next;
        lastEditors_ = next;
        if (session_->document().authoring.empty())
            return;
    }
    session_->edit("Edit workspace documents", [&](Document &d) { d.authoring = next; });
    lastEditors_ = std::move(next);
    edited_ = std::chrono::steady_clock::now();
}
namespace {
Path editorAssets(const Session &session) {
    Json files = Json::object();
    for (const auto &[path, file] : session.document().files)
        files[path] = {{"sha256", file.sha256}, {"bytes", file.bytes}};
    return session.vault().root() / ("editor-assets-" + sha256(files.dump()));
}
} // namespace
void ProjectWorkspace::prepareEditorAssets(const Operation &op) {
    if (!session_ || session_->document().files.empty()) {
        editorAssetRoot_ = profileRoot_;
        return;
    }
    const auto &document = session_->document();
    const auto root = editorAssets(*session_);
    if (!std::filesystem::exists(root))
        session_->vault().materialize(document, root, op);
    else
        for (const auto &[path, file] : document.files) {
            const auto source = confined(root, path);
            if (std::filesystem::file_size(source) != file.bytes ||
                fileSha256(source, session_->vault().limits().fileBytes, op) != file.sha256)
                throw std::runtime_error(
                    "Project editor asset changed; existing documents and assets retained");
        }
    editorAssetRoot_ = root;
}
void ProjectWorkspace::registryOperation(std::string label, PackageChange change, bool refreshPresentation) {
    if (busy() || !registry_)
        throw std::runtime_error("Wait for installed-package storage to become available");
    if (session_)
        snapshotEditors();
    transactionNotice_.clear();
    if (refreshPresentation)
        autoApply_ = false;
    transactionTarget_ = target_;
    transactionRefresh_ = refreshPresentation;
    transactionPhase_ = 0;
    launch(std::move(label), [this, change = std::move(change)](const Operation &op) {
        transaction_ = registry_->stage(change, op);
    });
}
void ProjectWorkspace::advanceTransaction() {
    if (!transaction_ || job_.valid() || pendingJob_)
        return;
    try {
        if (transactionPhase_ == 0) {
            if (transactionTarget_ != target_)
                throw std::runtime_error("Loaded game changed during package preparation");
            bool preparedConsumer = false;
            if (transactionRefresh_ && transactionTarget_) {
                const auto *view = transaction_->view(*transactionTarget_);
                if (view && activate) {
                    activate(view->root, view->document);
                    preparedConsumer = true;
                }
            }
            transactionRefresh_ = preparedConsumer;
            transactionPhase_ = 1;
        }
        if (transactionPhase_ == 1) {
            if (cancel_)
                throw std::runtime_error("Package operation cancelled before publication");
            if (transactionTarget_ != target_)
                throw std::runtime_error("Loaded game changed during package preparation");
            if (transactionRefresh_ && activationReady && !activationReady())
                return;
            if (transactionTarget_ != target_ ||
                (transactionRefresh_ && activationValid && !activationValid()))
                throw std::runtime_error(
                    "Presentation context changed before commit; existing settings retained");
            if (session_)
                snapshotEditors();
            transactionPhase_ = 2;
            // launch() rejects busy transactions; this continuation is already
            // owned by the current operation and runs after preparation.
            pendingJob_ = [this](const Operation &op) { registry_->commit(*transaction_, op); };
            return;
        }
        if (transactionPhase_ == 2) {
            if (!transaction_->committed())
                throw std::runtime_error("Package commit failed; existing settings retained");
            if (transactionTarget_ != target_ ||
                (transactionRefresh_ && activationValid && !activationValid())) {
                if (abortActivation)
                    abortActivation();
                transactionRefresh_ = false;
                transactionTarget_.reset();
                transactionNotice_ =
                    "Settings committed; presentation deferred because the loaded context changed";
            }
            if (transactionRefresh_ && publishActivation)
                publishActivation();
            transactionPhase_ = 3;
            pendingJob_ = [this](const Operation &) {
                // Once committed, cancellation cannot strand publication or
                // undo the authoritative HEAD. Cleanup is idempotent.
                if (transactionTarget_)
                    registry_->acknowledge(*transaction_, *transactionTarget_);
                registry_->cleanup(*transaction_);
            };
            return;
        }
        transaction_.reset();
        transactionPhase_ = 0;
        if (!transactionNotice_.empty())
            message_ = transactionNotice_;
    } catch (const std::exception &e) {
        if (transaction_ && transaction_->committed() && transactionPhase_ == 2) {
            // The consumer's publish operation is required to be allocation-free
            // and nonthrowing; keep this diagnostic if a caller violates it.
            message_ = std::string("Committed package requires presentation completion: ") + e.what();
            return;
        }
        if (abortActivation)
            abortActivation();
        transaction_.reset();
        transactionPhase_ = 0;
        message_ = e.what();
    }
}
void ProjectWorkspace::restoreEditors(const Json &before) {
    static_cast<void>(before);
    const auto desired =
        session_->document().authoring.empty() ? baselineEditors_ : session_->document().authoring;
    if (desired.empty()) {
        lastEditors_ = Json::object();
        return;
    }
    const auto assets = session_->document().files.empty() ? profileRoot_ : editorAssets(*session_);
    if (std::ranges::any_of(editors_, [](const auto &editor) { return bool(editor.restoreWithAssets); }) &&
        !std::filesystem::is_directory(assets))
        throw std::runtime_error("Project editor assets are not prepared; existing editors retained");
    editorAssetRoot_ = assets;
    std::vector<const Editor *> restored;
    Json backups = Json::object();
    for (const auto &e : editors_)
        backups[e.id] = e.snapshot();
    try {
        for (const auto &e : editors_)
            if (desired.contains(e.id)) {
                restored.push_back(&e);
                if (e.restoreWithAssets)
                    e.restoreWithAssets(desired.at(e.id).get<std::string>(), editorAssetRoot_);
                else
                    e.restore(desired.at(e.id).get<std::string>());
            }
    } catch (...) {
        for (auto it = restored.rbegin(); it != restored.rend(); ++it)
            try {
                if (backups.contains((*it)->id))
                    (*it)->restore(backups.at((*it)->id).get<std::string>());
            } catch (const std::exception &) {
            }
        throw;
    }
    lastEditors_ = desired;
    settle_ = 2;
}
project::Preflight ProjectWorkspace::launchPreflight(const project::Target&target)const{
    project::Preflight result;
    if(busy()){result.findings.push_back({"INCOMPATIBLE","remaster","busy","Wait for project/package publication before launch",true});return result;}
    if(!registry_){result.findings.push_back({"CONFIGURED_UNVERIFIED","remaster","original","Installed-package storage is unavailable; original output remains available",false});return result;}
    std::set<std::string> selected;
    for(const auto&[id,entry]:registry_->snapshot().installed)if(entry.enabled&&entry.package.project.target==target)selected.insert(id);
    if(selected.empty()){
        result.findings.push_back({"CONFIGURED_UNVERIFIED","remaster","no-exact-package","No enabled installed package targets this exact media/core revision; original output is selected",false});return result;
    }
    const auto checked=registry_->validate();
    for(const auto&f:checked.findings)if(f.component=="registry"||selected.contains(f.component))result.findings.push_back(f);
    try{
        const auto composed=registry_->compose(target);
        result.findings.push_back({"CONFIGURED_UNVERIFIED","remaster","installed-view","Exact-target enabled packages composed; installed asset hashes checked. Renderer/decoder capability and publication remain validated by the existing M25 activation workflow",false});
        for(const auto&c:registry_->conflicts())if(c.blocked&&(selected.contains(c.lower)||selected.contains(c.higher)))
            result.findings.push_back({"INCOMPATIBLE","remaster","conflict","Unresolved installed-package conflict",true});
        if(composed.components.empty())result.findings.push_back({"READY_WITH_RESTRICTIONS","remaster","empty-view","Enabled packages provide no active compatible components; original output remains available",false});
    }catch(const std::exception&){result.findings.push_back({"INCOMPATIBLE","remaster","composition","Enabled exact-target package composition failed; installed data retained",true});}
    return result;
}
void ProjectWorkspace::update() {
    if (!busy() && autoApply_ && registry_ && target_) {
        autoApply_ = false;
        for (const auto &[id, entry] : registry_->snapshot().installed) {
            static_cast<void>(id);
            if (entry.enabled && entry.package.project.target == *target_) {
                registryOperation("Restore installed presentation", PackageChange{});
                break;
            }
        }
    }
    if (pendingJob_ && !job_.valid()) {
        auto action = std::move(pendingJob_);
        pendingJob_ = {};
        job_ = std::async(std::launch::async, [this, action = std::move(action)] {
            Operation op;
            op.cancelled = [this] { return cancel_.load(); };
            op.progress = [this](std::string_view phase, unsigned n, unsigned count) {
                progress_ = n;
                total_ = count;
                std::lock_guard lock(phaseMutex_);
                phase_ = phase;
            };
            action(op);
        });
        return;
    }
    if (job_.valid()) {
        if (job_.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
            return;
        try {
            job_.get();
            message_ = operation_ + " completed";
            diagnostics(operation_, true);
        } catch (const std::exception &e) {
            message_ = operation_ + ": " + e.what();
            diagnostics(operation_, false);
        }
        nextAutosave_ =
            std::chrono::steady_clock::now() + std::chrono::seconds(std::max(1, autosaveSeconds_));
    }
    advanceTransaction();
    if (transaction_)
        return;
    try {
        if (originalRequested_) {
            originalRequested_ = false;
            if (original)
                original();
        }
        if (readyPresentation_) {
            auto ready = std::move(*readyPresentation_);
            readyPresentation_.reset();
            if (!target_ || ready.second.target != *target_)
                throw std::runtime_error(
                    "Prepared presentation targets another loaded game; existing output retained");
            if (ready.second.components.empty()) {
                if (original)
                    original();
            } else if (activate) {
                activate(ready.first, ready.second);
                previewPreparing_ = true;
            }
        }
        if (previewPreparing_ && (!activationReady || activationReady())) {
            if (activationValid && !activationValid())
                throw std::runtime_error("Presentation context changed; existing output retained");
            if (publishActivation)
                publishActivation();
            previewPreparing_ = false;
        }
    } catch (const std::exception &e) {
        if (abortActivation)
            abortActivation();
        previewPreparing_ = false;
        message_ = e.what();
    }
    if (previewPreparing_ || !session_)
        return;
    const auto &metadata = session_->document();
    const auto projectIdentity = utf8(session_->vault().root());
    if (displayedProject_ != projectIdentity || displayedName_ != metadata.name) {
        text(name_, metadata.name);
        displayedName_ = metadata.name;
    }
    if (displayedProject_ != projectIdentity || displayedCreator_ != metadata.creator) {
        text(creator_, metadata.creator);
        displayedCreator_ = metadata.creator;
    }
    if (displayedProject_ != projectIdentity) {
        text(id_, metadata.id);
        autosaveEnabled_ = session_->autosaveEnabled();
        autosaveSeconds_ = int(session_->autosaveInterval().count());
        idleSeconds_ = int(session_->autosaveIdle().count());
    }
    displayedProject_ = projectIdentity;
    if (editors_.size() > 1 && (!target_ || session_->document().target != *target_)) {
        message_ = "Project opened. Load its exact game/backend identity before restoring or recording "
                   "editor drafts.";
        return;
    }
    try {
        if (restoreRequested_) {
            restoreEditors(lastEditors_);
            restoreRequested_ = false;
        }
        if (settle_) {
            --settle_;
            return;
        }
        snapshotEditors();
        const auto now = std::chrono::steady_clock::now();
        if (autosaveEnabled_ && session_->dirty() && now >= nextAutosave_ &&
            now - edited_ >= std::chrono::seconds(idleSeconds_))
            launch("Private autosave", [this](const Operation &op) { session_->autosave(op); });
    } catch (const std::exception &e) {
        message_ = e.what();
    }
}
void ProjectWorkspace::recoveryPanel() {
    const auto &r = session_->recovery();
    if (!r.interrupted && r.candidates.empty() && r.issues.empty())
        return;
    if (TreeScope tree("Recovery review", ImGuiTreeNodeFlags_DefaultOpen); tree.open) {
        ImGui::TextWrapped("The saved project remains authoritative. Recover loads a private working "
                           "revision; Save publishes it explicitly.");
        for (const auto &issue : r.issues)
            ImGui::BulletText("%s", issue.c_str());
        for (const auto &candidate : r.candidates) {
            IdScope id(candidate.c_str());
            ImGui::Text("Autosave %.12s", candidate.c_str());
            if (ImGui::Button("Compare"))
                comparison_ = session_->compareRecovery(candidate);
            ImGui::SameLine();
            if (ImGui::Button("Recover")) {
                recoverProject(candidate);
            }
        }
        if (ImGui::Button("Keep saved revision and discard candidates"))
            session_->discardRecovery();
        ImGui::SameLine();
        if (ImGui::Button("Cancel recovery review"))
            visible = false;
        for (const auto &diff : comparison_)
            ImGui::BulletText("%s", diff.c_str());
    }
}
void ProjectWorkspace::projectPanel() {
    ImGui::InputText("Private project directory", projectPath_.data(), projectPath_.size());
    ImGui::InputText("Project ID", id_.data(), id_.size(), session_ ? ImGuiInputTextFlags_ReadOnly : 0);
    bool metadataEdited = ImGui::InputText("Project name", name_.data(), name_.size());
    metadataEdited = ImGui::InputText("Creator", creator_.data(), creator_.size()) || metadataEdited;
    if (session_ && metadataEdited) {
        session_->edit("Project metadata", [&](Document &d) {
            d.name = name_.data();
            d.creator = creator_.data();
        });
        edited_ = std::chrono::steady_clock::now();
    }
    if (!session_) {
        {
            DisabledScope disabled(!target_);
            if (ImGui::Button("New project")) {
                Document d;
                d.id = id_.data();
                d.name = name_.data();
                d.creator = creator_.data();
                d.target = *target_;
                createProject(path(projectPath_.data()), std::move(d));
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Open project")) {
            openProject(path(projectPath_.data()));
        }
        return;
    }
    const auto &d = session_->document();
    {
        std::array<int, 3> version{};
        std::size_t start{};
        for (auto &part : version) {
            const auto end = d.revision.find('.', start);
            part = std::stoi(d.revision.substr(start, end - start));
            start = end == std::string::npos ? d.revision.size() : end + 1;
        }
        bool changed = ImGui::InputInt("Revision major", &version[0]);
        changed = ImGui::InputInt("Revision minor", &version[1]) || changed;
        changed = ImGui::InputInt("Revision patch", &version[2]) || changed;
        if (changed) {
            for (auto &part : version)
                part = std::clamp(part, 0, 999999);
            session_->edit("Project revision", [&](Document &next) {
                next.revision = std::to_string(version[0]) + "." + std::to_string(version[1]) + "." +
                                std::to_string(version[2]);
            });
            edited_ = std::chrono::steady_clock::now();
        }
    }
    ImGui::Text("%s%s | %zu components | %zu files", d.name.c_str(), session_->dirty() ? " * unsaved" : "",
                d.components.size(), d.files.size());
    ImGui::Text("Saved revision %.12s", session_->savedRevision().c_str());
    for (const auto &id : session_->changedComponents())
        ImGui::BulletText("Unsaved: %s", id.c_str());
    if (ImGui::Button("Save Remaster Project"))
        saveProject();
    ImGui::SameLine();
    if (ImGui::Button("Save As new independent directory")) {
        const auto destination = path(projectPath_.data());
        snapshotEditors();
        launch("Save As", [this, destination](const Operation &op) {
            auto next = session_->saveAs(destination, op);
            session_->close(Close::discard);
            session_ = std::move(next);
            prepareEditorAssets(op);
            analysis::writeLocalJson(privateRoot_, "recent-project.json",
                                     Json{{"path", utf8(session_->vault().root())}}.dump());
        });
    }
    {
        DisabledScope disabled(!session_->canUndo());
        if (ImGui::Button("Undo")) {
            undoProject();
        }
    }
    ImGui::SameLine();
    {
        DisabledScope disabled(!session_->canRedo());
        if (ImGui::Button("Redo")) {
            redoProject();
        }
    }
    if (ImGui::Checkbox("Enable private autosave", &autosaveEnabled_) ||
        ImGui::InputInt("Autosave interval seconds", &autosaveSeconds_) ||
        ImGui::InputInt("Idle seconds", &idleSeconds_)) {
        configureAutosave(autosaveEnabled_,autosaveSeconds_,idleSeconds_);
    }
    if (ImGui::Button("Autosave now"))
        launch("Private autosave", [this](const Operation &op) { session_->autosave(op); });
    if (ImGui::Button("Capture active components and dependencies")) {
        const auto sources = sources_;
        launch("Capture components", [this, sources](const Operation &op) {
            for (const auto &s : sources)
                captureComponent(*session_, s.root, s.component, {}, op);
            prepareEditorAssets(op);
        });
    }
    if (TreeScope tree("Import existing component document"); tree.open) {
        constexpr const char *kinds[]{
            "visual",    "decoder",     "game", "character",      "material", "ui",    "audio",
            "cinematic", "environment", "art",  "reconstruction", "wizard",   "rules", "metadata"};
        ImGui::Combo("Existing format", &componentKind_, kinds, int(std::size(kinds)));
        ImGui::InputText("Component ID", componentId_.data(), componentId_.size());
        ImGui::InputText("Document relative to profile root", componentPath_.data(), componentPath_.size());
        if (ImGui::Button("Validate and import dependency closure")) {
            Component c;
            c.id = componentId_.data();
            c.kind = kinds[componentKind_];
            c.document = componentPath_.data();
            c.claims = {c.kind + "/" + c.id};
            launch("Import component", [this, c](const Operation &op) {
                captureComponent(*session_, profileRoot_, c, {}, op);
                prepareEditorAssets(op);
            });
        }
    }
    if (TreeScope tree("Per-file rights and redistribution review"); tree.open) {
        ImGui::TextWrapped("Integrity does not prove ownership, authenticity or permission. Review every "
                           "exported file. Game media, firmware, saves, observations and extracted "
                           "commercial assets are excluded without explicit applicable rights.");
        if (ImGui::BeginCombo("File", selectedFile_.data())) {
            for (const auto &[p, f] : d.files)
                if (ImGui::Selectable(p.c_str(), p == selectedFile_.data())) {
                    text(selectedFile_, p);
                    text(rightsCreator_, f.rights.creator);
                    text(rightsLicense_, f.rights.license);
                    text(rightsSource_, f.rights.source);
                    text(rightsAttribution_, f.rights.attribution);
                    rightsReviewed_ = f.rights.reviewed;
                    rightsRedistribute_ = f.rights.redistribute;
                    rightsOriginal_ = f.rights.original;
                    auto notices = projectLicenseNotices();
                    if (d.authoring.contains("packageNotices"))
                        for (const auto &[key, value] : d.authoring.at("packageNotices").items())
                            notices[key] = value.get<std::string>();
                    text(licenseNotice_,
                         notices.contains(f.rights.license) ? notices.at(f.rights.license) : std::string{});
                }
            ImGui::EndCombo();
        }
        ImGui::InputText("Asset creator", rightsCreator_.data(), rightsCreator_.size());
        ImGui::InputText("License", rightsLicense_.data(), rightsLicense_.size());
        ImGui::InputText("Source and permission", rightsSource_.data(), rightsSource_.size());
        ImGui::InputText("Attribution", rightsAttribution_.data(), rightsAttribution_.size());
        ImGui::InputTextMultiline("Required license/copyright notice", licenseNotice_.data(),
                                  licenseNotice_.size(), {-1, 160});
        ImGui::Checkbox("I reviewed this file's rights", &rightsReviewed_);
        ImGui::Checkbox("Redistribution permitted", &rightsRedistribute_);
        ImGui::Checkbox("Original authored replacement", &rightsOriginal_);
        if (ImGui::Button("Record file rights review")) {
            const std::string p = selectedFile_.data();
            session_->edit("Asset rights review", [&](Document &next) {
                auto &rights = next.files.at(p).rights;
                rights.creator = rightsCreator_.data();
                rights.license = rightsLicense_.data();
                rights.source = rightsSource_.data();
                rights.attribution = rightsAttribution_.data();
                rights.reviewed = rightsReviewed_;
                rights.redistribute = rightsRedistribute_;
                rights.original = rightsOriginal_;
                next.authoring["packageNotices"][rights.license] = licenseNotice_.data();
            });
        }
    }
    const auto components = d.components;
    for (const auto &c : components) {
        IdScope scope(c.id.c_str());
        ImGui::Text("%s: %s", c.id.c_str(), c.kind.c_str());
        bool enabled = c.enabled, required = c.required;
        if (ImGui::Checkbox("Enabled component", &enabled))
            session_->edit("Component enabled", [&](Document &next) {
                for (auto &component : next.components)
                    if (component.id == c.id)
                        component.enabled = enabled;
            });
        ImGui::SameLine();
        if (ImGui::Checkbox("Required component", &required))
            session_->edit("Component requirement", [&](Document &next) {
                for (auto &component : next.components)
                    if (component.id == c.id)
                        component.required = required;
            });
    }
    if (ImGui::Button("Project preflight"))
        launch("Project preflight", [this](const Operation &op) {
            auto p =
                session_->vault().root() /
                ("inspection-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
            session_->vault().materialize(session_->document(), p, op);
            preflight_ = preflight(session_->document(), p, false, {}, op);
        });
    if (ImGui::Button("Preview saved project presentation")) {
        if (!activate)
            throw std::runtime_error("No presentation consumer in this workspace");
        launch("Prepare project preview", [this](const Operation &op) {
            auto p =
                session_->vault().root() /
                ("preview-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
            const auto d = session_->document();
            session_->vault().materialize(d, p, op);
            auto report = preflight(d, p, false, {}, op);
            if (!report.ok())
                throw std::runtime_error("Project preflight failed; active presentation preserved");
            readyPresentation_ = std::make_pair(p, d);
        });
    }
    if (ImGui::Button("Close project"))
        closeRequested_ = true;
    if (closeRequested_) {
        ImGui::TextWrapped("Save, discard working edits, or cancel closing this project.");
        if (ImGui::Button("Save and close")) {
            closeProject(Close::save);
        }
        ImGui::SameLine();
        if (ImGui::Button("Discard and close")) {
            closeProject(Close::discard);
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel close")) {
            closeProject(Close::cancel);
        }
    }
    if (session_)
        recoveryPanel();
}
void ProjectWorkspace::packagePanel() {
    ImGui::InputText("Complete package directory", packagePath_.data(), packagePath_.size());
    if (session_) {
        if (TreeScope tree("Package dependencies and conflicts"); tree.open) {
            ImGui::InputText("Required package ID", dependencyId_.data(), dependencyId_.size());
            ImGui::InputText("Exact required version", dependencyVersion_.data(), dependencyVersion_.size());
            ImGui::Checkbox("Optional package dependency", &dependencyOptional_);
            if (ImGui::Button("Record package dependency"))
                session_->edit("Package dependency", [&](Document &d) {
                    auto values = d.authoring.value("packageDependencies", std::vector<Dependency>{});
                    Dependency value{dependencyId_.data(), dependencyVersion_.data(), dependencyOptional_};
                    values.erase(std::remove_if(values.begin(), values.end(),
                                                [&](const auto &old) { return old.id == value.id; }),
                                 values.end());
                    values.push_back(value);
                    d.authoring["packageDependencies"] = values;
                    auto p = packageProjection(d);
                    for (const auto &dependency : p.requiresPackages) {
                        if (dependency.id.empty() || dependency.id.size() > 96)
                            throw std::runtime_error("Enter the required package ID");
                    }
                });
            const auto dependencies =
                session_->document().authoring.value("packageDependencies", std::vector<Dependency>{});
            for (const auto &dependency : dependencies) {
                IdScope id(dependency.id.c_str());
                ImGui::Text("%s %s%s", dependency.id.c_str(), dependency.version.c_str(),
                            dependency.optional ? " optional" : " required");
                ImGui::SameLine();
                if (ImGui::Button("Remove dependency"))
                    session_->edit("Remove package dependency", [&](Document &d) {
                        auto values = d.authoring.at("packageDependencies").get<std::vector<Dependency>>();
                        std::erase_if(values, [&](const auto &value) { return value.id == dependency.id; });
                        d.authoring["packageDependencies"] = values;
                    });
            }
            ImGui::InputText("Conflicting package ID", conflictId_.data(), conflictId_.size());
            if (ImGui::Button("Record incompatible package"))
                session_->edit("Package conflict", [&](Document &d) {
                    auto values = d.authoring.value("packageConflicts", std::vector<std::string>{});
                    const std::string id = conflictId_.data();
                    if (id.empty())
                        throw std::runtime_error("Enter the incompatible package ID");
                    if (std::ranges::find(values, id) == values.end())
                        values.push_back(id);
                    d.authoring["packageConflicts"] = values;
                });
            const auto conflicts =
                session_->document().authoring.value("packageConflicts", std::vector<std::string>{});
            for (const auto &conflict : conflicts) {
                IdScope id(conflict.c_str());
                ImGui::Text("Conflicts: %s", conflict.c_str());
                ImGui::SameLine();
                if (ImGui::Button("Remove conflict"))
                    session_->edit("Remove package conflict", [&](Document &d) {
                        auto values = d.authoring.at("packageConflicts").get<std::vector<std::string>>();
                        std::erase(values, conflict);
                        d.authoring["packageConflicts"] = values;
                    });
            }
        }
    }
    if (session_ && ImGui::Button("Export reviewed complete package")) {
        snapshotEditors();
        const auto dest = path(packagePath_.data());
        launch("Export complete package", [this, dest](const Operation &op) {
            auto p = packageProjection(session_->document());
            exportPackage(session_->vault(), p, dest, op);
        });
    }
    if (!session_ && ImGui::Button("Import package into new private project")) {
        const auto source = path(packagePath_.data()), dest = path(projectPath_.data());
        launch("Import complete package", [this, source, dest](const Operation &op) {
            session_ = importPackage(source, dest, {}, op);
            prepareEditorAssets(op);
            lastEditors_ = Json::object();
        });
    }
    if (ImGui::Button("Inspect package preflight")) {
        inspect(path(packagePath_.data()));
    }
    if (!registry_)
        return;
    const bool reviewed = reviewedPackage_ && reviewedRoot_ == path(packagePath_.data());
    if (reviewed) {
        const auto &p = *reviewedPackage_;
        std::uint64_t bytes{};
        for (const auto &[name, f] : p.project.files) {
            static_cast<void>(name);
            bytes += f.bytes;
        }
        ImGui::TextWrapped("Reviewed %s %s by %s | %zu files | %llu bytes | %s / %s %s", p.project.id.c_str(),
                           p.project.revision.c_str(), p.project.creator.c_str(), p.project.files.size(),
                           static_cast<unsigned long long>(bytes), p.project.target.system.c_str(),
                           p.project.target.backend.c_str(), p.project.target.backendVersion.c_str());
        ImGui::TextWrapped(
            "Install starts disabled. Integrity checks are not an ownership or authenticity guarantee.");
    }
    {
        DisabledScope disabled(!reviewed);
        if (ImGui::Button("Install disabled")) {
            installReviewed();
        }
        ImGui::SameLine();
        if (ImGui::Button("Upgrade matching installed package")) {
            upgradeReviewed();
        }
    }
    if (ImGui::Button("Refresh installed list"))
        registry_->refresh();
    ImGui::SameLine();
    if (ImGui::Button("Verify installed integrity"))
        launch("Verify installed packages",
               [this](const Operation &op) { preflight_ = registry_->validate(op); });
    for (const auto &[id, i] : registry_->snapshot().installed) {
        IdScope scope(id.c_str());
        ImGui::Separator();
        ImGui::Text("%s %s", id.c_str(), i.package.project.revision.c_str());
        ImGui::Text("%zu owned files; source projects, games and private saves are outside this registry",
                    i.package.project.files.size());
        if (ImGui::Button("Review conflicts if enabled"))
            reviewedConflicts_ = registry_->reviewEnable(id);
        bool enabled = i.enabled;
        if (ImGui::Checkbox("Enabled", &enabled)) {
            setPackageEnabled(id, enabled);
        }
        int order = i.order;
        if (ImGui::InputInt("Explicit load order", &order)) {
            setPackageOrder(id, order);
        }
        for (const auto &dep : i.package.requiresPackages)
            ImGui::BulletText("Requires %s %s%s", dep.id.c_str(), dep.version.c_str(),
                              dep.optional ? " (optional)" : "");
        if (ImGui::Button("Rollback retained version")) {
            rollbackPackage(id);
        }
        ImGui::SameLine();
        if (ImGui::Button("Uninstall (preserve projects and shared objects)")) {
            uninstallPackage(id);
        }
    }
    for (const auto &c : registry_->conflicts())
        ImGui::BulletText("%s: %s %s < %s %s | winner %s | fallback %s%s", c.resource.c_str(),
                          c.lower.c_str(), c.lowerVersion.c_str(), c.higher.c_str(), c.higherVersion.c_str(),
                          c.winner.c_str(), c.fallback.c_str(), c.blocked ? " BLOCKED" : "");
    for (const auto &c : reviewedConflicts_)
        ImGui::BulletText("Prospective %s: %s %s / %s %s | winner %s | fallback %s%s", c.resource.c_str(),
                          c.lower.c_str(), c.lowerVersion.c_str(), c.higher.c_str(), c.higherVersion.c_str(),
                          c.winner.c_str(), c.fallback.c_str(), c.blocked ? " BLOCKED" : "");
    if (target_ && activate && ImGui::Button("Apply enabled packages to presentation"))
        registryOperation("Prepare installed presentation", PackageChange{});
    if (original && ImGui::Button("Original presentation"))
        originalRequested_ = true;
}
void ProjectWorkspace::draw() {
    // Navigation belongs to this authoring window. Enabling it globally makes
    // ImGui capture gameplay keys while the project workspace is closed.
    if (visible && !ui::applicationUiEnabled())
        ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    else if(!ui::applicationUiEnabled())
        ImGui::GetIO().ConfigFlags &= ~ImGuiConfigFlags_NavEnableKeyboard;
    if (!visible)
        return;
    const auto display = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowSize({std::min(1100.F, display.x - 32), std::min(900.F, display.y - 64)},
                             ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Project and Packages", &visible)) {
        ImGui::SetWindowFontScale(textScale_);
        ImGui::SetNextItemWidth(180);
        ImGui::SliderFloat("Workspace text size", &textScale_, 1, 3, "%.1f");
        ImGui::TextWrapped("Project recovery preserves authoring documents and renderer assets. It never "
                           "saves or restores native game execution.");
        if (!message_.empty())
            ImGui::TextWrapped("%s", message_.c_str());
        if (busy()) {
            std::string phase;
            {
                std::lock_guard lock(phaseMutex_);
                phase = phase_;
            }
            ImGui::Text("%s: %s", operation_.c_str(), phase.c_str());
            if (total_ > 0)
                ImGui::ProgressBar(float(progress_) / float(total_));
            DisabledScope cancelDisabled(transaction_ && transaction_->committed());
            if (ImGui::Button("Cancel operation"))
                cancelOperation();
        } else if (storageEnabled_)
            try {
                if (TabBarScope tabs("Project package tabs"); tabs.open) {
                    if (TabScope tab("Project", requestedTab_ == 0); tab.open) {
                        projectPanel();
                    }
                    if (TabScope tab("Packages", requestedTab_ == 1); tab.open) {
                        packagePanel();
                    }
                    if (TabScope tab("Preflight and diagnostics", requestedTab_ == 2); tab.open) {
                        for (const auto &f : preflight_.findings)
                            ImGui::BulletText("%s | %s | %s", f.status.c_str(), f.component.c_str(),
                                              f.message.c_str());
                        if (ImGui::Button("Export privacy-safe operation report")) {
                            const auto events = analysis::readLocalJson(privateRoot_ / "operations.json");
                            analysis::writeLocalJson(privateRoot_, "operations-redacted.json", events);
                            message_ = "Exported operation names/results/times only. No paths, media, drafts "
                                       "or native data.";
                        }
                    }
                    requestedTab_ = -1;
                }
            } catch (const std::exception &e) {
                message_ = e.what();
                diagnostics("Workspace operation", false);
            }
    }
    ImGui::End();
}
void ProjectWorkspace::createProject(const Path &p, Document d) {
    if (busy() || session_)
        throw std::runtime_error("Close the current project before creating another");
    if (d.authoring.empty())
        for (const auto &e : editors_)
            d.authoring[e.id] = e.snapshot();
    launch("Create project", [this, p, d = std::move(d)](const Operation &) {
        session_ = Session::create(p, d);
        lastEditors_ = d.authoring;
        analysis::writeLocalJson(privateRoot_, "recent-project.json", Json{{"path", utf8(p)}}.dump());
    });
}
void ProjectWorkspace::openProject(const Path &p) {
    if (busy() || session_)
        throw std::runtime_error("Close the current project before opening another");
    projectOpenSucceeded_=false;
    launch("Open project", [this, p](const Operation &op) {
        session_ = Session::open(p, {}, op);
        prepareEditorAssets(op);
        restoreRequested_ = true;
        lastEditors_ = Json::object();
        analysis::writeLocalJson(privateRoot_, "recent-project.json", Json{{"path", utf8(p)}}.dump());
        projectOpenSucceeded_=true; // Read by the owner only after the future completes.
    });
}
void ProjectWorkspace::saveProject() {
    if (busy() || !session_)
        throw std::runtime_error("Open a project before saving");
    snapshotEditors();
    launch("Save project", [this](const Operation &op) { session_->save(op); });
}
void ProjectWorkspace::configureAutosave(bool enabled,int intervalSeconds,int idleSeconds){
    if(busy()||!session_)throw std::runtime_error("Wait for the active project operation");
    autosaveSeconds_=std::clamp(intervalSeconds,1,86400);idleSeconds_=std::clamp(idleSeconds,0,3600);autosaveEnabled_=enabled;
    session_->autosavePolicy(enabled,std::chrono::seconds(autosaveSeconds_),std::chrono::seconds(idleSeconds_));
    nextAutosave_=std::chrono::steady_clock::now()+std::chrono::seconds(autosaveSeconds_);
}
void ProjectWorkspace::recoverProject(std::string revision){
    if(busy()||!session_)throw std::runtime_error("Wait for the active project operation");
    launch("Recover project checkpoint",[this,revision=std::move(revision)](const Operation& op){
        session_->recover(revision);
        try{prepareEditorAssets(op);restoreRequested_=true;}catch(...){session_->undo();throw;}
    });
}
void ProjectWorkspace::undoProject() {
    if (busy() || !session_)
        throw std::runtime_error("Wait for the project operation");
    const auto before = lastEditors_;
    session_->undo();
    try {
        restoreEditors(before);
    } catch (...) {
        session_->redo();
        throw;
    }
}
void ProjectWorkspace::redoProject() {
    if (busy() || !session_)
        throw std::runtime_error("Wait for the project operation");
    const auto before = lastEditors_;
    session_->redo();
    try {
        restoreEditors(before);
    } catch (...) {
        session_->undo();
        throw;
    }
}
void ProjectWorkspace::closeProject(Close choice) {
    if (choice == Close::cancel) {
        closeRequested_ = quitRequested_ = false;
        return;
    }
    if (busy() || !session_)
        throw std::runtime_error("Wait for the active project operation");
    if (choice == Close::save)
        snapshotEditors();
    launch("Close project", [this, choice](const Operation &op) {
        session_->close(choice, op);
        session_.reset();
        closeRequested_ = false;
        lastEditors_ = baselineEditors_ = Json::object();
        displayedProject_.clear();
        analysis::writeLocalJson(privateRoot_, "recent-project.json", Json{{"path", ""}}.dump());
    });
}
void ProjectWorkspace::installReviewed() {
    if (busy() || !registry_ || !reviewedPackage_ || reviewedRoot_ != path(packagePath_.data()))
        throw std::runtime_error("Inspect and review this package before installing");
    const auto source = reviewedRoot_;
    const auto expected = sha256(Json(*reviewedPackage_).dump());
    registryOperation("Install package", PackageChange{PackageAction::install, source, {}, expected}, false);
}
void ProjectWorkspace::upgradeReviewed() {
    if (busy() || !registry_ || !reviewedPackage_ || reviewedRoot_ != path(packagePath_.data()))
        throw std::runtime_error("Inspect and review this update before upgrading");
    const auto source = reviewedRoot_;
    const auto expected = sha256(Json(*reviewedPackage_).dump());
    const auto found = registry_->snapshot().installed.find(reviewedPackage_->project.id);
    if (found == registry_->snapshot().installed.end())
        throw std::runtime_error("Install a package with this ID before upgrading it");
    const bool refresh = found->second.enabled;
    registryOperation("Upgrade package", PackageChange{PackageAction::upgrade, source, {}, expected},
                      refresh);
}
void ProjectWorkspace::setPackageEnabled(std::string id, bool enabled) {
    registryOperation("Change enabled package",
                      PackageChange{PackageAction::enabled, {}, std::move(id), {}, enabled});
}
void ProjectWorkspace::setPackageOrder(std::string id, int order) {
    if (busy() || !registry_)
        throw std::runtime_error("Wait for package storage");
    const bool refresh = registry_->snapshot().installed.at(id).enabled;
    registryOperation("Change load order",
                      PackageChange{PackageAction::order, {}, std::move(id), {}, false, order}, refresh);
}
void ProjectWorkspace::rollbackPackage(std::string id) {
    if (busy() || !registry_)
        throw std::runtime_error("Wait for package storage");
    const bool refresh = registry_->snapshot().installed.at(id).enabled;
    registryOperation("Rollback package", PackageChange{PackageAction::rollback, {}, std::move(id)}, refresh);
}
void ProjectWorkspace::uninstallPackage(std::string id) {
    if (busy() || !registry_)
        throw std::runtime_error("Wait for package storage");
    const bool refresh = registry_->snapshot().installed.at(id).enabled;
    registryOperation("Uninstall package", PackageChange{PackageAction::uninstall, {}, std::move(id)},
                      refresh);
}
void ProjectWorkspace::inspect(const Path &source) {
    text(packagePath_, utf8(source));
    launch("Inspect package", [this, source](const Operation &op) {
        auto p = inspectPackage(source, {}, op);
        preflight_ = preflight(p.project, source, true, {}, op);
        reviewedPackage_ = std::move(p);
        reviewedRoot_ = source;
    });
}
} // namespace mrr
