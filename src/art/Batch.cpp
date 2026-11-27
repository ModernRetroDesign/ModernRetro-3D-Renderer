// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/ArtBatch.hpp>
#include <ModernRetro3dRenderer/ProfileExchange.hpp>
#include <algorithm>
#include <chrono>
#include <fstream>
#include <nlohmann/json.hpp>
#include <regex>
#include <sstream>
#include <stdexcept>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

namespace mrr::art {
namespace {
using J = nlohmann::json;
void need(bool b, std::string_view s) {
    if (!b)
        throw std::runtime_error("Art batch: " + std::string(s));
}
std::string read(const std::filesystem::path &p, std::size_t max) {
    std::ifstream f(p, std::ios::binary | std::ios::ate);
    need(f && f.tellg() >= 0 && f.tellg() <= std::streampos(max), "file size/read");
    std::string s(std::size_t(f.tellg()), '\0');
    f.seekg(0);
    need(bool(f.read(s.data(), std::streamsize(s.size()))), "file read");
    return s;
}
void write(const std::filesystem::path &p, std::string_view text) {
    need(!std::filesystem::exists(p), "refusing overwrite");
    std::ofstream f(p, std::ios::binary);
    f.write(text.data(), std::streamsize(text.size()));
    f.close();
    need(bool(f), "file write");
}
void safe(const std::filesystem::path &p) {
    for (auto current = std::filesystem::absolute(p); !current.empty(); current = current.parent_path()) {
        if (std::filesystem::exists(current))
            need(!std::filesystem::is_symlink(current), "linked path rejected");
#ifdef _WIN32
        const auto attributes = GetFileAttributesW(current.c_str());
        need(attributes == INVALID_FILE_ATTRIBUTES || !(attributes & FILE_ATTRIBUTE_REPARSE_POINT),
             "reparse path rejected");
#endif
        if (current == current.parent_path())
            break;
    }
}
std::filesystem::path confined(const std::filesystem::path &root, std::string_view s) {
    std::filesystem::path rel(s);
    need(!rel.empty() && !rel.is_absolute() && !rel.has_root_path() && s.find(':') == s.npos, "source path");
    for (const auto &part : rel)
        need(part != "..", "source parent traversal");
    auto p = std::filesystem::weakly_canonical(root / rel);
    auto relative = p.lexically_relative(std::filesystem::canonical(root));
    need(!relative.empty() && *relative.begin() != "..", "source escapes root");
    safe(root / rel);
    return p;
}
J rights(const Provenance &p) {
    need(p.source.size() <= 1024 && p.author.size() <= 256 && p.license.size() <= 256 &&
             p.game.size() <= 256 && p.history.size() <= 8192,
         "provenance budget");
    return {{"source", p.source},
            {"author", p.author},
            {"license", p.license},
            {"game", p.game},
            {"history", p.history},
            {"authored", p.authored},
            {"redistributionAllowed", p.redistributionAllowed}};
}
J configuration(const BatchAsset &a) {
    J j = {{"tool", "mrr-art-1"},
           {"sourceHash", imageHash(a.image)},
           {"hashAlgorithm", "fnv1a64-dimensions-rgba"},
           {"texture", J::parse(textureOptionsJson(a.texture))},
           {"atlasHash", bytesHash(a.atlasJson)},
           {"provenance", rights(a.provenance)}};
    if (a.maps)
        j["maps"] = J::parse(mapOptionsJson(*a.maps));
    for (const auto &[name, im] : std::array<std::pair<const char *, const std::optional<RgbaImage> *>, 5>{
             {{"height", &a.height},
              {"roughness", &a.roughness},
              {"metallic", &a.metallic},
              {"ao", &a.ao},
              {"emissive", &a.emissive}}})
        if (*im)
            j[std::string(name) + "Hash"] = imageHash(**im);
    return j;
}
bool validCache(const std::filesystem::path &folder, const J &config, J &manifest) {
    if (!std::filesystem::exists(folder))
        return false;
    safe(folder);
    try {
        manifest = J::parse(read(folder / "manifest.json", 256 * 1024));
        if (manifest.at("configuration") != config)
            return false;
        if (!manifest.at("outputs").is_array() || manifest.at("outputs").empty() ||
            manifest.at("outputs").size() > 8)
            return false;
        std::set<std::string> expected{"base.rgba", "base.tga"};
        if (config.contains("maps"))
            for (auto name : {"normal.rgba", "orm.rgba", "height.rgba", "emissive.rgba"})
                expected.insert(name);
        if (config.at("atlasHash") != bytesHash(""))
            expected.insert("atlas.json");
        for (const auto &file : manifest.at("outputs")) {
            const auto name = file.at("file").get<std::string>();
            if (!std::regex_match(name, std::regex("[a-z-]+\\.(rgba|json|tga)")))
                return false;
            if (!expected.erase(name))
                return false;
            safe(folder / name);
            if (std::filesystem::hard_link_count(folder / name) != 1)
                return false;
            const auto bytes = read(folder / name, 128 * 1024 * 1024);
            if (bytes.size() != file.at("bytes").get<std::size_t>() ||
                bytesHash(bytes) != file.at("hash").get<std::string>())
                return false;
        }
        return expected.empty();
    } catch (const std::exception &) {
        return false;
    }
}
} // namespace
BatchResult processBatch(const std::filesystem::path &root, std::span<const BatchAsset> assets, Limits limits,
                         std::stop_token stop, std::atomic<float> *progress) {
    need(!assets.empty() && assets.size() <= 512, "asset count");
    safe(root);
    std::filesystem::create_directories(root);
    std::set<std::string> ids;
    std::uint64_t inputs{};
    for (const auto &a : assets) {
        need(std::regex_match(a.id, std::regex("[A-Za-z0-9][A-Za-z0-9_.-]{0,63}")) && a.id != "." &&
                 a.id != ".." && ids.insert(a.id).second,
             "duplicate/invalid asset identifier");
        validateImage(a.image, limits);
        validate(a.texture);
        inputs += a.image.rgba.size();
        for (const auto *im : {&a.height, &a.roughness, &a.metallic, &a.ao, &a.emissive})
            if (*im) {
                validateImage(**im, limits);
                inputs += (**im).rgba.size();
            }
        need(inputs <= limits.memoryBytes / 2, "resident batch input budget");
    }
    BatchResult result;
    J summary = {{"type", "mrr-art-batch"}, {"version", 1}, {"assets", J::array()}};
    const auto begin = std::chrono::steady_clock::now();
    for (const auto &a : assets) {
        need(!stop.stop_requested(), "cancelled");
        const auto w = a.texture.width ? a.texture.width : a.image.width * a.texture.scale,
                   h = a.texture.height ? a.texture.height : a.image.height * a.texture.scale;
        need(inputs + std::uint64_t(w) * h * 4 * (a.maps ? 20 : 8) <= limits.memoryBytes,
             "batch working-set budget");
        need(!a.maps || a.texture.channels == Channels::srgb,
             "material candidates require color input semantics");
        const auto config = configuration(a);
        const auto key = bytesHash(a.id + config.dump());
        const auto folder = root / (a.id + "-" + key);
        J manifest;
        if (validCache(folder, config, manifest)) {
            ++result.cacheHits;
            summary["assets"].push_back({{"id", a.id},
                                         {"folder", folder.filename().generic_string()},
                                         {"cacheHit", true},
                                         {"manifest", manifest}});
        } else {
            need(!std::filesystem::exists(folder),
                 "corrupt/stale immutable cache entry; choose a clean generated root");
            const auto stage =
                root / (".art-stage-" + key + "-" +
                        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
            need(std::filesystem::create_directory(stage), "cannot create stage");
            try {
                const auto assetBegin = std::chrono::steady_clock::now();
                RgbaImage enhanced;
                std::string atlas;
                if (a.atlasJson.empty())
                    enhanced = enhance(a.image, a.texture, limits, stop);
                else {
                    std::istringstream input(a.atlasJson);
                    const auto source = readSpriteAtlas(input);
                    auto transformed = enhanceAtlas(a.image, source, a.texture, limits, stop);
                    enhanced = std::move(transformed.image);
                    atlas = scaledAtlasJson(a.atlasJson, a.texture.scale, "base.rgba");
                    write(stage / "atlas.json", atlas);
                }
                writeRgba(stage / "base.rgba", enhanced);
                writeTga(stage / "base.tga", enhanced);
                manifest = {
                    {"type", "mrr-art-derivative"},
                    {"version", 1},
                    {"asset", a.id},
                    {"configuration", config},
                    {"width", enhanced.width},
                    {"height", enhanced.height},
                    {"outputs", J::array()},
                    {"reviewRequired", true},
                    {"redistributionWarning", a.provenance.redistributionAllowed
                                                  ? "Rights declaration retained; verify before sharing"
                                                  : "Private/unknown rights: do not redistribute"}};
                if (a.maps) {
                    auto option = *a.maps;
                    auto scaleMap = [&](const std::optional<RgbaImage> &src) {
                        if (!src)
                            return std::optional<RgbaImage>{};
                        TextureOptions o;
                        o.width = enhanced.width;
                        o.height = enhanced.height;
                        o.channels = Channels::linear;
                        o.resample = Resample::bilinear;
                        return std::optional<RgbaImage>(enhance(*src, o, limits, stop));
                    };
                    auto height = scaleMap(a.height), rough = scaleMap(a.roughness),
                         metal = scaleMap(a.metallic), ao = scaleMap(a.ao), emission = scaleMap(a.emissive);
                    auto maps = generateMaps(enhanced, option,
                                             {height ? &*height : nullptr, rough ? &*rough : nullptr,
                                              metal ? &*metal : nullptr, ao ? &*ao : nullptr,
                                              emission ? &*emission : nullptr},
                                             limits, stop);
                    writeRgba(stage / "normal.rgba", maps.normal);
                    writeRgba(stage / "orm.rgba", maps.orm);
                    writeRgba(stage / "height.rgba", maps.height);
                    writeRgba(stage / "emissive.rgba", maps.emissive);
                    manifest["mapMethods"] = {{"normal", maps.normalMethod},
                                              {"height", maps.heightMethod},
                                              {"ao", maps.aoMethod},
                                              {"roughness", maps.roughnessMethod},
                                              {"metallic", maps.metallicMethod},
                                              {"emissive", maps.emissiveMethod},
                                              {"confidence", "authored-or-estimated; review required"}};
                    manifest["materialScalars"] = {{"emissiveIntensity", option.emissiveIntensity},
                                                   {"emissivePulse", option.emissivePulse},
                                                   {"normalScale", 1},
                                                   {"roughness", 1},
                                                   {"metallic", 1},
                                                   {"occlusion", 1}};
                    manifest["mapGenerationMilliseconds"] = maps.milliseconds;
                }
                for (const auto &entry : std::filesystem::directory_iterator(stage)) {
                    const auto bytes = read(entry.path(), limits.memoryBytes);
                    manifest["outputs"].push_back({{"file", entry.path().filename().generic_string()},
                                                   {"hash", bytesHash(bytes)},
                                                   {"bytes", bytes.size()}});
                    result.generatedBytes += bytes.size();
                }
                std::sort(manifest["outputs"].begin(), manifest["outputs"].end(),
                          [](const auto &x, const auto &y) { return x.at("file") < y.at("file"); });
                manifest["processingMilliseconds"] =
                    std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - assetBegin)
                        .count();
                write(stage / "manifest.json", manifest.dump(2));
                need(!stop.stop_requested(), "cancelled");
                authoring::publishNewRoot(stage, folder);
                ++result.processed;
                summary["assets"].push_back({{"id", a.id},
                                             {"folder", folder.filename().generic_string()},
                                             {"cacheHit", false},
                                             {"manifest", manifest}});
            } catch (...) { // Only this freshly-created owned stage is ever removed.
                if (std::filesystem::exists(stage) && stage.parent_path() == root)
                    std::filesystem::remove_all(stage);
                throw;
            }
        }
        if (progress)
            progress->store(float(result.processed + result.cacheHits) / float(assets.size()));
    }
    result.milliseconds =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count();
    summary["processed"] = result.processed;
    summary["cacheHits"] = result.cacheHits;
    summary["generatedBytes"] = result.generatedBytes;
    summary["milliseconds"] = result.milliseconds;
    result.manifest = summary.dump(2);
    return result;
}
std::vector<BatchAsset> loadBatch(const std::filesystem::path &root, std::string_view job) {
    need(job.size() <= 256 * 1024, "job byte limit");
    std::vector<std::set<std::string>> names;
    unsigned nodes{};
    auto j = J::parse(job, [&](int depth, J::parse_event_t event, J &v) {
        need(depth < 24 && ++nodes < 80000, "job depth/node budget");
        if (event == J::parse_event_t::object_start)
            names.emplace_back();
        if (event == J::parse_event_t::key)
            need(names.back().insert(v.get<std::string>()).second, "duplicate job key");
        if (event == J::parse_event_t::object_end)
            names.pop_back();
        return true;
    });
    need(j.is_object() && j.at("type") == "mrr-art-job" && j.at("version").is_number_integer() &&
             j.at("version") == 1 && j.size() == 3,
         "job format");
    need(j.at("assets").is_array() && !j.at("assets").empty() && j.at("assets").size() <= 512, "asset count");
    std::vector<BatchAsset> out;
    std::uint64_t decoded{};
    for (const auto &a : j.at("assets")) {
        for (const auto &[k, v] : a.items()) {
            (void)v;
            need(std::set<std::string>{"id", "file", "width", "height", "texture", "maps", "atlas",
                                       "provenance", "heightMap", "roughnessMap", "metallicMap", "aoMap",
                                       "emissiveMap"}
                     .contains(k),
                 "unknown job field");
        }
        need(a.at("width").is_number_unsigned() && a.at("height").is_number_unsigned() &&
                 a.at("width").get<std::uint64_t>() <= 4096 && a.at("height").get<std::uint64_t>() <= 4096,
             "image dimensions");
        BatchAsset b;
        b.id = a.at("id").get<std::string>();
        const auto source = confined(root, a.at("file").get<std::string>());
        need(source.extension() == ".rgba", "batch supports raw .rgba sources only");
        b.image = readRgba(source, a.at("width").get<unsigned>(), a.at("height").get<unsigned>());
        decoded += b.image.rgba.size();
        need(decoded <= 64 * 1024 * 1024, "decoded job budget");
        if (a.contains("texture"))
            b.texture = parseTextureOptions(a.at("texture").dump());
        if (a.contains("maps"))
            b.maps = parseMapOptions(a.at("maps").dump());
        if (a.contains("atlas"))
            b.atlasJson = read(confined(root, a.at("atlas").get<std::string>()), 256 * 1024);
        if (a.contains("provenance")) {
            const auto &p = a.at("provenance");
            for (const auto &[k, v] : p.items()) {
                (void)v;
                need(std::set<std::string>{"source", "author", "license", "game", "history", "authored",
                                           "redistributionAllowed"}
                         .contains(k),
                     "provenance field");
            }
            b.provenance = {p.value("source", std::string{}),       p.value("author", std::string{}),
                            p.value("license", std::string{}),      p.value("game", std::string{}),
                            p.value("history", std::string{}),      p.value("authored", false),
                            p.value("redistributionAllowed", false)};
        }
        for (const auto &[key, dst] : std::array<std::pair<const char *, std::optional<RgbaImage> *>, 5>{
                 {{"heightMap", &b.height},
                  {"roughnessMap", &b.roughness},
                  {"metallicMap", &b.metallic},
                  {"aoMap", &b.ao},
                  {"emissiveMap", &b.emissive}}})
            if (a.contains(key)) {
                *dst = readRgba(confined(root, a.at(key).get<std::string>()), b.image.width, b.image.height);
                decoded += dst->value().rgba.size();
                need(decoded <= 64 * 1024 * 1024, "decoded map budget");
            }
        out.push_back(std::move(b));
    }
    return out;
}
} // namespace mrr::art
