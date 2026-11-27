// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/ArtProfileExport.hpp>
#include <algorithm>
#include <nlohmann/json.hpp>
#include <regex>
#include <stdexcept>
namespace mrr::art {
authoring::ProfilePackage profileSnapshot(ProfileManager &manager, std::string_view visual,
                                          const Profile &policy, std::span<const Derivative> derivatives) {
    auto pack = authoring::collectSnapshot(manager, visual, "Art Direction workspace");
    auto path = "visuals/" + std::string(visual) + ".json";
    auto file = pack.files.find(path);
    if (file == pack.files.end())
        throw std::runtime_error("Visual profile source missing from snapshot");
    auto j = nlohmann::json::parse(file->second);
    j["version"] = 2;
    j["artDirection"] = nlohmann::json::parse(profileJson(policy));
    for (const auto &d : derivatives) {
        validateImage(d.image);
        if (!std::regex_match(d.asset, std::regex("[A-Za-z0-9][A-Za-z0-9_.-]{0,39}")))
            throw std::runtime_error("Derivative asset identifier limit");
        auto &assets = j.at("assets");
        auto it =
            std::find_if(assets.begin(), assets.end(), [&](const auto &a) { return a.at("id") == d.asset; });
        if (it == assets.end() || it->contains("builtin"))
            throw std::runtime_error("Derivative must target a registered external image");
        const auto source = *it;
        const auto sourceId = d.asset + "-source";
        if (std::any_of(assets.begin(), assets.end(), [&](const auto &a) { return a.at("id") == sourceId; }))
            throw std::runtime_error("Source-copy identifier already exists");
        const auto prefix = "assets/art-" + d.asset + "/";
        auto add = [&](std::string name, const RgbaImage &im, bool linear) {
            const auto id = d.asset + "-art-" + name;
            const auto p = prefix + name + ".rgba";
            if (pack.files.contains(p))
                throw std::runtime_error("Derivative path already exists");
            pack.files[p] = std::string(reinterpret_cast<const char *>(im.rgba.data()), im.rgba.size());
            pack.assetRights[p] = {"Art Direction workspace",
                                   "unknown/private",
                                   "Non-destructive local derivative",
                                   "Source rights require review",
                                   false,
                                   false};
            assets.push_back({{"id", id},
                              {"kind", "texture"},
                              {"file", p},
                              {"dimensions", {im.width, im.height}},
                              {"colorSpace", linear ? "linear" : "srgb"}});
            return id;
        };
        // Replace the target declaration first; appending can invalidate JSON iterators.
        const auto index = std::size_t(it - assets.begin());
        assets[index]["file"] = prefix + (d.atlasJson.empty() ? "base.rgba" : "atlas.json");
        assets[index].erase("mipmaps");
        if (d.atlasJson.empty()) {
            assets[index]["dimensions"] = {d.image.width, d.image.height};
            assets[index]["kind"] = "texture";
        }
        pack.files[prefix + "base.rgba"] =
            std::string(reinterpret_cast<const char *>(d.image.rgba.data()), d.image.rgba.size());
        pack.assetRights[prefix + "base.rgba"] = {"Art Direction workspace",
                                                  "unknown/private",
                                                  "Local derivative",
                                                  "Not approved for redistribution",
                                                  false,
                                                  false};
        if (!d.atlasJson.empty()) {
            pack.files[prefix + "atlas.json"] = scaledAtlasJson(d.atlasJson, d.atlasScale, "base.rgba");
            pack.assetRights[prefix + "atlas.json"] = {"Art Direction workspace",
                                                       "unknown/private",
                                                       "Original metadata with scaled texture rectangles",
                                                       "Logical sizing preserved",
                                                       false,
                                                       false};
        }
        auto original = source;
        original["id"] = sourceId;
        assets.push_back(std::move(original));
        if (!d.atlasJson.empty()) {
            const auto totalScale = d.atlasScale * manager.prepare(visual)->assets.at(d.asset)->textureScale;
            auto appearance = [&](nlohmann::json &a) {
                if (a.value("asset", std::string{}) == d.asset && a.contains("sizing") &&
                    a["sizing"].contains("pixelPivot"))
                    for (auto &n : a["sizing"]["pixelPivot"])
                        n = n.get<float>() * totalScale;
            };
            for (auto &rule : j["rules"])
                appearance(rule["appearance"]);
            if (j.contains("defaults"))
                appearance(j["defaults"]);
        }
        // The derivative is already processed. Never process it a second time on reload.
        j["artDirection"]["assets"][d.asset]["processAuthored"] = false;
        j["artDirection"]["assets"][d.asset]["provenance"] =
            d.provenanceJson.empty()
                ? nlohmann::json{{"source", "Registered source asset " + d.asset},
                                 {"sourceHash",
                                  imageHash(manager.prepare(visual)->assets.at(d.asset)->image)},
                                 {"outputHash", imageHash(d.image)},
                                 {"generator", "mrr-art-1"},
                                 {"license", "unknown/private"},
                                 {"redistributionAllowed", false},
                                 {"history", "Non-destructive private derivative; source asset retained"}}
                : nlohmann::json::parse(d.provenanceJson);
        j["artDirection"]["assets"][sourceId] = {{"excluded", true}};
        if (d.maps) {
            validateMaps(*d.maps);
            auto normal = add("normal", d.maps->normal, true), orm = add("orm", d.maps->orm, true),
                 emission = add("emissive", d.maps->emissive, false);
            add("height", d.maps->height, true);
            for (auto &material : j["materials"])
                if (material.value("value", nlohmann::json::object()).value("texture", std::string{}) ==
                    d.asset) {
                    auto &v = material["value"];
                    v["normalTexture"] = normal;
                    v["ormTexture"] = orm;
                    v["emissiveTexture"] = emission;
                    v["normalScale"] = v["roughness"] = v["metallic"] = v["occlusion"] = 1;
                    v["emission"] = d.emissiveIntensity;
                    v["emissionPulse"] = d.emissivePulse;
                    v["emissiveColor"] = {1, 1, 1};
                }
        }
    }
    file->second = j.dump(2);
    pack.quality = "draft";
    pack.limitations = "Private art-direction derivative; source rights and generated material candidates "
                       "require review. Native execution and save-state gates unchanged.";
    return pack;
}
} // namespace mrr::art
