// SPDX-License-Identifier: MIT
#pragma once
#include <chrono>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

// Authoring documents and renderer assets only. This library has no emulator
// object, memory-write interface, save-state API or native execution callback.
namespace mrr::project {
using Json = nlohmann::json;
using Path = std::filesystem::path;
struct Limits {
    std::uint64_t fileBytes = 512ULL * 1024 * 1024, totalBytes = 2ULL * 1024 * 1024 * 1024;
    std::size_t files = 4096, documentBytes = 4 * 1024 * 1024;
    unsigned history = 64, autosaves = 8;
};
struct Operation {
    std::function<bool()> cancelled;
    std::function<void(std::string_view, unsigned, unsigned)> progress;
    // Optional diagnostic boundary observer; never changes publication semantics.
    std::function<void(std::string_view)> boundary;
    void check(std::string_view phase, unsigned done = 0, unsigned total = 0) const;
};
struct Rights {
    std::string creator, license, source, attribution;
    std::vector<std::string> derivatives;
    bool reviewed{}, redistribute{}, original{};
    bool operator==(const Rights &) const = default;
};
struct File {
    std::string sha256;
    std::uint64_t bytes{};
    Rights rights;
    bool operator==(const File &) const = default;
};
struct Component {
    std::string id, kind, document;
    std::vector<std::string> files, requiresComponents, claims;
    bool required = true, enabled = true;
    bool operator==(const Component &) const = default;
};
struct Target {
    std::string system, backend, backendVersion, backendCommit;
    std::vector<std::string> sha256;
    bool operator==(const Target &) const = default;
};
struct Document {
    unsigned schema = 1;
    std::string id, name, creator, revision = "1.0.0";
    Target target;
    std::vector<std::string> modes;
    std::map<std::string, File> files;
    std::vector<Component> components;
    Json authoring = Json::object(); // Existing serialized drafts, not observations.
    bool operator==(const Document &) const = default;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Rights, creator, license, source, attribution, derivatives, reviewed,
                                   redistribute, original)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(File, sha256, bytes, rights)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Component, id, kind, document, files, requiresComponents, claims, required,
                                   enabled)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Target, system, backend, backendVersion, backendCommit, sha256)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Document, schema, id, name, creator, revision, target, modes, files,
                                   components, authoring)
void validate(const Document &, const Limits & = {});
std::string safeRelative(std::string_view);
std::string sha256(std::string_view);
std::string fileSha256(const Path &, std::uint64_t maximum, const Operation & = {});
std::string readFile(const Path &, std::uint64_t maximum);
void safeRoot(const Path &);
Path confined(const Path &root, std::string_view relative, bool parents = false);
void atomicJson(const Path &root, std::string_view relative, const Json &);

// Immutable content-addressed objects. A revision contains only small document
// metadata and blob references; history/autosave never copy large media assets.
class Vault {
  public:
    explicit Vault(Path root, Limits = {});
    const Path &root() const { return root_; }
    const Limits &limits() const { return limits_; }
    File import(const Path &, Rights = {}, const Operation & = {});
    File put(std::string_view, Rights = {}, const Operation & = {});
    Path blob(const File &) const;
    void verify(const File &, const Operation & = {}) const;
    bool owns(const File &) const;
    std::string commit(const Document &, const Operation & = {});
    Document revision(std::string_view) const;
    void materialize(const Document &, const Path &newRoot, const Operation & = {}) const;

  private:
    void recordOwnership(const File &);
    Path root_;
    Limits limits_;
};
class Lease;
struct Recovery {
    bool interrupted{};
    std::string saved;
    std::vector<std::string> candidates, issues;
};
enum class Close { save, discard, cancel };
class Session {
  public:
    static std::unique_ptr<Session> create(const Path &, Document, Limits = {});
    static std::unique_ptr<Session> open(const Path &, Limits = {}, const Operation & = {});
    ~Session();
    Session(const Session &) = delete;
    Session &operator=(const Session &) = delete;
    const Document &document() const { return working_; }
    const Recovery &recovery() const { return recovery_; }
    Vault &vault() { return vault_; }
    const Vault &vault() const { return vault_; }
    const std::string &savedRevision() const { return saved_; }
    bool dirty() const { return working_ != savedDocument_; }
    std::vector<std::string> changedComponents() const;
    bool canUndo() const { return !undo_.empty(); }
    bool canRedo() const { return !redo_.empty(); }
    const std::string &lastEdit() const { return lastEdit_; }
    void edit(std::string label, const std::function<void(Document &)> &);
    void undo();
    void redo();
    void save(const Operation & = {});
    std::unique_ptr<Session> saveAs(const Path &, const Operation & = {}) const;
    bool close(Close, const Operation & = {});
    void autosave(const Operation & = {});
    bool tick(std::chrono::steady_clock::time_point, const Operation & = {});
    void autosavePolicy(bool enabled, std::chrono::seconds interval, std::chrono::seconds idle);
    bool autosaveEnabled() const { return autosaveEnabled_; }
    std::chrono::seconds autosaveInterval() const { return interval_; }
    std::chrono::seconds autosaveIdle() const { return idle_; }
    void recover(std::string_view revision);
    void discardRecovery();
    std::vector<std::string> compareRecovery(std::string_view) const;

  private:
    Session(Path, Limits);
    void start(const Operation & = {});
    void checkHead() const;
    void pruneAutosaves(const std::vector<std::string> &obsolete, const Operation &);
    Vault vault_;
    std::unique_ptr<Lease> lease_;
    Document working_, savedDocument_;
    std::string saved_, lastAutosave_, lastEdit_;
    std::vector<Document> undo_, redo_;
    Recovery recovery_;
    bool closed_{}, autosaveEnabled_ = true;
    std::chrono::seconds interval_{60}, idle_{3};
    std::chrono::steady_clock::time_point edited_ = std::chrono::steady_clock::now(), checkpoint_ = edited_;
};
} // namespace mrr::project
