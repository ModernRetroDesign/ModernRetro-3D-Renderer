// SPDX-License-Identifier: MIT
#include "../analysis/AnalysisJson.hpp"
#include "ProjectIo.hpp"
#include "ProjectLicense.hpp"
#include <ModernRetro3dRenderer/ProfileExchange.hpp>
#include <ModernRetro3dRenderer/RemasterPackage.hpp>
#include <algorithm>
#include <array>
#include <set>

namespace mrr::project {
Package packageProjection(const Document &document) {
    Package p;
    p.project = document;
    // Captures, screenshots and their review history are private project content.
    // They remain in immutable revisions/autosaves but are never package payloads.
    std::erase_if(p.project.files, [](const auto& entry) { return entry.first.starts_with("private/offline/"); });
    std::erase_if(p.project.components, [](const auto& component) { return component.id == "offline-workspace"; });
    for(const auto& c:p.project.components) {
        demand(!c.document.starts_with("private/offline/") &&
               std::ranges::none_of(c.files,[](const auto& path){return path.starts_with("private/offline/");}) &&
               std::ranges::find(c.requiresComponents,std::string("offline-workspace"))==c.requiresComponents.end(),
               "public component depends on private captured-scene data");
    }
    if (document.authoring.contains("packageDependencies"))
        p.requiresPackages = document.authoring.at("packageDependencies").get<std::vector<Dependency>>();
    if (document.authoring.contains("packageConflicts"))
        p.conflicts = document.authoring.at("packageConflicts").get<std::vector<std::string>>();
    p.limitations = document.authoring.value("packageLimitations", std::string{});
    if (document.authoring.contains("packageNotices"))
        for (const auto &[key, value] : document.authoring.at("packageNotices").items())
            p.notices[key] = value.get<std::string>();
    for (auto it = p.notices.begin(); it != p.notices.end();) {
        bool used = false;
        for (const auto &[path, file] : p.project.files) {
            static_cast<void>(path);
            if (file.rights.license == it->first)
                used = true;
        }
        if (!used)
            it = p.notices.erase(it);
        else
            ++it;
    }
    p.project.authoring = Json::object();
    return p;
}
std::map<std::string, std::string> projectLicenseNotices() {
    std::string text;
    for (const auto *part : detail::projectLicense)
        text += part;
    return {{"MIT", std::move(text)}};
}
static std::array<unsigned, 3> versionParts(const std::string &value) {
    semanticVersion(value);
    std::array<unsigned, 3> parts{};
    std::size_t offset{};
    for (auto &p : parts) {
        const auto end = value.find('.', offset);
        p = static_cast<unsigned>(std::stoul(value.substr(offset, end - offset)));
        offset = end == std::string::npos ? value.size() : end + 1;
    }
    return parts;
}
static void metadata(const Package &p, const Limits &limits) {
    demand(p.format == "mrr-complete-remaster" && p.version == 1, "unsupported complete package format");
    validate(p.project, limits);
    demand(p.notices.size() <= 128, "license notice count budget");
    std::size_t noticeBytes{};
    for (const auto &[license, text] : p.notices) {
        demand(!license.empty() && license.size() <= 1024 && !text.empty() && text.size() <= 32768 &&
                   text.size() <= 256 * 1024 - noticeBytes,
               "license notice bounds");
        noticeBytes += text.size();
    }
    for (const auto &[path, file] : p.project.files)
        demand(p.notices.contains(file.rights.license),
               "Required license/copyright notice missing for " + path + " (" + file.rights.license + ")");
    demand(p.project.authoring.empty(), "private authoring drafts are not portable");
    demand(p.requiresPackages.size() <= 128 && p.conflicts.size() <= 128 && p.limitations.size() <= 4096,
           "package metadata bounds");
    std::set<std::string> seen;
    for (const auto &d : p.requiresPackages) {
        identifier(d.id);
        semanticVersion(d.version);
        demand(d.id != p.project.id && seen.insert(d.id).second, "duplicate/self package dependency");
    }
    seen.clear();
    for (const auto &id : p.conflicts) {
        identifier(id);
        demand(id != p.project.id && seen.insert(id).second, "duplicate/self package conflict");
    }
    demand(Json(p).dump().size() <= limits.documentBytes, "complete package metadata budget");
}
Package inspectPackage(const Path &input, const Limits &limits, const Operation &op) {
    safeRoot(input);
    const auto root = std::filesystem::canonical(input);
    const auto j = analysis::detail::parseJson(readFile(confined(root, "package.json"), limits.documentBytes),
                                               limits.documentBytes, 500000);
    const auto p = j.get<Package>();
    auto canonical = Json(p);
    if (!j.contains("notices"))
        canonical.erase("notices");
    demand(canonical.dump() == j.dump(), "unknown or noncanonical package fields/types");
    metadata(p, limits);
    std::set<std::string> expected{"package.json"};
    for (const auto &[path, f] : p.project.files) {
        static_cast<void>(f);
        demand(path != "package.json", "reserved package manifest path");
        expected.insert(path);
    }
    std::uint64_t total{};
    unsigned entries{};
    // Directory packages require no archive extraction. Visit bounds apply to
    // directories as well as files; links/reparse points are never traversed.
    std::function<void(const Path &, unsigned)> scan = [&](const Path &dir, unsigned depth) {
        demand(depth <= 24, "package directory depth");
        for (const auto &e : std::filesystem::directory_iterator(dir)) {
            op.check("package-inventory");
            demand(++entries <= limits.files * 4 + 1024, "package entry budget");
            const auto rel = e.path().lexically_relative(root).generic_string();
            auto checked = confined(root, rel);
            if (std::filesystem::is_directory(checked)) {
                scan(checked, depth + 1);
                continue;
            }
            demand(expected.erase(rel) == 1, "unexpected or duplicate package file");
            const auto n = std::filesystem::file_size(checked);
            demand(n <= limits.fileBytes && n <= limits.totalBytes - total, "package disk budget");
            total += n;
        }
    };
    scan(root, 0);
    demand(expected.empty(), "missing package file");
    const auto report = preflight(p.project, root, true, limits, op);
    demand(report.ok(), "complete package preflight failed (inspect findings before installation)");
    return p;
}
void exportPackage(const Vault &vault, const Package &p, const Path &destination, const Operation &op) {
    metadata(p, vault.limits());
    safeRoot(destination.parent_path());
    demand(!std::filesystem::exists(destination), "export destination exists");
    const auto stage = destination.parent_path() / (".mrr-package-" + token());
    vault.materialize(p.project, stage, op);
    atomicJson(stage, "package.json", Json(p));
    op.check("package-manifest-published");
    static_cast<void>(inspectPackage(stage, vault.limits(), op));
    op.check("package-validated");
    authoring::publishNewRoot(stage, destination);
    op.check("package-published");
}
std::unique_ptr<Session> importPackage(const Path &source, const Path &destination, const Limits &limits,
                                       const Operation &op) {
    const auto p = inspectPackage(source, limits, op);
    auto empty = p.project;
    empty.files.clear();
    empty.components.clear();
    auto s = Session::create(destination, empty, limits);
    std::map<std::string, File> files;
    for (const auto &[path, f] : p.project.files) {
        auto got = s->vault().import(confined(source, path), f.rights, op);
        demand(got == f, "package changed during import");
        files[path] = std::move(got);
    }
    s->edit("Import complete remaster", [&](Document &d) {
        d = p.project;
        if (!p.requiresPackages.empty())
            d.authoring["packageDependencies"] = p.requiresPackages;
        if (!p.conflicts.empty())
            d.authoring["packageConflicts"] = p.conflicts;
        if (!p.limitations.empty())
            d.authoring["packageLimitations"] = p.limitations;
        if (!p.notices.empty() && p.notices != projectLicenseNotices())
            d.authoring["packageNotices"] = p.notices;
        d.files = std::move(files);
    });
    s->save(op);
    return s;
}
Registry::Registry(Path root, Limits l)
    : vault_(std::move(root), l),
      lease_(std::make_unique<Lease>(confined(vault_.root(), "registry-writer.lock"))) {
    refresh();
}
Registry::~Registry() = default;
void Registry::refresh() {
    const auto p = confined(vault_.root(), "registry-head.json");
    if (!std::filesystem::exists(p)) {
        demand(head_.empty(), "registry head externally removed");
        current_ = {};
        return;
    }
    const auto j = analysis::detail::parseJson(readFile(p, 4096));
    head_ = j.at("revision");
    demand(digest(head_), "registry revision identity");
    const auto bytes =
        readFile(confined(vault_.root(), "registry/" + head_ + ".json"), vault_.limits().documentBytes);
    demand(sha256(bytes) == head_, "registry integrity");
    const auto data = analysis::detail::parseJson(bytes, vault_.limits().documentBytes, 500000);
    auto next = data.get<RegistrySnapshot>();
    demand(next.schema == 1 && Json(next) == data && next.installed.size() <= 256, "registry schema/bounds");
    for (const auto &[id, i] : next.installed) {
        identifier(id);
        metadata(i.package, vault_.limits());
        demand(id == i.package.project.id && i.manifestSha256 == sha256(Json(i.package).dump()) &&
                   i.previous.size() <= 8,
               "registry ownership/integrity");
        for (const auto &old : i.previous)
            demand(digest(old), "invalid rollback revision");
    }
    current_ = std::move(next);
}
void Registry::validateDependencies(const RegistrySnapshot &s) const {
    for (const auto &[id, i] : s.installed) {
        if (!i.enabled)
            continue;
        for (const auto &d : i.package.requiresPackages) {
            const auto j = s.installed.find(d.id);
            if (!d.optional)
                demand(j != s.installed.end() && j->second.enabled &&
                           j->second.package.project.revision == d.version,
                       "required package absent/disabled/version mismatch");
            else if (j != s.installed.end() && j->second.enabled)
                demand(j->second.package.project.revision == d.version, "optional package version conflict");
        }
        for (const auto &other : i.package.conflicts) {
            const auto j = s.installed.find(other);
            demand(j == s.installed.end() || !j->second.enabled, "declared package conflict");
        }
        static_cast<void>(id);
    }
    std::set<std::string> visiting, done;
    std::function<void(const std::string &)> visit = [&](const std::string &id) {
        if (done.contains(id))
            return;
        demand(visiting.insert(id).second, "installed dependency cycle");
        const auto &i = s.installed.at(id);
        for (const auto &d : i.package.requiresPackages)
            if (s.installed.contains(d.id) && s.installed.at(d.id).enabled)
                visit(d.id);
        visiting.erase(id);
        done.insert(id);
    };
    for (const auto &[id, i] : s.installed)
        if (i.enabled)
            visit(id);
    for (const auto &c : conflicts(s))
        demand(!c.blocked, "Unsafe conflict: " + c.lower + " " + c.lowerVersion + " versus " + c.higher +
                               " " + c.higherVersion + " at " + c.resource +
                               ". Disable one package; semantic rules are not merged.");
}
std::vector<Conflict> Registry::conflicts(const RegistrySnapshot &s) const {
    std::vector<const Installed *> ordered;
    for (const auto &[id, i] : s.installed) {
        static_cast<void>(id);
        if (i.enabled)
            ordered.push_back(&i);
    }
    std::ranges::sort(ordered, [](auto a, auto b) {
        return std::tie(a->order, a->package.project.id) < std::tie(b->order, b->package.project.id);
    });
    std::map<std::string, const Installed *> owners;
    std::vector<Conflict> out;
    for (const auto *i : ordered) {
        const auto &p = i->package.project;
        std::set<std::string> keys;
        for (const auto &c : p.components)
            if (c.enabled) {
                const auto consumer = consumerKind(c);
                if (!consumer.empty())
                    keys.insert("consumer/" + consumer);
                for (const auto &claim : c.claims)
                    keys.insert("claim/" + claim);
                if (c.kind == "decoder" || c.kind == "game" || c.kind == "rules")
                    keys.insert("semantic/" + c.kind);
            }
        for (const auto &[path, f] : p.files) {
            static_cast<void>(f);
            keys.insert("file/" + path);
        }
        const auto scope = sha256(Json(p.target).dump()) + "/";
        for (const auto &k : keys) {
            const auto scoped = scope + k;
            auto it = owners.find(scoped);
            if (it != owners.end()) {
                const auto &lower = it->second->package.project;
                bool different = true;
                if (k.starts_with("file/"))
                    different = lower.files.at(k.substr(5)).sha256 != p.files.at(k.substr(5)).sha256;
                if (k.starts_with("semantic/") || k.starts_with("consumer/")) {
                    const auto kind = k.substr(9);
                    auto definitions = [&](const Document &d) {
                        std::set<std::string> values;
                        for (const auto &c : d.components)
                            if (c.enabled &&
                                (k.starts_with("consumer/") ? consumerKind(c) == kind : c.kind == kind)) {
                                demand(d.files.contains(c.document), "semantic component missing document");
                                values.insert(d.files.at(c.document).sha256);
                            }
                        return values;
                    };
                    different = definitions(lower) != definitions(p);
                }
                if (k.starts_with("claim/")) {
                    const auto claim = k.substr(6);
                    auto definitions = [&](const Document &d) {
                        std::set<std::string> values;
                        for (const auto &c : d.components)
                            if (c.enabled && std::ranges::find(c.claims, claim) != c.claims.end()) {
                                values.insert(c.kind);
                                values.insert(d.files.at(c.document).sha256);
                                for (const auto &file : c.files)
                                    values.insert(file + ":" + d.files.at(file).sha256);
                            }
                        return values;
                    };
                    different = definitions(lower) != definitions(p);
                }
                if (different) {
                    bool blocked = k.starts_with("semantic/") || k.starts_with("claim/decoder/") ||
                                   k.starts_with("claim/rules/") || k.starts_with("claim/game/");
                    out.push_back({k, lower.id, p.id, lower.revision, p.revision, p.id, lower.id, blocked});
                }
            }
            owners[scoped] = i;
        }
    }
    return out;
}
const std::vector<Conflict> &Registry::conflicts() const {
    if (conflictRevision_ != head_) {
        conflictCache_ = conflicts(current_);
        conflictRevision_ = head_;
    }
    return conflictCache_;
}
std::vector<Conflict> Registry::reviewEnable(std::string_view id) const {
    auto next = current_;
    next.installed.at(std::string(id)).enabled = true;
    return conflicts(next);
}
void Registry::publish(RegistrySnapshot next, const Operation &op) {
    validateDependencies(next);
    std::map<std::string, Target> targets;
    for (const auto &[id, entry] : next.installed) {
        static_cast<void>(id);
        if (entry.enabled)
            targets.emplace(sha256(Json(entry.package.project.target).dump()), entry.package.project.target);
    }
    for (const auto &[key, target] : targets) {
        static_cast<void>(key);
        stageView(compose(next, target), op);
    }
    op.check("all-active-views-staged");
    next.activeView.clear();
    const auto bytes = Json(next).dump();
    demand(bytes.size() <= vault_.limits().documentBytes, "registry size budget");
    const auto id = sha256(bytes);
    const auto p = confined(vault_.root(), "registry/" + id + ".json", true);
    if (!std::filesystem::exists(p))
        atomicJson(vault_.root(), "registry/" + id + ".json", Json(next));
    else
        demand(readFile(p, vault_.limits().documentBytes) == bytes, "registry revision modified");
    op.check("registry-staged");
    const auto hp = confined(vault_.root(), "registry-head.json");
    if (head_.empty())
        demand(!std::filesystem::exists(hp), "external registry conflict");
    else
        demand(Json::parse(readFile(hp, 4096)).at("revision") == head_, "external registry conflict");
    op.check("before-registry-head");
    atomicJson(vault_.root(), "registry-head.json", {{"schema", 1}, {"revision", id}, {"previous", head_}});
    current_ = std::move(next);
    head_ = id;
    op.check("after-registry-head");
}
void Registry::install(const Path &source, bool enable, const Operation &op,
                       std::string_view reviewedManifest) {
    auto p = inspectPackage(source, vault_.limits(), op);
    demand(reviewedManifest.empty() || sha256(Json(p).dump()) == reviewedManifest,
           "Package changed after review; inspect it again before installing");
    const auto id = p.project.id;
    demand(!current_.installed.contains(id), "already installed; use Upgrade");
    RegistrySnapshot next = current_;
    Installed i{p, sha256(Json(p).dump()), token(), enable, int(next.installed.size()), {}};
    next.installed[id] = i;
    validateDependencies(next);
    op.check("install-preflight");
    for (const auto &[path, f] : p.project.files) {
        auto got = vault_.import(confined(source, path), f.rights, op);
        demand(got == f, "source changed during install");
    }
    op.check("install-assets-staged");
    publish(std::move(next), op);
}
void Registry::upgrade(const Path &source, const Operation &op, std::string_view reviewedManifest) {
    auto p = inspectPackage(source, vault_.limits(), op);
    demand(reviewedManifest.empty() || sha256(Json(p).dump()) == reviewedManifest,
           "Package changed after review; inspect the update again");
    const auto id = p.project.id;
    auto next = current_;
    auto &i = next.installed.at(id);
    demand(i.package.project.target == p.project.target &&
               versionParts(p.project.revision) > versionParts(i.package.project.revision),
           "upgrade target/version mismatch (use Rollback for a retained older version)");
    validateDependencies(next);
    const auto previous = head_;
    i.previous.push_back(previous);
    while (i.previous.size() > 8)
        i.previous.erase(i.previous.begin());
    i.package = p;
    i.manifestSha256 = sha256(Json(p).dump());
    i.installedAt = token();
    validateDependencies(next);
    op.check("upgrade-preflight");
    for (const auto &[path, f] : p.project.files) {
        auto got = vault_.import(confined(source, path), f.rights, op);
        demand(got == f, "upgrade changed during import");
    }
    op.check("upgrade-assets-staged");
    publish(std::move(next), op);
}
void Registry::enabled(std::string_view id, bool v, const Operation &op) {
    auto next = current_;
    next.installed.at(std::string(id)).enabled = v;
    publish(std::move(next), op);
}
void Registry::order(std::string_view id, int value, const Operation &op) {
    demand(value >= -100000 && value <= 100000, "load order bounds");
    auto next = current_;
    next.installed.at(std::string(id)).order = value;
    publish(std::move(next), op);
}
void Registry::rollback(std::string_view id, const Operation &op) {
    auto next = current_;
    auto &i = next.installed.at(std::string(id));
    demand(!i.previous.empty(), "no retained version");
    const auto old = i.previous.back();
    const auto bytes =
        readFile(confined(vault_.root(), "registry/" + old + ".json"), vault_.limits().documentBytes);
    demand(sha256(bytes) == old, "rollback integrity");
    auto snapshot =
        analysis::detail::parseJson(bytes, vault_.limits().documentBytes, 500000).get<RegistrySnapshot>();
    auto previous = snapshot.installed.at(std::string(id));
    demand(previous.package.project.target == i.package.project.target, "rollback target mismatch");
    for (const auto &[path, f] : previous.package.project.files) {
        static_cast<void>(path);
        vault_.verify(f, op);
    }
    i.previous.pop_back();
    previous.previous = i.previous;
    previous.enabled = i.enabled;
    previous.order = i.order;
    i = std::move(previous);
    op.check("rollback-staged");
    publish(std::move(next), op);
}
void Registry::uninstall(std::string_view id, const Operation &op) {
    auto next = current_;
    const auto removed = next.installed.at(std::string(id));
    next.installed.erase(std::string(id));
    validateDependencies(next);
    op.check("uninstall-preflight");
    publish(std::move(next), op);
    op.check("uninstall-committed");
    std::set<std::string> retained;
    for (const auto &[key, i] : current_.installed) {
        for (const auto &[path, f] : i.package.project.files) {
            static_cast<void>(path);
            retained.insert(f.sha256);
        }
        for (const auto &revision : i.previous) {
            const auto bytes = readFile(confined(vault_.root(), "registry/" + revision + ".json"),
                                        vault_.limits().documentBytes);
            demand(sha256(bytes) == revision, "retained version integrity; cleanup stopped safely");
            const auto old = analysis::detail::parseJson(bytes, vault_.limits().documentBytes, 500000)
                                 .get<RegistrySnapshot>();
            for (const auto &[path, f] : old.installed.at(key).package.project.files) {
                static_cast<void>(path);
                retained.insert(f.sha256);
            }
        }
    }
    for (const auto &[path, f] : removed.package.project.files) {
        static_cast<void>(path);
        if (retained.contains(f.sha256) || !vault_.owns(f))
            continue;
        op.check("uninstall-cleanup");
        const auto file = vault_.blob(f);
        if (!std::filesystem::exists(file))
            continue;
        try {
            vault_.verify(f, op);
        } catch (const std::exception &) {
            continue;
        }
        removeOwnedFile(vault_.root(), "blobs/" + f.sha256);
    }
    op.check("uninstall-cleanup-complete");
}
Preflight Registry::validate(const Operation &op) const {
    Preflight r;
    const auto transactions = confined(vault_.root(), "transactions", true);
    if (std::filesystem::exists(transactions)) {
        unsigned count{}, incomplete{};
        for (const auto &entry : std::filesystem::directory_iterator(transactions)) {
            if (++count > 256) {
                r.findings.push_back({"SUPPORTED_WITH_RESTRICTIONS", "registry", "journal-limit",
                                      "Older transaction diagnostics were not scanned", false});
                break;
            }
            op.check("transaction-diagnostics");
            try {
                const auto j = Json::parse(readFile(entry.path(), vault_.limits().documentBytes));
                if (j.at("format") == "mrr-package-transaction" && j.at("phase") != "complete")
                    ++incomplete;
            } catch (const std::exception &) {
                ++incomplete;
            }
        }
        if (incomplete)
            r.findings.push_back({"SUPPORTED_WITH_RESTRICTIONS", "registry", "interrupted-transactions",
                                  "Interrupted transaction records retained; the validated registry HEAD "
                                  "remains authoritative. Apply enabled packages to rebuild presentation.",
                                  false});
    }
    try {
        validateDependencies(current_);
    } catch (const std::exception &) {
        r.findings.push_back({"INCOMPATIBLE", "registry", "dependencies",
                              "Enabled package dependencies/conflicts are invalid", true});
    }
    for (const auto &[id, i] : current_.installed)
        for (const auto &[path, f] : i.package.project.files) {
            try {
                vault_.verify(f, op);
            } catch (const std::exception &) {
                r.findings.push_back(
                    {"INCOMPATIBLE", id, "integrity", "Installed asset missing/modified: " + path, true});
            }
        }
    return r;
}
Document Registry::compose(const Target &target) const { return compose(current_, target); }
Document Registry::compose(const RegistrySnapshot &snapshot, const Target &target) const {
    validateDependencies(snapshot);
    std::vector<const Installed *> ordered;
    for (const auto &[id, i] : snapshot.installed) {
        static_cast<void>(id);
        if (i.enabled && i.package.project.target == target)
            ordered.push_back(&i);
    }
    std::ranges::sort(ordered, [](auto a, auto b) {
        return std::tie(a->order, a->package.project.id) < std::tie(b->order, b->package.project.id);
    });
    Document merged;
    merged.id = "installed-view";
    merged.name = "Installed presentation view";
    merged.creator = "Local registry";
    merged.target = target;
    struct Selected {
        const Installed *pack;
        const Component *component;
    };
    std::vector<Selected> selected;
    for (const auto *i : ordered)
        for (const auto &c : i->package.project.components)
            if (c.enabled) {
                if (!c.required && (!i->package.project.files.contains(c.document) ||
                                    std::ranges::any_of(c.files, [&](const auto &path) {
                                        return !i->package.project.files.contains(path);
                                    })))
                    continue;
                selected.erase(std::remove_if(selected.begin(), selected.end(),
                                              [&](const Selected &old) {
                                                  if (!consumerKind(c).empty() &&
                                                      consumerKind(c) == consumerKind(*old.component))
                                                      return true;
                                                  if (old.component->document == c.document)
                                                      return true;
                                                  for (const auto &claim : c.claims)
                                                      if (std::ranges::find(old.component->claims, claim) !=
                                                          old.component->claims.end())
                                                          return true;
                                                  return false;
                                              }),
                               selected.end());
                selected.push_back({i, &c});
            }
    std::map<std::string, std::string> names;
    for (const auto &s : selected)
        names[s.pack->package.project.id + "/" + s.component->id] =
            "module-" + sha256(s.pack->package.project.id + "/" + s.component->id).substr(0, 16);
    for (const auto &s : selected) {
        auto c = *s.component;
        const auto &p = s.pack->package.project;
        c.id = names.at(p.id + "/" + c.id);
        for (auto &dep : c.requiresComponents) {
            const auto key = p.id + "/" + dep;
            demand(names.contains(key),
                   "enabled component depends on an overridden/disabled component; explicit review required");
            dep = names.at(key);
        }
        std::set<std::string> files(c.files.begin(), c.files.end());
        files.insert(c.document);
        for (const auto &file : files) {
            demand(p.files.contains(file), "component has undeclared payload");
            const auto &f = p.files.at(file);
            const auto existing = merged.files.find(file);
            demand(existing == merged.files.end() || existing->second.sha256 == f.sha256,
                   "incompatible shared resource between selected components; disable one package");
            merged.files[file] = f;
        }
        merged.components.push_back(std::move(c));
    }
    return merged;
}
Path Registry::activeRoot(const Target &target, const Operation &op) {
    demand(validate(op).ok(), "installed asset integrity failed");
    const auto merged = compose(target);
    const auto destination = stageView(merged, op);
    const auto id = destination.filename().string();
    atomicJson(vault_.root(), "activation.json", {{"schema", 1}, {"registry", head_}, {"view", id}});
    current_.activeView = id;
    op.check("activation-published");
    return destination;
}
Path Registry::stageView(const Document &merged, const Operation &op) {
    const auto id = sha256(Json(merged).dump());
    const auto destination = confined(vault_.root(), "views/" + id, true);
    if (!std::filesystem::exists(destination)) {
        vault_.materialize(merged, destination, op);
        Json owned = Json::object();
        for (const auto &[path, file] : merged.files)
            owned[path] = {{"sha256", file.sha256}, {"identity", fileIdentity(confined(destination, path))}};
        atomicJson(vault_.root(), "owned-views/" + id + ".json",
                   {{"format", "mrr-owned-view"}, {"version", 1}, {"document", merged}, {"files", owned}});
    } else
        for (const auto &[path, f] : merged.files)
            demand(fileSha256(confined(destination, path), vault_.limits().fileBytes, op) == f.sha256,
                   "active view modified");
    const auto report = preflight(merged, destination, false, vault_.limits(), op);
    demand(report.ok(), "composed presentation validation failed");
    op.check("activation-view-ready");
    return destination;
}
} // namespace mrr::project
