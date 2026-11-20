// SPDX-License-Identifier: MIT
#pragma once
#include "../analysis/AnalysisJson.hpp"
#include <ModernRetro3dRenderer/Reconstruction.hpp>

namespace mrr::reconstruction::detail {
using Json = analysis::detail::Json;
using analysis::detail::demand;
using analysis::detail::fields;
using analysis::detail::parseJson;
using analysis::detail::text;
using analysis::detail::u32;
using analysis::detail::unsignedValue;
inline Json vectorJson(Vec3 v) {
    demand(std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z), "Nonfinite vector");
    return Json::array({v.x, v.y, v.z});
}
inline Vec3 vector(const Json &j) {
    demand(j.is_array() && j.size() == 3, "Expected three vector components");
    Vec3 v{j[0].get<float>(), j[1].get<float>(), j[2].get<float>()};
    static_cast<void>(vectorJson(v));
    return v;
}
inline Json materialJson(const Material &m) {
    validateMaterial(m);
    demand(!m.texture && !m.normalTexture && !m.ormTexture && !m.emissiveTexture,
           "Registry material cannot persist renderer texture handles");
    return Json{
        {"color", vectorJson(m.color)}, {"roughness", m.roughness}, {"metallic", m.metallic}, {"opacity", m.opacity}};
}
inline Material material(const Json &j) {
    fields(j, {"color", "roughness", "metallic", "opacity"});
    Material m{vector(j.at("color"))};
    m.roughness = j.value("roughness", .8F);
    m.metallic = j.value("metallic", 0.F);
    m.opacity = j.value("opacity", 1.F);
    if (m.opacity < 1)
        m.alpha = Material::Alpha::blend;
    validateMaterial(m);
    return m;
}
inline std::vector<std::string> strings(const Json &j, unsigned maximum = 64, unsigned length = 512) {
    demand(j.is_array() && j.size() <= maximum, "String-list limit exceeded");
    std::vector<std::string> out;
    for (const auto &s : j) {
        demand(s.is_string() && s.get_ref<const std::string &>().size() <= length, "Invalid bounded string");
        out.push_back(s.get<std::string>());
    }
    return out;
}
inline Status status(const Json &j) {
    const auto n = unsignedValue(j);
    demand(n <= unsigned(Status::rejected), "Invalid reconstruction review status");
    return Status(n);
}
inline Json signatureJson(const Signature &s) {
    return Json{{"exact", s.exact},
                {"secondary", s.secondary},
                {"perceptual", s.perceptual},
                {"paletteIndependent", s.paletteIndependent},
                {"topology", s.topology},
                {"bytes", s.bytes},
                {"dimensions", vectorJson(s.dimensions)},
                {"witness", s.witness}};
}
inline Signature signature(const Json &j) {
    fields(j, {"exact", "secondary", "perceptual", "paletteIndependent", "topology", "bytes", "dimensions", "witness"});
    Signature s;
    s.exact = unsignedValue(j.at("exact"));
    s.secondary = unsignedValue(j.at("secondary"));
    s.perceptual = unsignedValue(j.at("perceptual"));
    s.paletteIndependent = unsignedValue(j.at("paletteIndependent"));
    s.topology = unsignedValue(j.at("topology"));
    s.bytes = unsignedValue(j.at("bytes"));
    s.dimensions = vector(j.at("dimensions"));
    demand(j.at("witness").is_array() && j.at("witness").size() <= 64, "Signature witness limit");
    for (const auto &v : j.at("witness")) {
        const auto n = unsignedValue(v);
        demand(n <= 255, "Invalid signature witness");
        s.witness.push_back(std::uint8_t(n));
    }
    return s;
}
inline Json evidenceJson(const Evidence &e) {
    return Json{{"context", analysis::detail::contextJson(e.context)},
                {"first", e.first},
                {"last", e.last},
                {"graphics", e.graphics},
                {"memory", e.memory},
                {"reasons", e.reasons},
                {"contradictions", e.contradictions},
                {"dependencies", e.dependencies},
                {"method", e.method},
                {"rule", e.rule},
                {"author", e.author},
                {"notes", e.notes},
                {"score", e.score},
                {"status", unsigned(e.status)}};
}
inline Evidence evidence(const Json &j) {
    fields(j, {"context", "first", "last", "graphics", "memory", "reasons", "contradictions", "dependencies", "method",
               "rule", "author", "notes", "score", "status"});
    Evidence e;
    e.context = analysis::detail::context(j.at("context"));
    e.first = unsignedValue(j.at("first"));
    e.last = unsignedValue(j.at("last"));
    demand(e.first <= e.last, "Reconstruction frame range reversed");
    e.graphics = strings(j.at("graphics"), 512);
    e.memory = strings(j.at("memory"));
    e.reasons = strings(j.at("reasons"));
    e.contradictions = strings(j.at("contradictions"));
    e.dependencies = strings(j.at("dependencies"));
    e.method = text(j, "method", 256);
    e.rule = text(j, "rule", 128);
    e.author = text(j, "author", 128);
    e.notes = text(j, "notes", 1024);
    e.score = j.at("score").get<double>();
    demand(std::isfinite(e.score) && e.score >= 0 && e.score <= 1, "Invalid relative support score");
    e.status = status(j.at("status"));
    return e;
}
inline bool identifier(std::string_view name) {
    return !name.empty() && name.size() <= 128 &&
           std::ranges::all_of(name,
                               [](unsigned char c) { return std::isalnum(c) || c == '_' || c == '-' || c == '.'; }) &&
           name != "." && name != "..";
}
} // namespace mrr::reconstruction::detail
