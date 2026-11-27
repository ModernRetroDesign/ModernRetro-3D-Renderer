// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/PipelineCache.hpp>
#include "../project/ProjectIo.hpp"
#include <algorithm>
#include <cstring>
#include <set>

namespace mrr::render_cache {
namespace {
using Json = project::Json;
constexpr auto marker = ".mrr-vulkan-cache.json";
constexpr std::string_view magic = "MRRVKC1\n";
constexpr std::uint64_t metadataLimit = 16384;
void check(bool condition, std::string_view reason) {
    if (!condition) throw std::runtime_error(std::string(reason));
}
std::string hash(std::span<const std::uint8_t> data) {
    return project::sha256({reinterpret_cast<const char *>(data.data()), data.size()});
}
Json identity(const Identity &i) {
    check(!i.applicationBuild.empty() && i.applicationBuild.size() <= 256 &&
              !i.rendererBuild.empty() && i.rendererBuild.size() <= 256 &&
              project::digest(i.shaders) && project::digest(i.layout), "Invalid cache identity");
    return {{"applicationBuild", i.applicationBuild}, {"rendererBuild", i.rendererBuild},
            {"shaders", i.shaders}, {"layout", i.layout}, {"vendor", i.vendor},
            {"device", i.device}, {"driver", i.driver}, {"api", i.api}, {"uuid", i.uuid}};
}
std::uint32_t little(std::span<const std::uint8_t> bytes, std::size_t offset) {
    check(offset <= bytes.size() && bytes.size() - offset >= 4, "Truncated cache header");
    std::uint32_t n{};
    for (unsigned j = 0; j < 4; ++j) n |= std::uint32_t(bytes[offset+j]) << (8*j);
    return n;
}
void nativeHeader(const Identity &i, std::span<const std::uint8_t> bytes) {
    check(bytes.size() >= 32 && bytes.size() <= Store::payloadLimit, "Vulkan cache payload budget");
    check(little(bytes,0) == 32 && little(bytes,4) == 1, "Unsupported Vulkan cache header");
    check(little(bytes,8) == i.vendor && little(bytes,12) == i.device &&
              std::equal(i.uuid.begin(), i.uuid.end(), bytes.begin()+16),
          "Vulkan cache device or UUID mismatch");
}
Json parse(std::string_view bytes) {
    unsigned nodes{};
    std::array<std::set<std::string>,10> names;
    return Json::parse(bytes, [&](int depth, Json::parse_event_t event, Json &value) {
        check(depth <= 8 && ++nodes <= 256, "Cache metadata structure budget");
        if (event == Json::parse_event_t::object_start) names[std::size_t(depth)+1].clear();
        if (event == Json::parse_event_t::key)
            check(names[std::size_t(depth)].insert(value.get<std::string>()).second,"Duplicate cache metadata key");
        return true;
    });
}
void owned(const std::filesystem::path &root) {
    project::safeRoot(root);
    const auto j = parse(project::readFile(project::confined(root, marker), 1024));
    check(j.size() == 2 && j.at("format") == "mrr-private-renderer-cache-directory" &&
              j.at("version").is_number_unsigned() && j.at("version") == 1,
          "Directory is not an application-owned renderer cache");
}
void prepare(const std::filesystem::path &root) {
    auto existing = root;
    for (unsigned n = 0; !std::filesystem::exists(existing); ++n) {
        check(n < 64 && existing.parent_path() != existing, "Invalid cache directory ancestry");
        existing = existing.parent_path();
    }
    project::safeRoot(existing);
    std::filesystem::create_directories(root);
    project::safeRoot(root);
    if (!std::filesystem::exists(project::confined(root, marker))) {
        check(std::filesystem::directory_iterator(root) == std::filesystem::directory_iterator{},
              "Cache directory contains unknown data; use a dedicated directory");
        project::atomicJson(root, marker, {{"format", "mrr-private-renderer-cache-directory"}, {"version", 1}});
    }
    owned(root);
}
Json index(const std::filesystem::path &file) {
    auto j = parse(project::readFile(file, metadataLimit));
    check(j.size() == 4 && j.at("format") == "mrr-private-pipeline-cache-index" &&
              j.at("version").is_number_unsigned() && j.at("version") == 1 &&
              j.at("current").is_string() && j.at("previous").is_string(), "Invalid cache index");
    for (auto name : {"current", "previous"}) {
        const auto value = j.at(name).get<std::string>();
        check(project::digest(value) || (name == std::string_view("previous") && value.empty()),
              "Invalid cache content reference");
    }
    return j;
}
std::string envelope(const Identity &i, std::span<const std::uint8_t> bytes) {
    nativeHeader(i, bytes);
    Json j{{"format", "mrr-private-vulkan-pipeline-cache"}, {"version", 1},
           {"identity", identity(i)}, {"payloadBytes", bytes.size()}, {"payloadSha256", hash(bytes)}};
    const auto metadata = j.dump();
    check(metadata.size() <= metadataLimit, "Cache metadata byte budget");
    std::string result(magic);
    for (unsigned n = 0; n < 4; ++n) result.push_back(char((metadata.size() >> (8*n)) & 255));
    result += metadata;
    result.append(reinterpret_cast<const char *>(bytes.data()), bytes.size());
    return result;
}
std::vector<std::uint8_t> decode(const Identity &i, std::string_view file, std::string_view digest) {
    check(file.size() >= 12 && file.substr(0,8) == magic, "Invalid cache signature");
    const auto all = std::span(reinterpret_cast<const std::uint8_t *>(file.data()), file.size());
    const auto count = little(all,8);
    check(count > 0 && count <= metadataLimit && count <= file.size()-12, "Invalid cache metadata size");
    const auto j = parse(file.substr(12,count));
    check(j.size() == 5 && j.at("format") == "mrr-private-vulkan-pipeline-cache" &&
              j.at("version").is_number_unsigned() && j.at("version") == 1,
          "Unsupported cache envelope");
    check(j.at("identity").dump() == identity(i).dump(), "Incompatible build, shader, layout or driver identity");
    const auto bytes = all.subspan(12+count);
    check(j.at("payloadBytes").is_number_unsigned() && j.at("payloadBytes") == bytes.size() &&
              j.at("payloadSha256").is_string() && j.at("payloadSha256").get<std::string>() == digest &&
              hash(bytes) == digest, "Cache payload integrity mismatch");
    nativeHeader(i, bytes);
    return {bytes.begin(), bytes.end()};
}
bool cacheName(std::string_view n) {
    if (n.size() == 75 && n.substr(64) == ".index.json") return project::digest(n.substr(0,64));
    if (n.starts_with("rejected-") && n.ends_with(".mrrvkcache") && n.size() > 22) {
        const auto token=n.substr(9,n.size()-20);
        const auto separator=token.find('-');
        return separator!=std::string_view::npos && separator>0 && separator+1<token.size() &&
               std::ranges::all_of(token.substr(0,separator),[](char c){return c>='0'&&c<='9';}) &&
               std::ranges::all_of(token.substr(separator+1),[](char c){return c>='0'&&c<='9';});
    }
    return n.size() >= 140 && n[64] == '-' && project::digest(n.substr(0,64)) &&
           project::digest(n.substr(65,64)) && n.ends_with(".mrrvkcache");
}
} // namespace
Store::Store(std::filesystem::path p) : directory_(std::filesystem::absolute(std::move(p)).lexically_normal()) {
    check(directory_ != directory_.root_path(), "A drive/filesystem root is not a cache directory");
}
std::string Store::key(const Identity &i) { return project::sha256(identity(i).dump()); }
Loaded Store::load(const Identity &i) const {
    Loaded result;
    try {
        const auto prefix = key(i);
        if (!std::filesystem::exists(directory_)) { result.reason = "No application cache directory"; return result; }
        owned(directory_);
        const auto path = project::confined(directory_, prefix+".index.json");
        if (!std::filesystem::exists(path)) { result.reason = "No matching cache identity"; return result; }
        const auto pointers = index(path);
        for (const auto name : {"current", "previous"}) {
            const auto digest = pointers.at(name).get<std::string>();
            if (digest.empty()) continue;
            try {
                const auto data = project::readFile(project::confined(directory_, prefix+"-"+digest+".mrrvkcache"), payloadLimit+metadataLimit+12);
                result.data = decode(i,data,digest);
                result.status = "compatible"; result.previous = name == std::string_view("previous");
                result.reason = result.previous ? "Recovered prior compatible cache" : "Compatible cache data validated";
                return result;
            } catch (const std::exception &e) { result.reason = e.what(); }
        }
        result.status = "rejected";
    } catch (const std::exception &e) { result.status = "unavailable"; result.reason = e.what(); }
    return result;
}
Written Store::save(const Identity &i, std::span<const std::uint8_t> data) const {
    try {
        const auto bytes = envelope(i,data), prefix = key(i), digest = hash(data);
        prepare(directory_);
        project::Lease writer(project::confined(directory_,".mrr-cache.lock"));
        const auto previous = load(i);
        if (previous.status == "compatible" && !previous.previous && hash(previous.data) == digest)
            return {true,0,"Compatible cache is unchanged"};
        std::uint64_t total{}; unsigned files{};
        for (const auto &entry : std::filesystem::directory_iterator(directory_)) {
            check(++files <= 128 && !entry.is_symlink(), "Cache directory entry budget or linked entry");
            if (entry.is_regular_file()) {
                const auto size = entry.file_size();
                check(size <= directoryLimit-total, "Cache directory byte budget"); total += size;
            }
        }
        check(bytes.size()*2+metadataLimit <= directoryLimit-total, "Cache directory full; clear the application cache");
        const auto name = prefix+"-"+digest+".mrrvkcache";
        auto destination = project::confined(directory_,name);
        bool exists = std::filesystem::exists(destination);
        if (exists && project::readFile(destination,payloadLimit+metadataLimit+12) != bytes) {
            const auto quarantine = project::confined(directory_,"rejected-"+project::token()+".mrrvkcache");
            std::filesystem::rename(destination,quarantine); exists = false;
        }
        if (!exists) {
            const auto stage = project::confined(directory_,".mrr-cache-"+project::token()+".tmp");
            project::writeNew(stage,bytes); project::publishNewFile(stage,destination);
        }
        const auto prior = previous.data.empty() ? std::string{} : hash(previous.data);
        project::atomicJson(directory_,prefix+".index.json",
                            {{"format","mrr-private-pipeline-cache-index"},{"version",1},
                             {"current",digest},{"previous",prior == digest ? std::string{} : prior}});
        return {true, exists ? 0 : bytes.size(), "Renderer cache safely published"};
    } catch (const std::exception &e) { return {false,0,e.what()}; }
}
Written Store::clear() const {
    try {
        if (!std::filesystem::exists(directory_)) return {true,0,"No application cache to clear"};
        owned(directory_); project::Lease writer(project::confined(directory_,".mrr-cache.lock"));
        unsigned scanned{}; std::uint64_t removed{};
        for (const auto &entry : std::filesystem::directory_iterator(directory_)) {
            check(++scanned <= 256,"Cache clear entry budget; unknown data preserved");
            const auto name = entry.path().filename().generic_string();
            if (cacheName(name)) {
                const auto file = project::confined(directory_,name);
                if (std::filesystem::is_regular_file(file)) { removed += std::filesystem::file_size(file); std::filesystem::remove(file); }
            }
        }
        return {true,removed,"Application renderer cache cleared; unknown files preserved"};
    } catch (const std::exception &e) { return {false,0,e.what()}; }
}
} // namespace mrr::render_cache
