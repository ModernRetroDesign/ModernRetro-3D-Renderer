// SPDX-License-Identifier: MIT
#include "../project/ProjectIo.hpp"
#include <ModernRetro3dRenderer/ImageIO.hpp>
#include <ModernRetro3dRenderer/OfflineScene.hpp>
#include <algorithm>
#include <set>
namespace mrr::scene_capture {
namespace {
constexpr auto captureKey = "private/offline/base.mrrscene";
void require(bool ok, std::string_view message) {
    if (!ok)
        throw std::runtime_error(std::string(message));
}
std::string pixelHash(const RgbaImage &i) {
    return project::sha256(std::string_view(reinterpret_cast<const char *>(i.rgba.data()), i.rgba.size()));
}
} // namespace
void preparePrivateDirectory(const std::filesystem::path &path) {
    const auto absolute = std::filesystem::absolute(path).lexically_normal();
    auto existing = absolute;
    while (!std::filesystem::exists(existing)) {
        const auto parent = existing.parent_path();
        require(parent != existing, "Private directory has no existing parent");
        existing = parent;
    }
    project::safeRoot(existing);
    std::filesystem::create_directories(absolute);
    project::safeRoot(absolute);
}
void writeScreenshot(const std::filesystem::path &path, const RgbaImage &image) {
    require(!path.filename().empty(), "Screenshot filename required");
    auto root = path.parent_path();
    if (root.empty())
        root = std::filesystem::current_path();
    project::safeRoot(root);
    const auto destination = project::confined(root, path.filename().generic_string());
    require(!std::filesystem::exists(destination), "Screenshot already exists");
    auto bytes = encodePng(image);
    const auto stage = project::confined(root, ".screenshot-" + project::token() + ".tmp");
    project::writeNew(stage, {reinterpret_cast<const char *>(bytes.data()), bytes.size()});
    project::publishNewFile(stage, destination);
}
std::unique_ptr<Workspace> Workspace::create(const std::filesystem::path &path,
                                             const std::filesystem::path &input) {
    auto capture = read(std::filesystem::absolute(input));
    project::Document d;
    d.id = "scene-" + capture->origin.id.substr(0, 24);
    d.name = "Captured scene";
    d.creator = "Local author";
    d.target = {capture->origin.system,
                capture->origin.backend,
                capture->origin.backendVersion,
                capture->origin.backendRevision,
                {capture->origin.gameSha256}};
    auto w = std::make_unique<Workspace>();
    w->session_ = project::Session::create(std::filesystem::absolute(path), d);
    const auto file = w->session_->vault().import(std::filesystem::absolute(input));
    auto state = Json{{"version", 1},
                      {"scene", presentation(capture)},
                      {"bookmarks", Json::array()},
                      {"reviews", Json::object()},
                      {"reviewHistory", Json::array()},
                      {"comparisons", Json::array()},
                      {"screenshots", Json::array()},
                      {"inventories", {{capture->origin.id, capture->objects}}}};
    w->session_->edit("Import immutable private capture", [&](auto &doc) {
        doc.files[captureKey] = file;
        doc.authoring["offlineScene"] = state;
    });
    w->session_->save();
    w->base_ = std::move(capture);
    return w;
}
std::unique_ptr<Workspace> Workspace::open(const std::filesystem::path &path) {
    auto w = std::make_unique<Workspace>();
    w->session_ = project::Session::open(std::filesystem::absolute(path));
    w->load();
    return w;
}
void Workspace::load() {
    if (!session_->document().authoring.contains("offlineScene")) {
        const auto &document = session_->document();
        require(document.authoring.contains("offlineCaptures") &&
                    document.authoring.at("offlineCaptures").is_array() &&
                    !document.authoring.at("offlineCaptures").empty(),
                "Project has no attached scene capture");
        const auto key = document.authoring.at("offlineCaptures").back().at("file").get<std::string>();
        const auto file = document.files.at(key);
        session_->vault().verify(file);
        auto capture = read(session_->vault().blob(file));
        require(capture->origin.backend == document.target.backend &&
                    capture->origin.backendRevision == document.target.backendCommit &&
                    std::ranges::find(document.target.sha256, capture->origin.gameSha256) !=
                        document.target.sha256.end(),
                "Attached capture target mismatch");
        Json state = {{"version", 1},
                      {"scene", presentation(capture)},
                      {"bookmarks", Json::array()},
                      {"reviews", Json::object()},
                      {"reviewHistory", Json::array()},
                      {"comparisons", Json::array()},
                      {"screenshots", Json::array()},
                      {"inventories", {{capture->origin.id, capture->objects}}}};
        session_->edit("Open attached capture in unified project history", [&](auto &d) {
            d.files[captureKey] = file;
            d.authoring["offlineScene"] = state;
        });
    }
    const auto &d = session_->document();
    const auto &f = d.files.at(captureKey);
    session_->vault().verify(f);
    base_ = read(session_->vault().blob(f));
    require(std::ranges::find(d.target.sha256, base_->origin.gameSha256) != d.target.sha256.end() &&
                base_->origin.backendRevision == d.target.backendCommit &&
                base_->origin.backend == d.target.backend && base_->origin.system == d.target.system,
            "Captured project target/capture identity mismatch");
    (void)draft();
}
Json Workspace::state() const { return session_->document().authoring.at("offlineScene"); }
Snapshot Workspace::resources() const {
    const auto &d = session_->document();
    const auto &s = d.authoring.at("offlineScene");
    if (!s.contains("resourceFile"))
        return base_;
    const auto &file = d.files.at(s.at("resourceFile").get<std::string>());
    if (!resourceCache_ || resourceHash_ != file.sha256) {
        session_->vault().verify(file);
        auto p = read(session_->vault().blob(file));
        require(p->origin.id == base_->origin.id && p->origin.gameSha256 == base_->origin.gameSha256,
                "Replacement bundle source mismatch");
        resourceCache_ = std::move(p);
        resourceHash_ = file.sha256;
        draftCache_.reset();
    }
    return resourceCache_;
}
Snapshot Workspace::draft() const {
    auto source = resources();
    const auto &document = session_->document().authoring.at("offlineScene").at("scene");
    if (!draftCache_ || draftDocument_ != document || draftCache_->textures != source->textures ||
        draftCache_->meshes != source->meshes) {
        draftCache_ = derive(source, document);
        draftDocument_ = document;
    }
    return draftCache_;
}
void Workspace::replace(Snapshot candidate, std::string identity,
                        const std::function<void(Snapshot)> &upload) {
    require(candidate && candidate->origin.id == base_->origin.id && !identity.empty() &&
                identity.size() <= 1024 && bool(upload),
            "Replacement activation requires matching source and renderer validation");
    validate(*candidate);
    const auto stage = session_->vault().root() / ("replacement-" + project::token() + ".mrrscene");
    write(stage, candidate);
    auto stored = session_->vault().import(stage);
    auto verified = read(session_->vault().blob(stored));
    upload(verified);
    auto s = state();
    s["scene"] = presentation(verified);
    const auto key = "private/offline/replacements/" + stored.sha256 + ".mrrscene";
    s["resourceFile"] = key;
    s["resourceRevision"] = stored.sha256;
    s["assetEdits"].push_back(
        {{"identity", identity}, {"file", key}, {"resources", verified->resourceDigest}});
    session_->edit("Apply validated captured-scene replacement", [&](auto &d) {
        d.files[key] = stored;
        d.authoring["offlineScene"] = s;
    });
    resourceCache_ = std::move(verified);
    resourceHash_ = stored.sha256;
    draftCache_.reset();
}
void Workspace::edit(std::string label, const std::function<void(Json &)> &change) {
    auto s = state();
    change(s);
    require(s.at("version") == 1 && s.at("bookmarks").size() <= 32 && s.at("comparisons").size() <= 256 &&
                s.at("reviewHistory").size() <= 4096 && s.at("screenshots").size() <= 256,
            "Captured-scene history budget");
    (void)derive(resources(),
                 s.at("scene")); // Validate before committing; failed edits retain previous valid draft.
    session_->edit(std::move(label), [&](auto &d) { d.authoring["offlineScene"] = std::move(s); });
}
void Workspace::review(std::string object, std::string status, std::string note) {
    require(note.size() <= 4096 && !note.empty(), "Review note required (maximum 4096 bytes)");
    require(
        std::ranges::any_of(base_->objects,
                            [&](const auto &o) { return o.at("id").template get<std::string>() == object; }),
        "Unknown captured object");
    const std::set<std::string> allowed{"observed", "reviewed", "replaced", "intentionally-original",
                                        "unknown",  "missing"};
    require(allowed.contains(status),
            "Verification requires measured evidence; assignment is not verification");
    edit("Review captured object", [&](auto &s) {
        Json r{{"object", object},
               {"status", status},
               {"note", note},
               {"scope", "offline-capture"},
               {"capture", base_->origin.id},
               {"sourceFrame", base_->origin.observationFrame},
               {"timeline", base_->origin.timelineGeneration},
               {"draft", project::sha256(s.at("scene").dump())}};
        s["reviews"][base_->origin.id + "/" + object] = r;
        s["reviewHistory"].push_back(r);
    });
}
Json Workspace::coverage() const {
    std::size_t denominator{};
    const auto s = state();
    for (const auto &objects : s.at("inventories"))
        denominator += objects.size();
    Json counts = {{"observed", denominator},     {"reviewed", 0}, {"replaced", 0}, {"verified", 0},
                   {"intentionally-original", 0}, {"unknown", 0},  {"missing", 0}};
    unsigned stale{};
    for (const auto &[capture, objects] : s.at("inventories").items())
        for (const auto &o : objects) {
            auto id = o.at("id").get<std::string>();
            auto key = capture + "/" + id;
            auto status = s.at("reviews").contains(key)
                              ? s.at("reviews").at(key).at("status").get<std::string>()
                              : "unknown";
            if (status == "verified" &&
                (capture != base_->origin.id ||
                 s["reviews"][key]["draft"].get<std::string>() != project::sha256(s.at("scene").dump()) ||
                 s["reviews"][key].value("resources", std::string{}) != resources()->resourceDigest)) {
                ++stale;
                status = "replaced";
            }
            if (counts.contains(status) && status != "observed")
                counts[status] = counts[status].get<unsigned>() + 1;
        }
    return {{"denominator", denominator},
            {"scope", "explicit capture-local instances in the selected captured inventories only; repeated "
                      "instances are not semantic deduplication"},
            {"capture", base_->origin.id},
            {"counts", counts},
            {"wholeGameCoverageAvailable", false},
            {"verificationScope", "offline reviewed presentation only"},
            {"historicalVerificationCount", stale},
            {"semanticIdentity",
             "capture-local instance IDs; source track IDs do not establish object semantics"},
            {"gameplayVerificationAvailable", false}};
}
void Workspace::verifyOffline(std::string object, unsigned sequence, std::string note) {
    require(!note.empty() && note.size() <= 4096, "Visual review evidence required");
    const auto s = state();
    auto key = base_->origin.id + "/" + object;
    require(s["reviews"].contains(key) && s["reviews"][key]["status"] == "replaced",
            "Assign a replacement before captured-scene visual verification");
    const auto &comparisons = s.at("comparisons");
    require(sequence > 0 && sequence <= comparisons.size(), "Measured comparison required");
    const auto &evidence = comparisons.at(sequence - 1);
    require(evidence.at("view") == "capture-versus-draft",
            "A fixed native surface comparison cannot verify a captured-scene replacement");
    require(evidence.at("capture").get<std::string>() == base_->origin.id &&
                evidence.at("draft").get<std::string>() == project::sha256(s.at("scene").dump()) &&
                evidence.at("resources").get<std::string>() == resources()->resourceDigest,
            "Comparison is historical; render the current draft first");
    edit("Review measured captured-scene replacement", [&](auto &updated) {
        auto r = updated["reviews"][key];
        r["status"] = "verified";
        r["note"] = note;
        r["scope"] = "offline-capture-only";
        r["comparison"] = sequence;
        r["draft"] = evidence["draft"];
        r["resources"] = evidence["resources"];
        updated["reviews"][key] = r;
        updated["reviewHistory"].push_back(r);
    });
}
void Workspace::addInventory(const std::filesystem::path &file) {
    auto p = read(file);
    require(p->origin.gameSha256 == base_->origin.gameSha256 &&
                p->origin.backendRevision == base_->origin.backendRevision,
            "Inventory source identity mismatch");
    auto s = state();
    require(!s["inventories"].contains(p->origin.id), "Capture already inventoried");
    require(s["inventories"].size() < 32, "Inventory capture budget");
    const auto stored = session_->vault().import(file);
    const auto key = "private/offline/inventory/" + p->origin.id + ".mrrscene";
    s["inventories"][p->origin.id] = p->objects;
    session_->edit("Add explicit captured inventory", [&](auto &d) {
        d.files[key] = stored;
        d.authoring["offlineScene"] = s;
    });
}
void Workspace::comparison(const RgbaImage &a, const RgbaImage &b, const Json &camera, std::string view) {
    auto metrics = compatibility::compareImages(a, b);
    require(metrics.unavailable.empty(), metrics.unavailable);
    edit("Record aligned visual comparison", [&](auto &s) {
        s["comparisons"].push_back(
            {{"sequence", s.at("comparisons").size() + 1},
             {"capture", base_->origin.id},
             {"captureFileSha256", base_->fileDigest},
             {"sourceFrame", base_->origin.observationFrame},
             {"timelineGeneration", base_->origin.timelineGeneration},
             {"resources", resources()->resourceDigest},
             {"profiles", base_->origin.profileRevisions},
             {"draft", project::sha256(s.at("scene").dump())},
             {"camera", camera},
             {"view", view},
             {"originalPixels", pixelHash(a)},
             {"editedPixels", pixelHash(b)},
             {"width", a.width},
             {"height", a.height},
             {"meanAbsolute", *metrics.meanAbsolute},
             {"maximum", *metrics.maximum},
             {"changedFraction", *metrics.changedFraction},
             {"scope", "offline aligned static presentation; no gameplay or aesthetic verdict"}});
    });
}
Json Workspace::usage() const {
    Json rows = Json::array();
    std::set<std::string> protectedHashes;
    for (const auto &[path, f] : session_->document().files) {
        protectedHashes.insert(f.sha256);
        rows.push_back({{"path", path},
                        {"sha256", f.sha256},
                        {"reason", "current project dependency"},
                        {"deleteAllowed", false}});
    }
    auto root = session_->vault().root();
    unsigned scanned{};
    bool unknown{};
    std::uint64_t metadataBytes{}, verifiedBytes{};
    const auto revisions = project::confined(root, "revisions");
    for (const auto &entry : std::filesystem::directory_iterator(revisions)) {
        if (++scanned > 256 || rows.size() >= 4096) {
            unknown = true;
            break;
        }
        try {
            auto id = entry.path().stem().string();
            if (entry.path().filename() != id + ".json") {
                unknown = true;
                continue;
            }
            const auto bytes =
                std::filesystem::file_size(project::confined(root, "revisions/" + id + ".json"));
            if (bytes > 32ULL * 1024 * 1024 - metadataBytes) {
                unknown = true;
                break;
            }
            metadataBytes += bytes;
            auto d = session_->vault().revision(id);
            for (const auto &[path, f] : d.files) {
                (void)path;
                if (protectedHashes.insert(f.sha256).second)
                    rows.push_back({{"sha256", f.sha256},
                                    {"reason", "immutable revision/autosave/history dependency"},
                                    {"revision", id},
                                    {"deleteAllowed", false}});
                if (rows.size() >= 4096) {
                    unknown = true;
                    break;
                }
            }
        } catch (...) {
            unknown = true;
        }
    }
    Json candidates = Json::array(), missing = Json::array(), resourceUsage = Json::array();
    unsigned blobs{};
    for (const auto &[path, file] : session_->document().files) {
        if (file.bytes > 256ULL * 1024 * 1024 - verifiedBytes) {
            unknown = true;
            continue;
        }
        verifiedBytes += file.bytes;
        try {
            session_->vault().verify(file);
        } catch (const std::exception &) {
            missing.push_back({{"path", path}, {"sha256", file.sha256}, {"status", "missing-or-modified"}});
        }
    }
    for (const auto &entry : std::filesystem::directory_iterator(project::confined(root, "blobs"))) {
        if (++blobs > 4096) {
            unknown = true;
            break;
        }
        const auto name = entry.path().filename().string();
        if (project::digest(name) && !protectedHashes.contains(name))
            candidates.push_back({{"sha256", name},
                                  {"status", "unreferenced-in-scanned-local-revisions"},
                                  {"externalOrUnknownReferencesProtected", true},
                                  {"deleteAllowed", false}});
    }
    auto document = presentation(draft());
    for (const auto &[id, texture] : resources()->textures) {
        unsigned uses{};
        const auto walk = [&](const auto &self, const Json &j) -> void {
            if (j.is_object())
                for (const auto &[key, v] : j.items()) {
                    if ((key == "texture" || key == "normalTexture" || key == "ormTexture" ||
                         key == "emissiveTexture" || key == "environment") &&
                        v.is_number_unsigned() && v.get<TextureId>() == id)
                        ++uses;
                    self(self, v);
                }
            else if (j.is_array())
                for (const auto &v : j)
                    self(self, v);
        };
        walk(walk, document);
        resourceUsage.push_back({{"texture", id},
                                 {"uses", uses},
                                 {"shared", uses > 1},
                                 {"bytes", texture->image.rgba.size()},
                                 {"unreferencedCandidate", uses == 0},
                                 {"deleteAllowed", false}});
    }
    return {{"references", rows},
            {"resourceUsage", resourceUsage},
            {"missingOrModified", missing},
            {"unreferencedCandidates", candidates},
            {"revisionsScanned", scanned},
            {"metadataBytesInspected", metadataBytes},
            {"assetHashBytesInspected", verifiedBytes},
            {"limits",
             {{"revisions", 256},
              {"references", 4096},
              {"metadataBytes", 32ULL * 1024 * 1024},
              {"assetHashBytes", 256ULL * 1024 * 1024}}},
            {"unknownOrExternalReferencesProtected", true},
            {"incompleteScan", unknown},
            {"installedPackages", "external references conservatively protected"},
            {"orphanDeletionAvailable", false}};
}
void Workspace::recordUsage() {
    auto s = state();
    require(s.value("usageReports", Json::array()).size() < 32, "Usage report history budget");
    auto report = usage();
    report["format"] = "mrr-private-offline-usage";
    report["sourceDocumentSha256"] = project::sha256(Json(session_->document()).dump());
    const auto stored = session_->vault().put(report.dump());
    const auto key = "private/offline/usage/" + stored.sha256 + ".json";
    s["usageReports"].push_back({{"file", key},
                                 {"sourceDocumentSha256", report["sourceDocumentSha256"]},
                                 {"capture", base_->origin.id}});
    session_->edit("Save read-only asset usage evidence", [&](auto &d) {
        d.files[key] = stored;
        d.authoring["offlineScene"] = s;
    });
}
void Workspace::screenshot(const std::filesystem::path &file, const RgbaImage &image, std::string view) {
    writeScreenshot(file, image);
    const auto stored = session_->vault().import(file);
    auto s = state();
    require(s.at("screenshots").size() < 256, "Screenshot history budget");
    const auto key = "private/offline/screenshots/" + stored.sha256 + ".png";
    s["screenshots"].push_back({{"file", key},
                                {"capture", base_->origin.id},
                                {"view", view},
                                {"draft", project::sha256(s.at("scene").dump())},
                                {"width", image.width},
                                {"height", image.height},
                                {"encoding", "top-down RGBA8 PNG; no gamma transform"}});
    session_->edit("Capture private screenshot", [&](auto &d) {
        d.files[key] = stored;
        d.authoring["offlineScene"] = s;
    });
}
} // namespace mrr::scene_capture
