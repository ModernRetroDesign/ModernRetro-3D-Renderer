// SPDX-License-Identifier: MIT
#include "ProjectIo.hpp"
#include <ModernRetro3dRenderer/ProfileExchange.hpp>
#include <algorithm>
#include <set>

namespace mrr::project {

void validate(const Document &d, const Limits &l) {
    demand(l.files > 0 && l.files <= 16384 && l.documentBytes > 0 && l.documentBytes <= 16 * 1024 * 1024 &&
               l.fileBytes > 0 && l.fileBytes <= 2ULL * 1024 * 1024 * 1024 && l.totalBytes >= l.fileBytes &&
               l.totalBytes <= 8ULL * 1024 * 1024 * 1024,
           "configured project/package bounds exceed hard limits");
    demand(d.schema == 1, "unsupported project schema");
    identifier(d.id);
    semanticVersion(d.revision);
    demand(!d.name.empty() && d.name.size() <= 256 && !d.creator.empty() && d.creator.size() <= 256,
           "project metadata");
    identifier(d.target.system);
    identifier(d.target.backend);
    demand(!d.target.backendVersion.empty() && d.target.backendVersion.size() <= 96 &&
               d.target.backendCommit.size() <= 64,
           "backend identity");
    demand(!d.target.sha256.empty() && d.target.sha256.size() <= 64, "explicit game identities required");
    std::set<std::string> hashes;
    for (const auto &h : d.target.sha256)
        demand(digest(h) && hashes.insert(h).second, "invalid/duplicate content identity");
    demand(d.modes.size() <= 16 && d.files.size() <= l.files && d.components.size() <= 256,
           "project cardinality limit");
    std::uint64_t total{};
    std::set<std::string> pathAliases;
    std::map<std::string, std::string> pathPrefixes;
    for (const auto &[path, f] : d.files) {
        safeRelative(path);
        auto key = path;
        for (auto &c : key)
            if (c >= 'A' && c <= 'Z')
                c = char(c - 'A' + 'a');
        demand(pathAliases.insert(key).second, "case-aliasing files rejected");
        for (std::size_t end = path.find('/'); end != std::string::npos; end = path.find('/', end + 1)) {
            const auto folded = key.substr(0, end), spelling = path.substr(0, end);
            const auto [it, inserted] = pathPrefixes.emplace(folded, spelling);
            demand(inserted || it->second == spelling, "case-aliasing directories rejected");
        }
        demand(digest(f.sha256) && f.bytes <= l.fileBytes && f.bytes <= l.totalBytes - total,
               "asset digest/size budget");
        total += f.bytes;
        demand(f.rights.creator.size() <= 1024 && f.rights.license.size() <= 1024 &&
                   f.rights.source.size() <= 4096 && f.rights.attribution.size() <= 4096 &&
                   f.rights.derivatives.size() <= 64,
               "rights metadata budget");
    }
    for (const auto &[prefix, spelling] : pathPrefixes) {
        static_cast<void>(spelling);
        demand(!pathAliases.contains(prefix), "file/directory collision rejected");
    }
    std::map<std::string, const Component *> ids;
    const std::set<std::string> kinds{"decoder",        "game",   "visual", "character", "material",
                                      "environment",    "ui",     "audio",  "cinematic", "art",
                                      "reconstruction", "wizard", "rules",  "metadata"};
    for (const auto &c : d.components) {
        identifier(c.id);
        demand(ids.emplace(c.id, &c).second && kinds.contains(c.kind), "duplicate/unknown component");
        if (!c.document.empty())
            safeRelative(c.document);
        demand(c.files.size() <= l.files && c.requiresComponents.size() <= 256 && c.claims.size() <= 4096,
               "component cardinality");
        std::set<std::string> seen;
        for (const auto &p : c.files) {
            safeRelative(p);
            demand(seen.insert(p).second, "duplicate component file");
        }
        std::set<std::string> claims;
        for (const auto &claim : c.claims)
            demand(!claim.empty() && claim.size() <= 240 && claims.insert(claim).second &&
                       claim.find_first_of("\\\r\n\t") == std::string::npos,
                   "invalid claim");
    }
    std::set<std::string> visiting, visited;
    std::function<void(const Component &)> visit = [&](const Component &c) {
        if (visited.contains(c.id))
            return;
        demand(visiting.insert(c.id).second, "component dependency cycle");
        for (const auto &id : c.requiresComponents) {
            identifier(id);
            if (ids.contains(id))
                visit(*ids.at(id));
        }
        visiting.erase(c.id);
        visited.insert(c.id);
    };
    for (const auto &c : d.components)
        visit(c);
    demand(d.authoring.is_object() && Json(d).dump().size() <= l.documentBytes, "project document budget");
}
Vault::Vault(Path root, Limits limits)
    : root_(std::filesystem::absolute(root).lexically_normal()), limits_(limits) {
    safeRoot(root_);
    demand(limits_.history > 0 && limits_.history <= 1024 && limits_.autosaves > 0 && limits_.autosaves <= 64,
           "history limits");
}
File Vault::put(std::string_view bytes, Rights rights, const Operation &op) {
    demand(bytes.size() <= limits_.fileBytes, "asset budget");
    File f{sha256(bytes), bytes.size(), std::move(rights)};
    auto p = confined(root_, "blobs/" + f.sha256, true);
    if (std::filesystem::exists(p)) {
        verify(f, op);
        return f;
    }
    auto stage = confined(root_, "blobs/pending-" + token(), true);
    writeNew(stage, bytes);
    op.check("asset-staged");
    demand(fileSha256(stage, limits_.fileBytes, op) == f.sha256, "staged hash mismatch");
    publishNewFile(stage, p);
    durableFile(p);
    recordOwnership(f);
    op.check("asset-published");
    return f;
}
File Vault::import(const Path &source, Rights rights, const Operation &op) {
    const auto h = fileSha256(source, limits_.fileBytes, op);
    File f{h, std::filesystem::file_size(source), std::move(rights)};
    const auto p = confined(root_, "blobs/" + h, true);
    if (std::filesystem::exists(p)) {
        verify(f, op);
        return f;
    }
    const auto stage = confined(root_, "blobs/pending-" + token(), true);
    copyNew(source, stage, limits_.fileBytes, op);
    op.check("asset-staged");
    demand(fileSha256(stage, limits_.fileBytes, op) == h && std::filesystem::file_size(stage) == f.bytes,
           "source changed during import");
    publishNewFile(stage, p);
    durableFile(p);
    recordOwnership(f);
    op.check("asset-published");
    return f;
}
Path Vault::blob(const File &f) const {
    demand(digest(f.sha256), "invalid blob identity");
    return confined(root_, "blobs/" + f.sha256);
}
void Vault::verify(const File &f, const Operation &op) const {
    const auto p = blob(f);
    demand(std::filesystem::file_size(p) == f.bytes && fileSha256(p, limits_.fileBytes, op) == f.sha256,
           "missing or modified asset");
}
void Vault::recordOwnership(const File &file) {
    const auto relative = "ownership/" + file.sha256 + ".json";
    const auto marker = confined(root_, relative, true);
    if (!std::filesystem::exists(marker))
        atomicJson(root_, relative,
                   {{"format", "mrr-owned-blob"},
                    {"version", 1},
                    {"sha256", file.sha256},
                    {"bytes", file.bytes},
                    {"fileIdentity", fileIdentity(blob(file))}});
}
bool Vault::owns(const File &file) const {
    try {
        const auto path = confined(root_, "ownership/" + file.sha256 + ".json");
        if (!std::filesystem::exists(path))
            return false;
        const auto j = Json::parse(readFile(path, 4096));
        return j == Json{{"format", "mrr-owned-blob"},
                         {"version", 1},
                         {"sha256", file.sha256},
                         {"bytes", file.bytes},
                         {"fileIdentity", fileIdentity(blob(file))}};
    } catch (const std::exception &) {
        return false;
    }
}
std::string Vault::commit(const Document &d, const Operation &op) {
    validate(d, limits_);
    unsigned n{};
    for (const auto &[path, f] : d.files) {
        static_cast<void>(path);
        op.check("dependency-validation", n++, unsigned(d.files.size()));
        verify(f, op);
    }
    const auto bytes = Json(d).dump();
    const auto id = sha256(bytes);
    auto p = confined(root_, "revisions/" + id + ".json", true);
    if (std::filesystem::exists(p))
        demand(readFile(p, limits_.documentBytes) == bytes, "immutable revision was modified");
    else
        atomicJson(root_, "revisions/" + id + ".json", Json(d));
    op.check("revision-published");
    return id;
}
Document Vault::revision(std::string_view id) const {
    demand(digest(id), "invalid revision identity");
    const auto bytes =
        readFile(confined(root_, "revisions/" + std::string(id) + ".json"), limits_.documentBytes);
    demand(sha256(bytes) == id, "revision integrity failure");
    auto d = Json::parse(bytes).get<Document>();
    validate(d, limits_);
    return d;
}
void Vault::materialize(const Document &d, const Path &destination, const Operation &op) const {
    validate(d, limits_);
    safeRoot(destination.parent_path());
    demand(!std::filesystem::exists(destination), "destination already exists");
    const auto stage = destination.parent_path() / (".mrr-stage-" + token());
    demand(std::filesystem::create_directory(stage), "cannot stage project root");
    // A failed/interrupted staging directory is retained for diagnosis. Never
    // recursively remove a path that may have gained unknown user content.
    unsigned n{};
    for (const auto &[path, f] : d.files) {
        op.check("materialize", n++, unsigned(d.files.size()));
        verify(f, op);
        auto out = confined(stage, path, true);
        copyNew(blob(f), out, limits_.fileBytes, op);
        demand(fileSha256(out, limits_.fileBytes, op) == f.sha256, "materialized asset changed");
    }
    op.check("root-staged");
    authoring::publishNewRoot(stage, destination);
    op.check("root-published");
}
Session::Session(Path p, Limits l)
    : vault_(std::move(p), l), lease_(std::make_unique<Lease>(confined(vault_.root(), "writer.lock"))) {}
std::unique_ptr<Session> Session::create(const Path &p, Document d, Limits l) {
    validate(d, l);
    safeRoot(p.parent_path());
    demand(!std::filesystem::exists(p), "new project root exists");
    demand(std::filesystem::create_directory(p), "new project directory");
    auto s = std::unique_ptr<Session>(new Session(p, l));
    s->working_ = std::move(d);
    s->save();
    s->start();
    return s;
}
std::unique_ptr<Session> Session::open(const Path &p, Limits l, const Operation &op) {
    safeRoot(p);
    demand(std::filesystem::is_regular_file(confined(p, "head.json")),
           "directory is not a saved remaster project");
    auto s = std::unique_ptr<Session>(new Session(p, l));
    const auto head = Json::parse(readFile(confined(p, "head.json"), 4096));
    demand(head.at("schema") == 1, "project head schema");
    s->saved_ = head.at("revision");
    s->working_ = s->savedDocument_ = s->vault_.revision(s->saved_);
    s->start(op);
    return s;
}
void Session::start(const Operation &op) {
    unsigned inspected{};
    for (const auto &folder : {Path{}, Path("blobs"), Path("revisions")}) {
        const auto directory = folder.empty() ? vault_.root() : vault_.root() / folder;
        if (!std::filesystem::exists(directory))
            continue;
        safeRoot(directory);
        for (const auto &entry : std::filesystem::directory_iterator(directory)) {
            if (++inspected > vault_.limits().files * 4 + 1024) {
                recovery_.issues.push_back("Recovery staging scan reached its bound; unknown files retained");
                break;
            }
            const auto name = entry.path().filename().string();
            if (name.starts_with("pending-") || name.starts_with(".mrr-stage-") ||
                name.find(".tmp-") != std::string::npos)
                recovery_.issues.push_back(
                    "Interrupted publication staging found; uncommitted files retained for inspection");
            if (recovery_.issues.size() >= 32)
                break;
        }
    }
    const auto settings = confined(vault_.root(), "settings.json");
    if (std::filesystem::exists(settings)) {
        try {
            const auto j = Json::parse(readFile(settings, 4096));
            const bool enabled = j.at("autosave");
            const auto interval = std::chrono::seconds(j.at("interval").get<int>()),
                       idle = std::chrono::seconds(j.at("idle").get<int>());
            demand(interval >= std::chrono::seconds(1) && interval <= std::chrono::hours(24) &&
                       idle >= std::chrono::seconds(0) && idle <= std::chrono::hours(1),
                   "invalid autosave settings");
            autosaveEnabled_ = enabled;
            interval_ = interval;
            idle_ = idle;
        } catch (const std::exception &) {
            recovery_.issues.push_back("Invalid autosave settings; safe defaults retained");
        }
    }
    const auto marker = confined(vault_.root(), "session.json");
    if (std::filesystem::exists(marker)) {
        try {
            recovery_.interrupted = Json::parse(readFile(marker, 4096)).at("active").get<bool>();
        } catch (const std::exception &) {
            recovery_.issues.push_back("Invalid session record; saved revision preserved");
            recovery_.interrupted = true;
        }
    }
    recovery_.saved = saved_;
    const auto autos = confined(vault_.root(), "autosaves.json");
    if (std::filesystem::exists(autos)) {
        try {
            auto j = Json::parse(readFile(autos, 16384));
            demand(j.is_array() && j.size() <= vault_.limits().autosaves, "autosave index bounds");
            std::set<std::string> verified;
            for (const auto &v : j) {
                try {
                    op.check("recovery-candidate");
                    std::string id = v;
                    auto d = vault_.revision(id);
                    for (const auto &[path, f] : d.files) {
                        static_cast<void>(path);
                        if (verified.insert(f.sha256 + ":" + std::to_string(f.bytes)).second)
                            vault_.verify(f, op);
                    }
                    if (d != savedDocument_)
                        recovery_.candidates.push_back(id);
                } catch (const std::exception &) {
                    recovery_.issues.push_back("Invalid recovery candidate ignored");
                }
            }
        } catch (const std::exception &) {
            recovery_.issues.push_back("Invalid autosave index; saved revision preserved");
        }
    }
    atomicJson(vault_.root(), "session.json", {{"schema", 1}, {"active", true}, {"saved", saved_}});
}
Session::~Session() = default; // Explicit close records a clean shutdown; process death never does.
std::vector<std::string> Session::changedComponents() const {
    std::vector<std::string> changed;
    for (const auto &c : working_.components) {
        const auto old = std::ranges::find(savedDocument_.components, c.id, &Component::id);
        bool dirty = old == savedDocument_.components.end() || *old != c;
        for (const auto &path : c.files) {
            const auto now = working_.files.find(path), before = savedDocument_.files.find(path);
            if (now == working_.files.end() || before == savedDocument_.files.end() ||
                now->second != before->second)
                dirty = true;
        }
        if (dirty)
            changed.push_back(c.id);
    }
    for (const auto &[key, value] : working_.authoring.items())
        if (!savedDocument_.authoring.contains(key) || savedDocument_.authoring.at(key) != value)
            changed.push_back("editor:" + key);
    return changed;
}
void Session::checkHead() const {
    const auto p = confined(vault_.root(), "head.json");
    if (saved_.empty()) {
        demand(!std::filesystem::exists(p), "project was externally created");
        return;
    }
    demand(Json::parse(readFile(p, 4096)).at("revision") == saved_,
           "external saved-head conflict; reopen/Save As before overwriting");
}
void Session::edit(std::string label, const std::function<void(Document &)> &change) {
    demand(!closed_, "project closed");
    Document next = working_;
    change(next);
    validate(next, vault_.limits());
    if (next == working_)
        return;
    undo_.push_back(working_);
    if (undo_.size() > vault_.limits().history)
        undo_.erase(undo_.begin());
    working_ = std::move(next);
    redo_.clear();
    lastEdit_ = std::move(label);
    edited_ = std::chrono::steady_clock::now();
}
void Session::undo() {
    demand(!closed_ && !undo_.empty(), "nothing to undo");
    redo_.push_back(working_);
    working_ = std::move(undo_.back());
    undo_.pop_back();
    edited_ = std::chrono::steady_clock::now();
    lastEdit_ = "Undo";
}
void Session::redo() {
    demand(!closed_ && !redo_.empty(), "nothing to redo");
    undo_.push_back(working_);
    working_ = std::move(redo_.back());
    redo_.pop_back();
    edited_ = std::chrono::steady_clock::now();
    lastEdit_ = "Redo";
}
void Session::save(const Operation &op) {
    demand(!closed_, "project closed");
    checkHead();
    const auto revision = vault_.commit(working_, op);
    atomicJson(vault_.root(), "manual/" + revision + ".json", {{"schema", 1}, {"revision", revision}});
    op.check("before-head");
    checkHead();
    atomicJson(vault_.root(), "head.json", {{"schema", 1}, {"revision", revision}, {"previous", saved_}});
    saved_ = revision;
    savedDocument_ = working_;
    recovery_.saved = saved_;
    op.check("after-head");
}
std::unique_ptr<Session> Session::saveAs(const Path &p, const Operation &op) const {
    demand(!closed_, "project closed");
    Document empty = working_;
    empty.files.clear();
    empty.components.clear();
    auto out = create(p, empty, vault_.limits());
    for (const auto &[path, f] : working_.files) {
        static_cast<void>(path);
        vault_.verify(f, op);
        out->vault_.import(vault_.blob(f), f.rights, op);
    }
    out->working_ = working_;
    out->save(op);
    return out;
}
bool Session::close(Close how, const Operation &op) {
    if (how == Close::cancel)
        return false;
    if (how == Close::save)
        save(op);
    atomicJson(vault_.root(), "session.json", {{"schema", 1}, {"active", false}, {"saved", saved_}});
    if (how == Close::discard) {
        working_ = savedDocument_;
        undo_.clear();
        redo_.clear();
        discardRecovery();
    }
    closed_ = true;
    lease_.reset();
    return true;
}
void Session::autosave(const Operation &op) {
    demand(!closed_, "project closed");
    if (!autosaveEnabled_ || !dirty())
        return;
    checkHead();
    if (sha256(Json(working_).dump()) == lastAutosave_)
        return;
    const auto id = vault_.commit(working_, op);
    Json entries = Json::array();
    const auto p = confined(vault_.root(), "autosaves.json");
    if (std::filesystem::exists(p)) {
        entries = Json::parse(readFile(p, 16384));
        demand(entries.is_array() && entries.size() <= vault_.limits().autosaves, "invalid autosave index");
    }
    entries.erase(std::remove(entries.begin(), entries.end(), Json(id)), entries.end());
    entries.push_back(id);
    std::vector<std::string> obsolete;
    while (entries.size() > vault_.limits().autosaves) {
        obsolete.push_back(entries.front().get<std::string>());
        entries.erase(entries.begin());
    }
    op.check("before-autosave-head");
    atomicJson(vault_.root(), "autosaves.json", entries);
    lastAutosave_ = id;
    checkpoint_ = std::chrono::steady_clock::now();
    op.check("after-autosave-head");
    pruneAutosaves(obsolete, op);
}
void Session::pruneAutosaves(const std::vector<std::string> &obsolete, const Operation &op) {
    if (obsolete.empty())
        return;
    std::set<std::string> live;
    auto retain = [&](const Document &d) {
        for (const auto &[path, f] : d.files) {
            static_cast<void>(path);
            live.insert(f.sha256);
        }
    };
    retain(working_);
    retain(savedDocument_);
    for (const auto &d : undo_)
        retain(d);
    for (const auto &d : redo_)
        retain(d);
    const auto entries = Json::parse(readFile(confined(vault_.root(), "autosaves.json"), 16384));
    for (const auto &id : entries)
        retain(vault_.revision(id.get<std::string>()));
    const auto manual = vault_.root() / "manual";
    if (std::filesystem::exists(manual)) {
        safeRoot(manual);
        unsigned n{};
        for (const auto &entry : std::filesystem::directory_iterator(manual)) {
            op.check("autosave-retained-revisions");
            if (++n > 1024) {
                recovery_.issues.push_back(
                    "Autosave cleanup deferred: manual revision scan limit; no user content removed");
                return;
            }
            const auto stem = entry.path().stem().string();
            if (!digest(stem))
                continue;
            const auto marker =
                Json::parse(readFile(confined(vault_.root(), "manual/" + stem + ".json"), 4096));
            demand(marker.at("revision") == stem, "manual revision marker integrity; cleanup stopped");
            retain(vault_.revision(stem));
        }
    }
    std::vector<std::pair<std::string, Document>> removable;
    for (const auto &id : obsolete) {
        if (id == saved_ || std::filesystem::exists(confined(vault_.root(), "manual/" + id + ".json", true)))
            continue;
        removable.emplace_back(id, vault_.revision(id));
    }
    for (const auto &[id, d] : removable) {
        op.check("autosave-cleanup");
        removeOwnedFile(vault_.root(), "revisions/" + id + ".json");
        for (const auto &[path, f] : d.files) {
            static_cast<void>(path);
            if (live.contains(f.sha256) || !vault_.owns(f) || !std::filesystem::exists(vault_.blob(f)))
                continue;
            vault_.verify(f, op);
            removeOwnedFile(vault_.root(), "blobs/" + f.sha256);
        }
    }
    recovery_.candidates.erase(
        std::remove_if(recovery_.candidates.begin(), recovery_.candidates.end(),
                       [&](const auto &id) { return std::ranges::find(obsolete, id) != obsolete.end(); }),
        recovery_.candidates.end());
    op.check("autosave-cleanup-complete");
}
bool Session::tick(std::chrono::steady_clock::time_point now, const Operation &op) {
    if (autosaveEnabled_ && dirty() && now - checkpoint_ >= interval_ && now - edited_ >= idle_) {
        autosave(op);
        return true;
    }
    return false;
}
void Session::autosavePolicy(bool enabled, std::chrono::seconds interval, std::chrono::seconds idle) {
    demand(interval >= std::chrono::seconds(1) && interval <= std::chrono::hours(24) &&
               idle >= std::chrono::seconds(0) && idle <= std::chrono::hours(1),
           "autosave policy bounds");
    autosaveEnabled_ = enabled;
    interval_ = interval;
    idle_ = idle;
    atomicJson(vault_.root(), "settings.json",
               {{"autosave", enabled}, {"interval", interval.count()}, {"idle", idle.count()}});
}
void Session::recover(std::string_view id) {
    demand(std::ranges::find(recovery_.candidates, id) != recovery_.candidates.end(),
           "not a valid recovery candidate");
    auto d = vault_.revision(id);
    for (const auto &[path, f] : d.files) {
        static_cast<void>(path);
        vault_.verify(f);
    }
    edit("Recover private autosave", [&](Document &next) { next = std::move(d); });
}
void Session::discardRecovery() {
    std::vector<std::string> previous;
    const auto file = confined(vault_.root(), "autosaves.json");
    if (std::filesystem::exists(file))
        try {
            auto j = Json::parse(readFile(file, 16384));
            if (j.is_array() && j.size() <= 64)
                for (const auto &id : j)
                    if (id.is_string() && digest(id.get<std::string>()))
                        previous.push_back(id.get<std::string>());
        } catch (
            const std::exception &) { /* Corrupt records are retained, never used as deletion authority. */
        }
    atomicJson(vault_.root(), "autosaves.json", Json::array());
    try {
        pruneAutosaves(previous, {});
    } catch (const std::exception &) {
        recovery_.issues.push_back("Candidate index discarded; unverified cleanup records retained safely");
    }
    recovery_.candidates.clear();
    lastAutosave_.clear();
}
std::vector<std::string> Session::compareRecovery(std::string_view id) const {
    const auto d = vault_.revision(id);
    const auto diff = Json::diff(Json(savedDocument_), Json(d));
    std::vector<std::string> out;
    for (const auto &j : diff)
        out.push_back(j.at("op").get<std::string>() + " " + j.at("path").get<std::string>());
    return out;
}
} // namespace mrr::project
