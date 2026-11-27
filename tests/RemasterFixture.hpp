// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/ProfileWizard.hpp>
#include <ModernRetro3dRenderer/ReconstructionProject.hpp>
#include <ModernRetro3dRenderer/RemasterPackage.hpp>
#include <fstream>

namespace mrr::project::fixture {
inline constexpr auto hash = "d7c2c2813c3a4f6f3dc60bfee017e9687d3df8d0e567736c419d13571ad7c24b";
inline Rights rights() {
    return {"ModernRetro3dRenderer contributors",
            "MIT",
            "Repository original owned fixtures (no game extraction)",
            "ModernRetro3dRenderer original fixture contributors",
            {"M25 authored composition; media observation mappings remain unverified"},
            true,
            true,
            true};
}
inline Document document() {
    Document d;
    d.id = "m25-owned";
    d.name = "M25 original complete remaster";
    d.creator = "ModernRetro3dRenderer contributors";
    d.target = {"nes-ntsc", "ares", "v148", "0aafd85789215e84e1e43415c07d4c88461b7899", {hash}};
    d.modes = {"enhanced2d"};
    return d;
}
inline void source(const Path &repository, const Path &destination) {
    safeRoot(repository);
    if (!std::filesystem::create_directory(destination))
        throw std::runtime_error("Owned fixture destination exists");
    std::ifstream manifest(repository / "cmake/ReleaseFiles.txt");
    std::string line;
    // Use the reviewed public runtime list, never recurse through generated or
    // private development profiles/captures/game libraries.
    while (std::getline(manifest, line)) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (!line.starts_with("profiles/"))
            continue;
        const auto relative = line.substr(9);
        safeRelative(relative);
        const auto from = confined(repository, line);
        const auto to = confined(destination, relative, true);
        std::filesystem::copy_file(from, to);
    }
    auto read = [&](std::string_view rel) {
        return Json::parse(readFile(confined(destination, rel), 4 * 1024 * 1024));
    };
    auto visual = read("visuals/interface-art.json");
    visual["id"] = "m25-owned-visual";
    visual["name"] = "M25 original UI, sprite, rig and material composition";
    visual["assets"].push_back(
        {{"id", "m25-rig"}, {"kind", "skeletal"}, {"file", "assets/characters/robot.glb"}});
    visual["assets"].push_back({{"id", "m25-pbr"}, {"kind", "mesh"}, {"file", "assets/pbr-barricade.gltf"}});
    atomicJson(destination, "visuals/m25-owned-visual.json", visual);
    const auto target = document().target;
    const Json binding{{"system", target.system},
                       {"backend", target.backend},
                       {"revision", target.backendCommit},
                       {"sha256", hash}};
    auto audio = read("audio/signal-audio.json");
    audio["id"] = "m25-audio";
    audio["name"] = "M25 manual original audio preview";
    audio["binding"] = binding;
    audio["mode"] = "original";
    audio["musicSource"]["verified"] = false;
    audio["musicSource"]["evidence"] = "Unverified in the UI fixture; explicit authored preview only";
    audio["effects"] = Json::array();
    audio.erase("guard");
    audio["music"] = Json::object();
    atomicJson(destination, "audio/m25-audio.json", audio);
    auto movie = read("cinematics/signal-cinematic.json");
    movie["id"] = "m25-cinematic";
    movie["name"] = "M25 manual movie and subtitle preview";
    movie["binding"] = binding;
    movie["mode"] = "original";
    for (auto &[key, value] : movie["detection"].items())
        if (value.is_object() && value.contains("verified")) {
            value["verified"] = false;
            value["evidence"] = "Unverified for this fixture; explicit authored media preview only";
        }
    for (auto &sequence : movie["sequences"]) {
        sequence["verified"] = false;
        sequence["evidence"] = "Authored preview, no native semantic claim";
    }
    atomicJson(destination, "cinematics/m25-cinematic.json", movie);
    auto environment = read("environments/owned-showroom.json");
    environment["id"] = "m25-environment";
    environment["name"] = "M25 authored environment preview";
    environment["binding"] = binding;
    atomicJson(destination, "environments/m25-environment.json", environment);
    analysis::Context context{target.backend, target.system, hash, target.backendCommit,
                              "m25-authoring-only"};
    analysis::DecoderProgram program;
    program.scene = "m25-authoring-draft";
    program.complete = false;
    atomicJson(destination, "authoring/m25-decoder.json", Json::parse(analysis::serializeProgram(program)));
    authoring::WizardProgress wizard;
    wizard.context = context;
    wizard.id = "m25-wizard";
    wizard.name = "Original M25 wizard draft";
    wizard.program = program;
    atomicJson(destination, "authoring/m25-wizard.json", Json::parse(authoring::serializeWizard(wizard)));
    reconstruction::Project reconstruction;
    reconstruction.context = context;
    reconstruction.rules.author = rights().creator;
    reconstruction.rules.source = rights().source;
    reconstruction::AssetMetadata asset;
    asset.id = "original-robot";
    asset.file = "assets/characters/robot-8.json";
    asset.actor = "articulated-robot";
    asset.kind = reconstruction::AssetKind::atlas;
    asset.author = rights().creator;
    asset.license = "MIT";
    asset.source = rights().source;
    reconstruction.library.add(asset, destination);
    atomicJson(destination, "authoring/m25-reconstruction.json",
               Json::parse(reconstruction::serializeProject(reconstruction)));
    atomicJson(destination, "authoring/m25-rules.json",
               Json::parse(reconstruction::serializeRulePack(reconstruction.rules)));
}
inline std::vector<Component> components() {
    return {
        {"visual",
         "visual",
         "visuals/m25-owned-visual.json",
         {},
         {},
         {"visual/active", "sprite/player", "ui/theme", "material/portrait", "character/rig"}},
        {"audio", "audio", "audio/m25-audio.json", {}, {}, {"audio/active", "music/title"}},
        {"cinematic", "cinematic", "cinematics/m25-cinematic.json", {}, {}, {"cinematic/active"}},
        {"environment", "environment", "environments/m25-environment.json", {}, {}, {"environment/active"}},
        {"art", "art", "art/enhanced-pixel.json", {}, {}, {"art/active"}},
        {"decoder", "decoder", "authoring/m25-decoder.json", {}, {}, {"decoder/draft"}},
        {"wizard", "wizard", "authoring/m25-wizard.json", {}, {}, {"wizard/draft"}},
        {"reconstruction",
         "reconstruction",
         "authoring/m25-reconstruction.json",
         {},
         {},
         {"reconstruction/workspace"}},
        {"rules", "rules", "authoring/m25-rules.json", {}, {}, {"rules/reusable"}}};
}
inline void capture(Session &s, const Path &source, const Operation &op = {}) {
    for (auto c : components()) {
        const auto deps = componentDependencies(source, c, s.document().target);
        std::map<std::string, Rights> reviewed;
        for (const auto &p : deps)
            reviewed[p] = rights();
        captureComponent(s, source, c, reviewed, op);
    }
}
} // namespace mrr::project::fixture
