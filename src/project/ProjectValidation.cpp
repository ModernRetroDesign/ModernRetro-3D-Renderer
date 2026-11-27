// SPDX-License-Identifier: MIT
#include "../analysis/AnalysisJson.hpp"
#include "ProjectIo.hpp"
#include <ModernRetro3dRenderer/AudioProfile.hpp>
#include <ModernRetro3dRenderer/Cinematic.hpp>
#include <ModernRetro3dRenderer/Environment.hpp>
#include <ModernRetro3dRenderer/ProfileWizard.hpp>
#include <ModernRetro3dRenderer/Profiles.hpp>
#include <ModernRetro3dRenderer/ReconstructionProject.hpp>
#include <ModernRetro3dRenderer/RemasterPackage.hpp>
#include <algorithm>
#include <set>
#include <sstream>
#include <fstream>

namespace mrr::project {
bool Preflight::ok() const {
    return std::ranges::none_of(findings, [](const Finding &f) { return f.blocking; });
}
std::vector<std::string> componentDependencies(const Path &input, const Component &c, const Target &target) {
    safeRoot(input);
    const auto root = std::filesystem::canonical(input);
    std::set<std::string> found;
    auto add = [&](const Path &p) {
        const auto rel = p.is_absolute() ? p.lexically_relative(root).generic_string() : p.generic_string();
        safeRelative(rel);
        const auto checked = confined(root, rel);
        demand(std::filesystem::is_regular_file(checked), "missing component dependency");
        found.insert(rel);
    };
    auto atlas = [&](const Path &p) {
        add(p);
        auto a = loadSpriteAtlas(p.is_absolute() ? p : root / p);
        add(a.texture);
    };
    demand(!c.document.empty(), "component has no document");
    add(c.document);
    const auto path = confined(root, c.document);
    const auto bytes = readFile(path, 4 * 1024 * 1024);
    const auto j = analysis::detail::parseJson(bytes, 4 * 1024 * 1024);
    const audio::Binding binding{target.system, target.backend, target.backendCommit, target.sha256.front()};
    if (c.kind == "visual" || c.kind == "character" || c.kind == "material" || c.kind == "ui") {
        ProfileManager m(root);
        const auto p = m.prepare(j.at("id").get<std::string>());
        demand(p->path == path, "component visual identity resolves to another document");
        demand(p->system == target.system && p->backend == target.backend,
               "visual system/backend identity mismatch");
        for (const auto &hash : target.sha256)
            demand(std::ranges::find(p->romHashes, hash) != p->romHashes.end(),
                   "visual does not declare the project game hash");
        for (const auto &[dep, unused] : p->dependencies) {
            static_cast<void>(unused);
            add(dep);
        }
    } else if (c.kind == "game") {
        ProfileManager m(root);
        std::ostringstream result;
        m.validate(path, result);
        demand(j.at("system") == target.system &&
                   std::ranges::find(j.at("backends"), Json(target.backend)) != j.at("backends").end(),
               "game profile target mismatch");
        for (const auto &hash : target.sha256)
            demand(std::ranges::find(j.at("romHashes"), Json(hash)) != j.at("romHashes").end(),
                   "game profile hash mismatch");
    } else if (c.kind == "decoder") {
        const auto p = analysis::parseProgram(bytes);
        for (const auto &o : p.objects)
            if (!o.spriteAtlas.empty())
                atlas(o.spriteAtlas);
    } else if (c.kind == "audio") {
        auto p = audio::loadProfile(root, path, binding);
        for (const auto &[id, a] : p->assets) {
            static_cast<void>(id);
            add(a.path);
        }
    } else if (c.kind == "cinematic") {
        auto p = cinematic::loadProfile(root, path, binding);
        for (const auto &[id, a] : p->assets) {
            static_cast<void>(id);
            add(a.path);
        }
        if (p->graphics.contains("__font"))
            atlas(p->font);
        if (p->graphics.contains("__portrait"))
            atlas(p->portrait);
        for (const auto &[id, a] : p->assets) {
            static_cast<void>(id);
            if (a.path.extension() == ".json")
                atlas(a.path);
        }
    } else if (c.kind == "environment") {
        auto p = environment::loadProfile(root, path, binding);
        for (const auto &[id, a] : p->assets) {
            static_cast<void>(id);
            if (!a.path.empty())
                add(a.path);
            for (const auto &face : a.faces)
                add(face);
        }
    } else if (c.kind == "art") {
        static_cast<void>(art::parseProfile(bytes));
    } else if (c.kind == "reconstruction" || c.kind == "wizard") {
        const auto ctx = analysis::detail::context(j.at("context"));
        demand(ctx.console == target.system && ctx.backend == target.backend &&
                   ctx.revision == target.backendCommit &&
                   std::ranges::find(target.sha256, ctx.romHash) != target.sha256.end(),
               "authoring context mismatch");
        if (c.kind == "wizard") {
            auto p = authoring::parseWizard(bytes, ctx);
            for (const auto &a : p.assets)
                if (!a.file.empty()) {
                    add(a.file);
                    if (Path(a.file).extension() == ".json")
                        atlas(a.file);
                }
        } else {
            auto p = reconstruction::parseProject(bytes, ctx, root);
            for (const auto &a : p.library.assets())
                if (!a.file.empty()) {
                    add(a.file);
                    if (Path(a.file).extension() == ".json")
                        atlas(a.file);
                }
        }
    } else if (c.kind == "rules") {
        static_cast<void>(reconstruction::parseRulePack(bytes));
    } else
        demand(c.kind == "metadata", "component validator unavailable");
    for (const auto &p : c.files) {
        if (Path(p).extension() == ".bin")
            demand(found.contains(p), "opaque binary payload is not a validated glTF dependency");
        add(p);
    }
    return {found.begin(), found.end()};
}
static bool portablePath(const std::string &path) {
    const auto p = Path(path);
    auto ext = p.extension().string();
    for (auto &c : ext)
        if (c >= 'A' && c <= 'Z')
            c = char(c - 'A' + 'a');
    const std::set<std::string> allowed{".json", ".rgba", ".png",  ".gltf", ".glb", ".bin",  ".wav",
                                        ".ogg",  ".mp3",  ".flac", ".mp4",  ".mkv", ".webm", ".srt"};
    const std::set<std::string> forbidden{"roms",     "bios",         "firmware",   "saves",   "states",
                                          "captures", "observations", "recordings", "private", "local",
                                          "controllers","controller-profiles","memory-cards","game-saves"};
    for (const auto &part : p) {
        auto lower = part.string();
        for (auto &c : lower)
            if (c >= 'A' && c <= 'Z')
                c = char(c - 'A' + 'a');
        if (forbidden.contains(lower) || lower == ".git" || lower == ".codex" || lower == ".agents")
            return false;
    }
    return allowed.contains(ext);
}
Preflight preflight(const Document &d, const Path &root, bool portable, const Limits &limits,
                    const Operation &op) {
    Preflight result;
    auto finding = [&](std::string status, std::string id, std::string code, std::string message,
                       bool block) {
        result.findings.push_back(
            {std::move(status), std::move(id), std::move(code), std::move(message), block});
    };
    try {
        validate(d, limits);
    } catch (const std::exception &) {
        finding("INCOMPATIBLE", "project", "schema", "Invalid project metadata, identities or bounds", true);
        return result;
    }
    if ((d.target.backend == "ares" &&
         (d.target.backendVersion != "v148" ||
          d.target.backendCommit != "0aafd85789215e84e1e43415c07d4c88461b7899")) ||
        (d.target.backend == "sameboy" &&
         (d.target.backendVersion != "1.0.5" ||
          d.target.backendCommit != "ea667ad79aa28409f034b1fd6da7304e1844750d")))
        finding("INCOMPATIBLE", "backend", "pinned-core",
                "Project requires a different emulator revision; the pinned core is unchanged", true);
    if (d.target.backend != "ares" && d.target.backend != "sameboy")
        finding("UNSUPPORTED_INTEGRATION", "backend", "backend",
                "No installed emulator integration is qualified for this backend identity", true);
    std::map<std::string, const Component *> ids;
    for (const auto &c : d.components)
        ids[c.id] = &c;
    std::set<std::string> used;
    std::set<std::string> consumers;
    unsigned n{};
    for (const auto &c : d.components) {
        op.check("component-preflight", n++, unsigned(d.components.size()));
        if (!c.enabled) {
            finding("SUPPORTED_WITH_RESTRICTIONS", c.id, "disabled",
                    "Module disabled; Original/lower presentation remains", false);
            continue;
        }
        bool missing{};
        const auto consumer = consumerKind(c);
        if (!consumer.empty() && !consumers.insert(consumer).second)
            finding("INCOMPATIBLE", c.id, "consumer-conflict",
                    "Multiple enabled complete profiles target the same presentation consumer; choose one or "
                    "disable a component",
                    true);
        for (const auto &id : c.requiresComponents)
            if (!ids.contains(id) || !ids.at(id)->enabled) {
                missing = true;
                finding("MISSING_DEPENDENCY", c.id, "module", "Required component unavailable: " + id,
                        c.required);
            }
        try {
            auto deps = componentDependencies(root, c, d.target);
            for (const auto &path : deps) {
                used.insert(path);
                if (!d.files.contains(path)) {
                    missing = true;
                    finding("MISSING_DEPENDENCY", c.id, "asset",
                            "Dependency absent from project manifest: " + path, c.required);
                }
            }
            if (!missing)
                finding("CONFIGURED_UNVERIFIED", c.id, "validated",
                        "Existing document/resource validators pass; gameplay/coverage remains unverified",
                        false);
        } catch (const std::exception &) {
            finding("MISSING_DEPENDENCY", c.id, "validation",
                    "Component or its resource/identity validation failed; Original fallback retained",
                    c.required);
        }
    }
    for (const auto &[path, f] : d.files) {
        try {
            op.check("file-preflight");
            const auto p = confined(root, path);
            demand(std::filesystem::file_size(p) == f.bytes &&
                       fileSha256(p, limits.fileBytes, op) == f.sha256,
                   "asset integrity");
            if(portable) {
                std::ifstream input(p,std::ios::binary);char header[12]{};input.read(header,12);
                if(input.gcount()>=8 && std::string_view(header,8)=="MRRVKC1\n")
                    finding("INCOMPATIBLE","privacy","private-cache","Renderer cache is private: "+path,true);
                if(input.gcount()==12&&std::string_view(header,4)=="RIFF"&&std::string_view(header+8,4)=="AVI ") {
                    input.clear();input.seekg(0);std::string prefix(std::size_t(std::min<std::uint64_t>(f.bytes,65536)),0);
                    input.read(prefix.data(),std::streamsize(prefix.size()));
                    if(prefix.find("MRR_PRIVATE_RECORDING")!=std::string::npos)
                        finding("INCOMPATIBLE","privacy","private-recording","Local video recording is private: "+path,true);
                }
            }
        } catch (const std::exception &) {
            finding("INCOMPATIBLE", "project", "integrity", "Missing/modified asset: " + path, true);
        }
        if (!used.contains(path))
            result.unused.push_back(path);
        if (portable && Path(path).extension() == ".json") {
            try {
                const auto source = analysis::detail::parseJson(
                    readFile(confined(root, path), limits.documentBytes), limits.documentBytes, 500000);
                if (source.is_object()) {
                    const auto format = source.value("format", std::string{});
                    if (format == "mrr-observation" || format == "mrr-discoveries" ||
                        format == "mrr-native-state" || format=="mrr-private-progress-export" ||
                        format=="mrr-private-progress-device" || format=="mrr-controller-preferences" ||
                        format=="mrr-controller-profile" || format=="mrr-game-set" || format=="mrr-private-launch" ||
                        format=="mrr-private-startup-report" || format=="mrr-private-renderer-cache-directory" ||
                        format=="mrr-private-pipeline-cache-index" || format=="mrr-private-vulkan-pipeline-cache" || format=="mrr-private-photo-bookmark" ||
                        format=="mrr-private-recording-session" || format=="mrr-display-preferences" ||
                        format=="mrr-presentation-preferences" || format=="mrr-display-output-preferences")
                        finding("INCOMPATIBLE", "privacy", "private-source",
                                "Native observations, game progress, input preferences and states remain private: " + path,
                                true);
                }
            } catch (const std::exception &) {
                finding("INCOMPATIBLE", "project", "json", "Invalid portable JSON document: " + path, true);
            }
        }
        if (portable && Path(path).extension() == ".bin" && !used.contains(path))
            finding("INCOMPATIBLE", "privacy", "opaque-binary",
                    "Binary payload has no validated glTF owner: " + path, true);
        if (portable && (!portablePath(path) || !f.rights.reviewed || !f.rights.redistribute ||
                         f.rights.creator.empty() || f.rights.license.empty() || f.rights.source.empty() ||
                         f.rights.attribution.empty()))
            finding("INCOMPATIBLE", "rights", "rights",
                    "Export excluded until explicit redistribution/rights review: " + path, true);
    }
    if (portable && !d.authoring.empty())
        finding("INCOMPATIBLE", "project", "private-drafts",
                "Private authoring drafts must be removed from the portable projection", true);
    for (const auto &p : result.unused)
        finding("SUPPORTED_WITH_RESTRICTIONS", "project", "unused", "Declared but unused file: " + p, false);
    result.dependencies.assign(used.begin(), used.end());
    finding("NOT_YET_VERIFIED", "native", "playability",
            "Package validation does not establish game playability or semantic coverage", false);
    finding("UNSUPPORTED_INTEGRATION", "native", "production-states",
            "N64 and retail/disc PS1 production save states remain disabled; project recovery is independent",
            false);
    return result;
}
void captureComponent(Session &s, const Path &root, Component c, const std::map<std::string, Rights> &rights,
                      const Operation &op) {
    const auto deps = componentDependencies(root, c, s.document().target);
    std::map<std::string, File> files;
    for (const auto &path : deps) {
        op.check("component-import");
        const auto r = rights.find(path);
        files[path] = s.vault().import(confined(root, path), r == rights.end() ? Rights{} : r->second, op);
    }
    c.files = deps;
    s.edit("Import " + c.kind, [&](Document &d) {
        for (auto &[path, f] : files)
            d.files[path] = std::move(f);
        auto old = std::ranges::find(d.components, c.id, &Component::id);
        if (old == d.components.end())
            d.components.push_back(c);
        else
            *old = c;
    });
}
} // namespace mrr::project
