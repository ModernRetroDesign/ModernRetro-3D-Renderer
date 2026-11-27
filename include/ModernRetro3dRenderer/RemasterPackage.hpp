// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/RemasterProject.hpp>

namespace mrr::project {
struct Finding {
    std::string status, component, code, message;
    bool blocking{};
};
struct Preflight {
    std::vector<Finding> findings;
    std::vector<std::string> dependencies, unused;
    bool ok() const;
};
struct Dependency {
    std::string id, version;
    bool optional{};
    bool operator==(const Dependency &) const = default;
};
std::map<std::string, std::string> projectLicenseNotices();
struct Package {
    std::string format = "mrr-complete-remaster";
    unsigned version = 1;
    Document project;
    std::vector<Dependency> requiresPackages;
    std::vector<std::string> conflicts;
    std::string limitations;
    std::map<std::string, std::string> notices = projectLicenseNotices();
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Dependency, id, version, optional)
inline void to_json(Json &j, const Package &p) {
    j = {{"format", p.format},       {"version", p.version},
         {"project", p.project},     {"requiresPackages", p.requiresPackages},
         {"conflicts", p.conflicts}, {"limitations", p.limitations},
         {"notices", p.notices}};
}
inline void from_json(const Json &j, Package &p) {
    j.at("format").get_to(p.format);
    j.at("version").get_to(p.version);
    j.at("project").get_to(p.project);
    j.at("requiresPackages").get_to(p.requiresPackages);
    j.at("conflicts").get_to(p.conflicts);
    j.at("limitations").get_to(p.limitations);
    p.notices.clear();
    if (j.contains("notices"))
        j.at("notices").get_to(p.notices);
}
// Reuse the existing validators to collect actual renderer/media dependencies.
// Paths are relative to the existing profile/asset root; no media copied implicitly.
std::vector<std::string> componentDependencies(const Path &root, const Component &, const Target &);
Preflight preflight(const Document &, const Path &assetRoot, bool portable, const Limits & = {},
                    const Operation & = {});
void captureComponent(Session &, const Path &sourceRoot, Component,
                      const std::map<std::string, Rights> &rights = {}, const Operation & = {});
void exportPackage(const Vault &, const Package &, const Path &newDirectory, const Operation & = {});
Package inspectPackage(const Path &, const Limits & = {}, const Operation & = {});
std::unique_ptr<Session> importPackage(const Path &packageDirectory, const Path &newPrivateProject,
                                       const Limits & = {}, const Operation & = {});
Package packageProjection(const Document &);

struct Installed {
    Package package;
    std::string manifestSha256, installedAt;
    bool enabled{};
    int order{};
    std::vector<std::string> previous; // Immutable registry revision IDs.
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Installed, package, manifestSha256, installedAt, enabled, order, previous)
struct Conflict {
    std::string resource, lower, higher, lowerVersion, higherVersion, winner, fallback;
    bool blocked{};
};
struct RegistrySnapshot {
    unsigned schema = 1;
    std::map<std::string, Installed> installed;
    std::string activeView;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(RegistrySnapshot, schema, installed, activeView)
enum class PackageAction { install, upgrade, enabled, order, rollback, uninstall, apply };
struct PackageChange {
    PackageAction action = PackageAction::apply;
    Path source;
    std::string id, reviewedManifest;
    bool enabled{};
    int order{};
};
struct PreparedView {
    Path root;
    Document document;
    Preflight preflight;
};
class PackageTransaction {
  public:
    PackageTransaction(const PackageTransaction &) = delete;
    const RegistrySnapshot &proposed() const { return next_; }
    const PreparedView *view(const Target &) const;
    bool committed() const { return committed_; }
    const std::string &id() const { return id_; }

  private:
    friend class Registry;
    PackageTransaction() = default;
    RegistrySnapshot before_, next_;
    Path owner_;
    std::string expectedHead_, fingerprint_, id_;
    std::map<std::string, PreparedView> views_;
    bool committed_{};
};
class Registry {
  public:
    explicit Registry(Path existingPrivateRoot, Limits = {});
    ~Registry();
    Registry(const Registry &) = delete;
    const RegistrySnapshot &snapshot() const { return current_; }
    const Path &root() const { return vault_.root(); }
    void refresh();
    std::unique_ptr<PackageTransaction> stage(const PackageChange &, const Operation & = {});
    void commit(PackageTransaction &, const Operation & = {});
    void acknowledge(PackageTransaction &, const Target &, const Operation & = {});
    void cleanup(PackageTransaction &, const Operation & = {});
    void install(const Path &package, bool enable = false, const Operation & = {},
                 std::string_view reviewedManifest = {});
    void upgrade(const Path &package, const Operation & = {}, std::string_view reviewedManifest = {});
    void enabled(std::string_view id, bool, const Operation & = {});
    void order(std::string_view id, int, const Operation & = {});
    void rollback(std::string_view id, const Operation & = {});
    void uninstall(std::string_view id, const Operation & = {});
    const std::vector<Conflict> &conflicts() const;
    std::vector<Conflict> reviewEnable(std::string_view id) const;
    Preflight validate(const Operation & = {}) const;
    Document compose(const Target &) const;
    // Builds an immutable presentation-only profile root, then publishes registry
    // HEAD. Caller installs live resources between renders using existing APIs.
    Path activeRoot(const Target &, const Operation & = {});

  private:
    void journal(const PackageTransaction &, std::string_view phase);
    std::map<std::string, File> retainedFiles(const RegistrySnapshot &, const Operation &) const;
    void publish(RegistrySnapshot, const Operation &);
    Document compose(const RegistrySnapshot &, const Target &) const;
    Path stageView(const Document &, const Operation &);
    void validateDependencies(const RegistrySnapshot &) const;
    std::vector<Conflict> conflicts(const RegistrySnapshot &) const;
    Vault vault_;
    std::unique_ptr<Lease> lease_;
    RegistrySnapshot current_;
    std::string head_;
    mutable std::string conflictRevision_;
    mutable std::vector<Conflict> conflictCache_;
};
} // namespace mrr::project
