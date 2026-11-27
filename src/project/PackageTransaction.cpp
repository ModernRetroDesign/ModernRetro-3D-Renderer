// SPDX-License-Identifier: MIT
#include "../analysis/AnalysisJson.hpp"
#include "ProjectIo.hpp"
#include <ModernRetro3dRenderer/RemasterPackage.hpp>
#include <algorithm>
#include <array>
#include <set>

namespace mrr::project {
namespace {
std::array<unsigned, 3> version(const std::string &text) {
    semanticVersion(text);
    std::array<unsigned, 3> values{};
    std::size_t offset{};
    for (auto &v : values) {
        const auto dot = text.find('.', offset);
        v = unsigned(std::stoul(text.substr(offset, dot - offset)));
        offset = dot == text.npos ? text.size() : dot + 1;
    }
    return values;
}
} // namespace
const PreparedView *PackageTransaction::view(const Target &target) const {
    const auto it = views_.find(sha256(Json(target).dump()));
    return it == views_.end() ? nullptr : &it->second;
}
void Registry::journal(const PackageTransaction &transaction, std::string_view phase) {
    Json views = Json::object();
    for (const auto &[key, view] : transaction.views_)
        views[key] = view.root.filename().string();
    atomicJson(vault_.root(), "transactions/" + transaction.id_ + ".json",
               {{"format", "mrr-package-transaction"},
                {"version", 1},
                {"phase", phase},
                {"expected", transaction.expectedHead_},
                {"candidate", transaction.fingerprint_},
                {"views", views}});
}
std::map<std::string, File> Registry::retainedFiles(const RegistrySnapshot &snapshot,
                                                    const Operation &op) const {
    std::map<std::string, File> files;
    for (const auto &[id, entry] : snapshot.installed) {
        for (const auto &[path, file] : entry.package.project.files) {
            static_cast<void>(path);
            files[file.sha256] = file;
        }
        for (const auto &revision : entry.previous) {
            op.check("retained-package-references");
            demand(digest(revision), "invalid retained registry identity");
            const auto bytes = readFile(confined(vault_.root(), "registry/" + revision + ".json"),
                                        vault_.limits().documentBytes);
            demand(sha256(bytes) == revision, "retained registry integrity");
            const auto old = analysis::detail::parseJson(bytes, vault_.limits().documentBytes, 500000)
                                 .get<RegistrySnapshot>();
            const auto found = old.installed.find(id);
            demand(found != old.installed.end(), "retained package identity missing");
            for (const auto &[path, file] : found->second.package.project.files) {
                static_cast<void>(path);
                files[file.sha256] = file;
            }
        }
    }
    return files;
}
std::unique_ptr<PackageTransaction> Registry::stage(const PackageChange &change, const Operation &op) {
    auto transaction = std::unique_ptr<PackageTransaction>(new PackageTransaction);
    auto &t = *transaction;
    t.owner_ = vault_.root();
    t.expectedHead_ = head_;
    t.before_ = current_;
    t.next_ = current_;
    t.next_.activeView.clear();
    t.id_ = token();
    std::optional<Package> incoming;
    if (change.action == PackageAction::install || change.action == PackageAction::upgrade) {
        incoming = inspectPackage(change.source, vault_.limits(), op);
        demand(change.reviewedManifest.empty() || sha256(Json(*incoming).dump()) == change.reviewedManifest,
               "Package changed after review; inspect again");
    }
    const auto id = incoming ? incoming->project.id : change.id;
    if (change.action == PackageAction::install) {
        demand(!t.next_.installed.contains(id), "Package already installed; use Upgrade");
        t.next_.installed[id] = {*incoming,      sha256(Json(*incoming).dump()), token(),
                                 change.enabled, int(t.next_.installed.size()),  {}};
    } else if (change.action != PackageAction::apply) {
        demand(t.next_.installed.contains(id), "No installed package with this ID");
        auto &entry = t.next_.installed.at(id);
        switch (change.action) {
        case PackageAction::upgrade:
            demand(entry.package.project.target == incoming->project.target &&
                       version(incoming->project.revision) > version(entry.package.project.revision),
                   "Upgrade requires the same target and a newer version");
            entry.previous.push_back(head_);
            while (entry.previous.size() > 8)
                entry.previous.erase(entry.previous.begin());
            entry.package = *incoming;
            entry.manifestSha256 = sha256(Json(*incoming).dump());
            entry.installedAt = token();
            break;
        case PackageAction::enabled:
            entry.enabled = change.enabled;
            break;
        case PackageAction::order:
            demand(change.order >= -100000 && change.order <= 100000, "Load order outside its bounds");
            entry.order = change.order;
            break;
        case PackageAction::rollback: {
            demand(!entry.previous.empty(), "No retained version to restore");
            const auto revision = entry.previous.back();
            const auto bytes = readFile(confined(vault_.root(), "registry/" + revision + ".json"),
                                        vault_.limits().documentBytes);
            demand(sha256(bytes) == revision, "Rollback integrity failed");
            auto old = analysis::detail::parseJson(bytes, vault_.limits().documentBytes, 500000)
                           .get<RegistrySnapshot>()
                           .installed.at(id);
            demand(old.package.project.target == entry.package.project.target, "Rollback target mismatch");
            entry.previous.pop_back();
            old.previous = entry.previous;
            old.order = entry.order;
            old.enabled = entry.enabled;
            entry = std::move(old);
            break;
        }
        case PackageAction::uninstall:
            t.next_.installed.erase(id);
            break;
        default:
            demand(false, "Unsupported package operation");
        }
    }
    validateDependencies(t.next_);
    const auto metadata = Json(t.next_).dump();
    demand(metadata.size() <= vault_.limits().documentBytes && t.next_.installed.size() <= 256,
           "Registry metadata exceeds bounds");
    t.fingerprint_ = sha256(metadata);
    op.check("transaction-preflight");
    if (incoming)
        for (const auto &[path, file] : incoming->project.files) {
            op.check("transaction-copy");
            const auto copied = vault_.import(confined(change.source, path), file.rights, op);
            demand(copied == file, "Incoming package changed during staging");
        }
    // Protect retained/shared versions, and reject damaged rollback payloads
    // before a candidate can become authoritative.
    for (const auto &[hash, file] : retainedFiles(t.next_, op)) {
        static_cast<void>(hash);
        vault_.verify(file, op);
    }
    std::map<std::string, Target> targets;
    for (const auto &[key, entry] : t.next_.installed) {
        static_cast<void>(key);
        if (entry.enabled)
            targets.emplace(sha256(Json(entry.package.project.target).dump()), entry.package.project.target);
    }
    // An empty enabled set still has a validated Original view for the changed
    // target, allowing a final disable/uninstall to be staged before publication.
    for (const auto &[key, entry] : t.before_.installed) {
        static_cast<void>(key);
        if (entry.enabled)
            targets.emplace(sha256(Json(entry.package.project.target).dump()), entry.package.project.target);
    }
    for (const auto &[key, target] : targets) {
        auto document = compose(t.next_, target);
        auto root = stageView(document, op);
        auto report = preflight(document, root, false, vault_.limits(), op);
        demand(report.ok(), "Proposed presentation preflight failed");
        for (auto &component : document.components)
            if (!component.required)
                for (const auto &finding : report.findings)
                    if (finding.component == component.id &&
                        (finding.status == "MISSING_DEPENDENCY" || finding.status == "INCOMPATIBLE"))
                        component.enabled = false;
        bool changed = true;
        while (changed) {
            changed = false;
            for (auto &component : document.components)
                if (component.enabled && !component.required)
                    for (const auto &dependency : component.requiresComponents) {
                        const auto other = std::ranges::find(document.components, dependency, &Component::id);
                        if (other == document.components.end() || !other->enabled) {
                            component.enabled = false;
                            changed = true;
                            break;
                        }
                    }
        }
        t.views_.emplace(key, PreparedView{root, std::move(document), std::move(report)});
    }
    journal(t, "prepared");
    op.check("transaction-prepared");
    return transaction;
}
void Registry::commit(PackageTransaction &t, const Operation &op) {
    demand(t.owner_ == vault_.root() && !t.committed_,
           "Transaction belongs to another registry or is already committed");
    demand(t.expectedHead_ == head_ && sha256(Json(t.next_).dump()) == t.fingerprint_,
           "Stale or altered transaction");
    for (const auto &[hash, file] : retainedFiles(t.next_, op)) {
        static_cast<void>(hash);
        vault_.verify(file, op);
    }
    for (const auto &[key, view] : t.views_) {
        static_cast<void>(key);
        for (const auto &[path, file] : view.document.files)
            demand(fileSha256(confined(view.root, path), vault_.limits().fileBytes, op) == file.sha256,
                   "Prepared presentation changed before commit");
    }
    op.check("before-transaction-head");
    const auto hp = confined(vault_.root(), "registry-head.json");
    if (head_.empty())
        demand(!std::filesystem::exists(hp), "External registry conflict");
    else
        demand(Json::parse(readFile(hp, 4096)).at("revision") == head_, "External registry conflict");
    if (t.fingerprint_ != head_) {
        const auto path = confined(vault_.root(), "registry/" + t.fingerprint_ + ".json", true);
        if (!std::filesystem::exists(path))
            atomicJson(vault_.root(), "registry/" + t.fingerprint_ + ".json", Json(t.next_));
        else
            demand(readFile(path, vault_.limits().documentBytes) == Json(t.next_).dump(),
                   "Registry revision modified");
        op.check("transaction-registry-staged");
        atomicJson(vault_.root(), "registry-head.json",
                   {{"schema", 1}, {"revision", t.fingerprint_}, {"previous", head_}});
    }
    current_ = t.next_;
    head_ = t.fingerprint_;
    t.committed_ = true;
    // A failure after this point is a committed operation requiring completion,
    // not permission to keep the old renderer while claiming a rollback.
    op.check("after-transaction-head");
    journal(t, "committed");
}
void Registry::acknowledge(PackageTransaction &t, const Target &target, const Operation &op) {
    demand(t.owner_ == vault_.root() && t.committed_ && head_ == t.fingerprint_,
           "Activation acknowledgement is stale");
    const auto *view = t.view(target);
    if (view) {
        atomicJson(vault_.root(), "activation.json",
                   {{"schema", 1}, {"registry", head_}, {"view", view->root.filename().string()}});
        current_.activeView = view->root.filename().string();
    }
    journal(t, "active");
    op.check("transaction-active");
}
void Registry::cleanup(PackageTransaction &t, const Operation &op) {
    demand(t.owner_ == vault_.root() && t.committed_ && head_ == t.fingerprint_,
           "Cleanup requires the committed current transaction");
    const auto before = retainedFiles(t.before_, op), after = retainedFiles(t.next_, op);
    for (const auto &[hash, file] : before) {
        if (after.contains(hash) || !vault_.owns(file) || !std::filesystem::exists(vault_.blob(file)))
            continue;
        op.check("transaction-cleanup");
        vault_.verify(file, op);
        removeOwnedFile(vault_.root(), "blobs/" + hash);
    }
    const auto markers = confined(vault_.root(), "owned-views", true);
    std::set<std::string> live;
    for (const auto &[key, view] : t.views_) {
        static_cast<void>(key);
        live.insert(view.root.filename().string());
    }
    unsigned count{};
    if (std::filesystem::exists(markers))
        for (const auto &entry : std::filesystem::directory_iterator(markers)) {
            if (++count > 1024)
                break;
            op.check("transaction-view-cleanup");
            const auto id = entry.path().stem().string();
            if (!digest(id) || live.contains(id))
                continue;
            try {
                const auto j = Json::parse(readFile(entry.path(), vault_.limits().documentBytes));
                demand(j.at("format") == "mrr-owned-view" && j.at("version") == 1,
                       "Unknown view ownership marker");
                const auto document = j.at("document").get<Document>();
                demand(sha256(Json(document).dump()) == id, "View ownership integrity");
                const auto root = confined(vault_.root(), "views/" + id);
                // Validate every known member before deleting any. Added user files
                // are never recursively removed and keep their containing directory.
                for (const auto &[path, file] : document.files) {
                    const auto source = confined(root, path);
                    demand(fileIdentity(source) == j.at("files").at(path).at("identity").get<std::string>() &&
                               fileSha256(source, vault_.limits().fileBytes, op) == file.sha256,
                           "View member changed; preserve it");
                }
                std::set<Path, std::greater<Path>> directories;
                for (const auto &[path, file] : document.files) {
                    static_cast<void>(file);
                    removeOwnedFile(root, path);
                    auto parent = confined(root, path).parent_path();
                    while (parent != root) {
                        directories.insert(parent);
                        parent = parent.parent_path();
                    }
                }
                std::error_code error;
                for (const auto &directory : directories)
                    std::filesystem::remove(directory, error);
                std::filesystem::remove(root, error);
                removeOwnedFile(vault_.root(), "owned-views/" + id + ".json");
            } catch (const std::exception
                         &) { /* Changed or unknown cache content remains private and untouched. */
            }
        }
    journal(t, "complete");
    op.check("transaction-cleanup-complete");
}
} // namespace mrr::project
