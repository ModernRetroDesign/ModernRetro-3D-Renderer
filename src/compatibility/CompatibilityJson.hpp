// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/Compatibility.hpp>
#include "../analysis/AnalysisJson.hpp"
#include <algorithm>
#include <cmath>
#include <set>
#include <chrono>
#include <cctype>

namespace mrr::compatibility::detail {
using namespace analysis::detail;
inline bool identifier(std::string_view v) {
    return !v.empty() && v.size() <= 128 && v != "." && v != ".." &&
           std::ranges::all_of(v, [](unsigned char c) { return std::isalnum(c) || c == '-' || c == '_' || c == '.'; });
}
inline bool digest(std::string_view v) {
    return v.size() == 64 &&
           std::ranges::all_of(v, [](unsigned char c) { return std::isxdigit(c) && !std::isupper(c); });
}
inline void count(const Json &j, unsigned n) {
    demand(j.is_array() && j.size() <= n, "Compatibility array budget exceeded");
}
inline std::vector<std::string> strings(const Json &j, unsigned n = 64, unsigned length = 512) {
    count(j, n);
    std::vector<std::string> out;
    for (const auto &s : j) {
        demand(s.is_string() && s.get_ref<const std::string &>().size() <= length, "Invalid bounded string");
        out.push_back(s.get<std::string>());
    }
    return out;
}
inline double finite(const Json &j, double lo = -1e12, double hi = 1e12) {
    const auto v = j.get<double>();
    demand(std::isfinite(v) && v >= lo && v <= hi, "Invalid finite compatibility number");
    return v;
}
template <class E> E enumeration(const Json &j, unsigned maximum) {
    const auto v = unsignedValue(j);
    demand(v <= maximum, "Invalid compatibility enumeration");
    return E(v);
}
template <class T> Json optional(const std::optional<T> &value) {
    return value ? Json(*value) : Json();
}
inline Json vectorOptional(const std::optional<Vec3> &value) {
    return value ? vectorJson(*value) : Json();
}
inline Json cameraJson(const CameraState &c) {
    return Json{{"eye", vectorJson(c.eye)}, {"target", vectorJson(c.target)},
                {"up", vectorJson(c.up)},   {"projection", unsigned(c.projection)},
                {"fov", c.verticalFov},     {"height", c.orthoHeight},
                {"near", c.nearPlane},      {"far", c.farPlane}};
}
inline CameraState camera(const Json &j) {
    fields(j, {"eye", "target", "up", "projection", "fov", "height", "near", "far"});
    CameraState c;
    c.eye = vector(j.at("eye"));
    c.target = vector(j.at("target"));
    c.up = vector(j.at("up"));
    c.projection = enumeration<Projection>(j.at("projection"), 1);
    c.verticalFov = float(finite(j.at("fov"), .01, 3.13));
    c.orthoHeight = float(finite(j.at("height"), .001, 1e6));
    c.nearPlane = float(finite(j.at("near"), .00001, 1e6));
    c.farPlane = float(finite(j.at("far"), c.nearPlane + 1e-5, 1e9));
    demand(dot(c.up, c.up) > .000001F && dot(c.eye - c.target, c.eye - c.target) > .000001F,
           "Degenerate compatibility camera");
    return c;
}
inline Json boundsJson(const Bounds &b) {
    return Json::array({vectorJson(b.min), vectorJson(b.max)});
}
inline Bounds bounds(const Json &j) {
    demand(j.is_array() && j.size() == 2, "Invalid bounds");
    Bounds b{vector(j[0]), vector(j[1])};
    demand(b.min.x <= b.max.x && b.min.y <= b.max.y && b.min.z <= b.max.z, "Reversed bounds");
    return b;
}
inline Json backendJson(const BackendIdentity &b) {
    return Json{{"id", b.id}, {"version", b.version}, {"commit", b.commit}, {"binaryDigest", b.binaryDigest}};
}
inline BackendIdentity backend(const Json &j) {
    fields(j, {"id", "version", "commit", "binaryDigest"});
    return {text(j, "id", 64), text(j, "version", 128), text(j, "commit", 128), text(j, "binaryDigest", 128)};
}
inline Json stageJson(const Stage &s) {
    return Json{{"status", unsigned(s.status)},
                {"scenarios", s.scenarios},
                {"evidence", s.evidence},
                {"limitations", s.limitations}};
}
inline Stage stage(const Json &j) {
    fields(j, {"status", "scenarios", "evidence", "limitations"});
    Stage s;
    s.status = enumeration<Status>(j.at("status"), 6);
    s.scenarios = strings(j.at("scenarios"), 256, 128);
    s.evidence = strings(j.at("evidence"), 256, 1024);
    s.limitations = strings(j.at("limitations"), 128, 1024);
    demand((s.status != Status::verified && s.status != Status::regression) ||
               (!s.scenarios.empty() && !s.evidence.empty()),
           "Verified/regressed stage requires scoped scenario evidence");
    return s;
}
inline Json metricJson(const Metric &m) {
    return Json{{"name", m.name},
                {"unit", m.unit},
                {"reference", m.reference},
                {"unavailable", m.unavailable},
                {"value", optional(m.value)}};
}
inline Metric metric(const Json &j) {
    fields(j, {"name", "unit", "reference", "unavailable", "value"});
    Metric m{text(j, "name", 128), text(j, "unit", 32), text(j, "reference", 1024), text(j, "unavailable", 1024), {}};
    if (!j.at("value").is_null())
        m.value = finite(j.at("value"));
    demand(m.value || !m.unavailable.empty(), "Missing metric must explain unavailability");
    return m;
}
inline Json issueJson(const Issue &i) {
    return Json{{"code", i.code},
                {"subsystem", i.subsystem},
                {"summary", i.summary},
                {"source", i.source},
                {"rule", i.rule},
                {"asset", i.asset},
                {"expected", i.expected},
                {"observed", i.observed},
                {"severity", unsigned(i.severity)},
                {"frame", i.frame},
                {"evidence", i.evidence},
                {"alternatives", i.alternatives},
                {"hypothesis", i.hypothesis}};
}
inline Issue issue(const Json &j) {
    fields(j, {"code", "subsystem", "summary", "source", "rule", "asset", "expected", "observed", "severity", "frame",
               "evidence", "alternatives", "hypothesis"});
    Issue i;
    i.code = text(j, "code", 128);
    i.subsystem = text(j, "subsystem", 64);
    i.summary = text(j, "summary", 1024);
    i.source = text(j, "source", 512);
    i.rule = text(j, "rule", 128);
    i.asset = text(j, "asset", 128);
    i.expected = text(j, "expected", 1024);
    i.observed = text(j, "observed", 1024);
    i.severity = enumeration<Severity>(j.at("severity"), 3);
    i.frame = unsignedValue(j.at("frame"));
    i.evidence = strings(j.at("evidence"), 64, 1024);
    i.alternatives = strings(j.at("alternatives"));
    i.hypothesis = j.at("hypothesis").get<bool>();
    return i;
}
Json presentedJson(const PresentedObject &);
PresentedObject presented(const Json &);
inline std::string stamp() {
    const auto now = std::chrono::system_clock::now();
    return std::to_string(std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count());
}
} // namespace mrr::compatibility::detail
