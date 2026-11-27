// SPDX-License-Identifier: MIT
#include "../project/ProjectIo.hpp"
#include "SceneCaptureJson.hpp"
#include <bit>
#include <cstring>
#include <fstream>
#include <limits>
#include <set>

namespace mrr::scene_capture {
using namespace detail;
namespace {
constexpr std::string_view magic = "MRRSCN1\n";
std::string hash(std::string_view s) { return project::sha256(s); }
std::uint64_t number(const J &j, std::uint64_t maximum) {
    check(j.is_number_unsigned() || (j.is_number_integer() && j.get<std::int64_t>() >= 0),
          "unsigned integer required");
    auto n = j.get<std::uint64_t>();
    check(n <= maximum, "integer exceeds budget");
    return n;
}
void append(std::string &bytes, std::uint64_t value, unsigned count) {
    for (unsigned i = 0; i < count; ++i)
        bytes.push_back(char(value >> (8 * i)));
}
std::uint64_t integer(std::string_view bytes, std::size_t &at, unsigned count) {
    check(at <= bytes.size() && count <= bytes.size() - at, "truncated binary resource");
    std::uint64_t result{};
    for (unsigned i = 0; i < count; ++i)
        result |= std::uint64_t(static_cast<unsigned char>(bytes[at++])) << (i * 8);
    return result;
}
void scalar(std::string &out, float f) { append(out, std::bit_cast<std::uint32_t>(f), 4); }
float scalar(std::string_view bytes, std::size_t &at) {
    return std::bit_cast<float>(std::uint32_t(integer(bytes, at, 4)));
}
std::string meshBytes(const MeshData &m) {
    std::string out;
    out.reserve(m.vertices.size() * 76 + m.indices.size() * 2);
    for (const auto &v : m.vertices) {
        for (float x : {v.position.x, v.position.y, v.position.z, v.normal.x, v.normal.y, v.normal.z, v.uv[0],
                        v.uv[1], v.color.x, v.color.y, v.color.z})
            scalar(out, x);
        for (auto x : v.joints)
            append(out, x, 4);
        for (auto x : v.weights)
            scalar(out, x);
    }
    for (auto x : m.indices)
        append(out, x, 2);
    return out;
}
std::shared_ptr<const MeshData> meshData(std::string_view bytes, std::size_t vertices, std::size_t indices) {
    check(vertices * 76 + indices * 2 == bytes.size(), "mesh payload dimensions");
    auto m = std::make_shared<MeshData>();
    m->vertices.resize(vertices);
    m->indices.resize(indices);
    std::size_t at{};
    for (auto &v : m->vertices) {
        v.position = {scalar(bytes, at), scalar(bytes, at), scalar(bytes, at)};
        v.normal = {scalar(bytes, at), scalar(bytes, at), scalar(bytes, at)};
        v.uv = {scalar(bytes, at), scalar(bytes, at)};
        v.color = {scalar(bytes, at), scalar(bytes, at), scalar(bytes, at)};
        for (auto &x : v.joints)
            x = std::uint32_t(integer(bytes, at, 4));
        for (auto &x : v.weights)
            x = scalar(bytes, at);
    }
    for (auto &x : m->indices)
        x = std::uint16_t(integer(bytes, at, 2));
    return m;
}
std::filesystem::path checkedPath(const std::filesystem::path &input) {
    const auto p = std::filesystem::absolute(input);
    project::safeRoot(p.parent_path());
    const auto name = p.filename().generic_string();
    project::safeRelative(name);
    return project::confined(p.parent_path(), name);
}
void fields(const J &j, const std::set<std::string> &allowed) {
    check(j.is_object(), "manifest object required");
    for (const auto &[key, value] : j.items()) {
        static_cast<void>(value);
        check(allowed.contains(key), "unknown capture manifest field");
    }
}
void writePacket(const std::filesystem::path &input, Snapshot p, const Limits &l,
                 const project::Operation &op, const std::optional<project::Rights> &review) {
    check(bool(p), "no snapshot");
    validate(*p, l);
    op.check("capture-validation");
    const auto output = checkedPath(input);
    check(!std::filesystem::exists(output), "immutable destination already exists");
    J resources = J::array();
    std::vector<std::string> payloads;
    std::uint64_t offset{};
    auto add = [&](J record, std::string payload) {
        op.check("resource-hashing", unsigned(resources.size()),
                 unsigned(p->textures.size() + p->meshes.size()));
        check(payload.size() <= l.resourceBytes && payload.size() <= l.totalBytes - offset,
              "resource payload budget");
        record["offset"] = offset;
        record["bytes"] = payload.size();
        record["sha256"] = hash(payload);
        offset += payload.size();
        resources.push_back(std::move(record));
        payloads.push_back(std::move(payload));
    };
    for (const auto &[id, t] : p->textures)
        add({{"kind", "rgba8"},
             {"id", id},
             {"width", t->image.width},
             {"height", t->image.height},
             {"mipmaps", t->image.mipmaps},
             {"linearData", t->linearData}},
            std::string(reinterpret_cast<const char *>(t->image.rgba.data()), t->image.rgba.size()));
    for (const auto &[id, m] : p->meshes)
        add({{"kind", "mesh-le-v1"},
             {"id", id},
             {"vertices", m->vertices.size()},
             {"indices", m->indices.size()}},
            meshBytes(*m));
    J manifest = {{"format", format},
                  {"version", schema},
                  {"rendererFeature", p->scene.display==DisplaySettings{}&&std::ranges::all_of(p->scene.meshes,[](const auto &m){return m.visible;}) ? rendererVersion : std::string_view("mrr-static-presentation-2")},
                  {"origin", p->origin},
                  {"scene", sceneJson(p->scene)},
                  {"objects", p->objects},
                  {"resources", resources},
                  {"resourceDigest", hash(resources.dump())},
                  {"missing", p->missing},
                  {"privacy", review ? "rights-reviewed-export" : "private-local"},
                  {"rightsReview", review ? J(*review) : J()},
                  {"completeness",
                   {{"staticPresentationResources", p->completeResources()},
                    {"sourceGeometry", p->origin.sourceGeometryComplete},
                    {"completeGameWorld", false},
                    {"dynamicMediaPlayback", false},
                    {"nativeMachineState", false}}},
                  {"extensions", J::object()}};
    std::size_t nodes{};
    validateTree(manifest, nodes);
    manifest["manifestDigest"] = hash(manifest.dump());
    const auto text = manifest.dump();
    check(text.size() <= l.manifestBytes && text.size() + 16 <= l.totalBytes &&
              offset <= l.totalBytes - text.size() - 16,
          "complete capture byte budget");
    std::string file(magic);
    append(file, text.size(), 8);
    file += text;
    file.reserve(file.size() + size_t(offset));
    for (const auto &payload : payloads) {
        op.check("capture-serialization");
        file += payload;
    }
    op.check("before-private-stage");
    const auto stage =
        project::confined(output.parent_path(), "capture-pending-" + project::token() + ".mrrscene", true);
    // Existing M25 exclusive creation, durable write and atomic no-replace
    // publication. Failed/cancelled staging is retained, never substituted.
    project::writeNew(stage, file);
    op.check("before-capture-publication");
    project::publishNewFile(stage, output);
}
} // namespace
void write(const std::filesystem::path &output, Snapshot p, const Limits &l, const project::Operation &op) {
    writePacket(output, std::move(p), l, op, {});
}
void exportReviewed(const std::filesystem::path &output, Snapshot p, const project::Rights &rights,
                    const Limits &l, const project::Operation &op) {
    check(rights.reviewed && rights.redistribute && !rights.creator.empty() && !rights.license.empty() &&
              !rights.source.empty() && !rights.attribution.empty(),
          "distinct explicit rights review required; ownership is not established by a hash/declaration");
    check(rights.creator.size() <= 1024 && rights.license.size() <= 1024 && rights.source.size() <= 4096 &&
              rights.attribution.size() <= 4096 && rights.derivatives.size() <= 64,
          "rights review bounds");
    writePacket(output, std::move(p), l, op, rights);
}
Snapshot read(const std::filesystem::path &input, const Limits &l, const project::Operation &op) {
    limits(l);
    const auto path = checkedPath(input);
    check(std::filesystem::is_regular_file(path), "capture file missing");
    const auto size = std::filesystem::file_size(path);
    check(size >= 16 && size <= l.totalBytes, "capture file size budget");
    const auto identity = project::fileIdentity(path);
    std::ifstream in(path, std::ios::binary);
    check(bool(in), "capture cannot be opened");
    std::string header(16, '\0');
    in.read(header.data(), 16);
    check(bool(in) && std::string_view(header).substr(0, 8) == magic,
          "not a scene capture; native states/media are not accepted");
    std::size_t at = 8;
    const auto length = integer(header, at, 8);
    check(length && length <= l.manifestBytes && length <= size - 16, "capture manifest size");
    std::string text(size_t(length), '\0');
    in.read(text.data(), std::streamsize(length));
    check(bool(in), "truncated manifest");
    unsigned depthMax{};
    std::size_t parseNodes{};
    auto j = J::parse(text, [&](int depth, J::parse_event_t, J &) {
        check(depth >= 0 && depth <= 40 && ++parseNodes <= 1000000, "untrusted manifest complexity budget");
        depthMax = std::max(depthMax, unsigned(depth));
        return true;
    });
    static_cast<void>(depthMax);
    fields(j, {"format", "version", "rendererFeature", "origin", "scene", "objects", "resources",
               "resourceDigest", "missing", "privacy", "rightsReview", "completeness", "extensions",
               "manifestDigest"});
    check(j.at("format").get<std::string>() == format && number(j.at("version"), 100000) == schema,
          "unsupported capture schema; explicit migration required");
    check(j.at("rendererFeature").get<std::string>() == rendererVersion ||
          j.at("rendererFeature").get<std::string>() == "mrr-static-presentation-2",
          "incompatible renderer feature contract");
    const auto expected = j.at("manifestDigest").get<std::string>();
    j.erase("manifestDigest");
    check(hash(j.dump()) == expected, "manifest integrity mismatch");
    check(j.at("extensions").is_object() && j.at("extensions").dump().size() <= 65536,
          "optional extension budget");
    check(j.at("resources").is_array() && j.at("resources").size() <= l.resources, "resource manifest count");
    check(hash(j.at("resources").dump()) == j.at("resourceDigest").get<std::string>(),
          "resource manifest integrity mismatch");
    check(j.at("completeness").at("nativeMachineState") == false &&
              j.at("completeness").at("completeGameWorld") == false &&
              j.at("completeness").at("dynamicMediaPlayback") == false,
          "unsupported hardware/world/media claims");
    std::size_t nodes{};
    validateTree(j, nodes);
    for (const char *key :
         {"observationFrame", "previousObservationFrame", "timelineGeneration", "videoFrame"})
        static_cast<void>(number(j.at("origin").at(key), std::numeric_limits<std::uint64_t>::max()));
    auto p = std::make_shared<Packet>();
    p->origin = j.at("origin").get<Origin>();
    p->scene = scene(j.at("scene"), *p);
    if(j.at("rendererFeature").get<std::string>()==rendererVersion)
        check(p->scene.display==DisplaySettings{}&&std::ranges::all_of(p->scene.meshes,[](const auto &m){return m.visible;}),
              "presentation feature requires renderer contract 2");
    check(J(p->origin) == j.at("origin") && sceneJson(p->scene) == j.at("scene"),
          "unknown/noncanonical source or scene fields");
    p->objects = j.at("objects");
    p->missing = j.at("missing").get<std::vector<DependencyIssue>>();
    p->resourceDigest = j.at("resourceDigest");
    check(j.at("privacy") == "private-local" || j.at("privacy") == "rights-reviewed-export",
          "unknown privacy classification");
    if (j.at("privacy") == "rights-reviewed-export") {
        const auto rights = j.at("rightsReview").get<project::Rights>();
        check(rights.reviewed && rights.redistribute && !rights.creator.empty() && !rights.license.empty() &&
                  !rights.source.empty() && !rights.attribution.empty(),
              "missing explicit export review");
        p->distributable = true;
    } else
        check(j.at("rightsReview").is_null(), "private capture has an unexpected export claim");
    std::uint64_t cursor{};
    for (const auto &r : j.at("resources")) {
        op.check("capture-resource-validation");
        const auto kind = r.at("kind").get<std::string>();
        check(kind == "rgba8" || kind == "mesh-le-v1", "unsupported/executable resource kind");
        const auto id = number(r.at("id"), l.resources);
        check(id, "zero resource ID");
        const auto offset = number(r.at("offset"), l.totalBytes),
                   bytes = number(r.at("bytes"), l.resourceBytes);
        check(offset == cursor && bytes <= size - 16 - length - cursor,
              "invalid/overlapping resource offset");
        cursor += bytes;
        unsigned width{}, height{};
        std::size_t vertices{}, indices{};
        if (kind == "rgba8") {
            fields(r,
                   {"kind", "id", "width", "height", "mipmaps", "linearData", "offset", "bytes", "sha256"});
            width = unsigned(number(r.at("width"), l.textureDimension));
            height = unsigned(number(r.at("height"), l.textureDimension));
            check(width && height && std::uint64_t(width) * height * 4 == bytes &&
                      !p->textures.contains(TextureId(id)),
                  "texture size/identity");
            check(r.at("mipmaps").is_boolean() && r.at("linearData").is_boolean(), "texture flags");
        } else {
            fields(r, {"kind", "id", "vertices", "indices", "offset", "bytes", "sha256"});
            vertices = size_t(number(r.at("vertices"), l.vertices));
            indices = size_t(number(r.at("indices"), l.indices));
            check(vertices >= 3 && indices && indices % 3 == 0 && vertices * 76 + indices * 2 == bytes &&
                      !p->meshes.contains(MeshId(id)),
                  "mesh size/identity");
        }
        std::string data(size_t(bytes), '\0');
        in.read(data.data(), std::streamsize(bytes));
        check(bool(in) && hash(data) == r.at("sha256").get<std::string>(), "missing/corrupt resource hash");
        if (kind == "rgba8") {
            auto t = std::make_shared<Texture>();
            t->image = {width, height, std::vector<std::uint8_t>(data.begin(), data.end()),
                        r.at("mipmaps").get<bool>()};
            t->linearData = r.at("linearData");
            p->textures[TextureId(id)] = t;
        } else
            p->meshes[MeshId(id)] = meshData(data, vertices, indices);
    }
    check(cursor == size - 16 - length, "trailing/unclaimed payload rejected");
    check(j.at("completeness").at("staticPresentationResources") == p->completeResources() &&
              j.at("completeness").at("sourceGeometry") == p->origin.sourceGeometryComplete,
          "completeness metadata mismatch");
    validate(*p, l);
    op.check("before-capture-activation");
    check(project::fileIdentity(path) == identity, "capture changed during loading");
    p->fileDigest = project::fileSha256(path, l.totalBytes, op);
    check(project::fileIdentity(path) == identity, "capture changed during identity verification");
    return p;
}
} // namespace mrr::scene_capture
