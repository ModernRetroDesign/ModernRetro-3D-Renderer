#pragma once
#include <ModernRetro3dRenderer/GameAnalysis.hpp>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <set>
#include <stdexcept>

namespace mrr::analysis::detail {
using Json = nlohmann::json;
inline void demand(bool condition, std::string_view error) {
    if (!condition)
        throw std::runtime_error(std::string(error));
}
inline Json parseJson(std::string_view text, std::size_t maximum = 512 * 1024, unsigned maximumNodes = 250000) {
    demand(text.size() <= maximum, "JSON file budget exceeded");
    demand(maximumNodes && maximumNodes <= 2000000, "JSON node budget exceeds limit");
    std::array<std::set<std::string>, 33> keys;
    unsigned nodes{};
    return Json::parse(text, [&](int depth, Json::parse_event_t event, Json &value) {
        demand(depth < 32 && ++nodes <= maximumNodes, "JSON depth/node budget exceeded");
        if (event == Json::parse_event_t::object_start)
            keys[depth + 1].clear();
        if (event == Json::parse_event_t::key)
            demand(keys[depth].insert(value.get<std::string>()).second, "Duplicate JSON key");
        return true;
    });
}
inline void fields(const Json &value, std::initializer_list<const char *> allowed) {
    demand(value.is_object(), "Expected JSON object");
    for (const auto &[key, unused] : value.items()) {
        static_cast<void>(unused);
        demand(std::ranges::any_of(allowed, [&](auto x) { return key == x; }), "Unknown JSON field: " + key);
    }
}
inline std::string text(const Json &json, const char *key, std::size_t maximum = 256) {
    const auto value = json.at(key).get<std::string>();
    demand(value.size() <= maximum, "String exceeds limit");
    return value;
}
inline std::uint64_t unsignedValue(const Json &j) {
    demand(j.is_number_integer() && (!j.is_number_integer() || j.is_number_unsigned() || j.get<std::int64_t>() >= 0),
           "Expected nonnegative integer");
    return j.get<std::uint64_t>();
}
inline unsigned u32(const Json &j) {
    const auto value = unsignedValue(j);
    demand(value <= UINT32_MAX, "Integer exceeds 32-bit field");
    return unsigned(value);
}
inline std::int64_t signedValue(const Json &j) {
    demand(j.is_number_integer() && (!j.is_number_unsigned() || j.get<std::uint64_t>() <= std::uint64_t(INT64_MAX)),
           "Signed integer overflow");
    return j.get<std::int64_t>();
}
inline Json contextJson(const Context &c) {
    return Json{{"backend", c.backend},
                {"console", c.console},
                {"romHash", c.romHash},
                {"revision", c.revision},
                {"configuration", c.configuration}};
}
inline Context context(const Json &j) {
    fields(j, {"backend", "console", "romHash", "revision", "configuration"});
    return {text(j, "backend"), text(j, "console"), text(j, "romHash"), text(j, "revision"),
            text(j, "configuration", 1024)};
}
inline Json encodingJson(const Encoding &e) {
    return Json{{"kind", unsigned(e.kind)},
                {"width", e.width},
                {"fractionalBits", e.fractionalBits},
                {"shift", e.shift},
                {"order", e.order == ByteOrder::little ? "little" : "big"},
                {"signed", e.signedStorage},
                {"mask", e.mask},
                {"scale", e.scale},
                {"bias", e.bias}};
}
inline Encoding encoding(const Json &j) {
    fields(j, {"kind", "width", "fractionalBits", "shift", "order", "signed", "mask", "scale", "bias"});
    Encoding e;
    const auto kind = unsignedValue(j.at("kind"));
    demand(kind <= unsigned(ValueKind::bytes), "Unknown encoding kind");
    e.kind = ValueKind(kind);
    e.width = u32(j.at("width"));
    e.fractionalBits = j.contains("fractionalBits") ? u32(j.at("fractionalBits")) : 0U;
    e.shift = j.contains("shift") ? u32(j.at("shift")) : 0U;
    const auto order = j.value("order", std::string("little"));
    demand(order == "little" || order == "big", "Unknown byte order");
    e.order = order == "little" ? ByteOrder::little : ByteOrder::big;
    e.signedStorage = j.value("signed", false);
    e.mask = j.contains("mask") ? unsignedValue(j.at("mask")) : UINT64_MAX;
    e.scale = j.value("scale", 1.0);
    e.bias = j.value("bias", 0.0);
    validate(e);
    return e;
}
inline Json regionJson(const RegionIdentity &r) {
    return Json{{"id", r.id},
                {"base", r.base},
                {"extent", r.extent},
                {"bankSize", r.bankSize},
                {"bank", r.bank},
                {"view", unsigned(r.view)},
                {"addressSpace", unsigned(r.addressSpace)}};
}
inline RegionIdentity region(const Json &j) {
    fields(j, {"id", "base", "extent", "bankSize", "bank", "view", "addressSpace"});
    RegionIdentity r;
    r.id = text(j, "id");
    r.base = unsignedValue(j.at("base"));
    r.extent = unsignedValue(j.at("extent"));
    r.bankSize = unsignedValue(j.at("bankSize"));
    r.bank = u32(j.at("bank"));
    const auto view = unsignedValue(j.at("view")), space = unsignedValue(j.at("addressSpace"));
    demand(view <= 1 && space <= 2, "Unknown memory namespace");
    r.view = MemoryView(view);
    r.addressSpace = MemoryAddressSpace(space);
    return r;
}
inline Json scalarJson(const Value &v) {
    return Json{{"type", v.index()}, {"value", valueText(v)}};
}
inline Value scalar(const Json &j) {
    fields(j, {"type", "value"});
    const auto type = unsignedValue(j.at("type"));
    const auto value = text(j, "value", 128);
    Encoding e;
    if (type == 0)
        e = {ValueKind::unsignedInteger, 8};
    else if (type == 1)
        e = {ValueKind::signedInteger, 8};
    else if (type == 2)
        e = {ValueKind::floating, 8};
    else if (type == 3)
        e = {ValueKind::bytes, unsigned(value.size() / 2)};
    else
        throw std::runtime_error("Unknown scalar value type");
    return parseValue(value, e);
}
inline Review reviewValue(const Json &j) {
    const auto n = unsignedValue(j);
    demand(n <= unsigned(Review::unsupported), "Unknown review state");
    return Review(n);
}
inline Json inputJson(const InputState &s) {
    return Json{{"left", s.left},
                {"right", s.right},
                {"jumpPressed", s.jumpPressed},
                {"moveX", s.moveX},
                {"moveZ", s.moveZ},
                {"run", s.run},
                {"attackPressed", s.attackPressed},
                {"shootPressed", s.shootPressed},
                {"interactPressed", s.interactPressed},
                {"spawnEnemyPressed", s.spawnEnemyPressed},
                {"up", s.up},
                {"down", s.down},
                {"primary", s.primary},
                {"secondary", s.secondary},
                {"select", s.select},
                {"start", s.start},
                {"tertiary", s.tertiary},
                {"faceX", s.faceX},
                {"faceY", s.faceY},
                {"shoulderL", s.shoulderL},
                {"shoulderR", s.shoulderR},
                {"analogX", s.analogX},
                {"analogY", s.analogY},
                {"triggerZ", s.triggerZ},
                {"cameraUp", s.cameraUp},
                {"cameraDown", s.cameraDown},
                {"cameraLeft", s.cameraLeft},
                {"cameraRight", s.cameraRight},
                {"triggerL2", s.triggerL2},
                {"triggerR2", s.triggerR2}};
}
inline InputState input(const Json &j) {
    InputState s;
    const auto valid = inputJson(s);
    demand(j.is_object(), "Input must be object");
    for (const auto &[key, value] : j.items()) {
        static_cast<void>(value);
        demand(valid.contains(key), "Unknown input field");
    }
#define MRR_BOOL(name) s.name = j.value(#name, false)
    MRR_BOOL(left);
    MRR_BOOL(right);
    MRR_BOOL(jumpPressed);
    MRR_BOOL(run);
    MRR_BOOL(attackPressed);
    MRR_BOOL(shootPressed);
    MRR_BOOL(interactPressed);
    MRR_BOOL(spawnEnemyPressed);
    MRR_BOOL(up);
    MRR_BOOL(down);
    MRR_BOOL(primary);
    MRR_BOOL(secondary);
    MRR_BOOL(select);
    MRR_BOOL(start);
    MRR_BOOL(tertiary);
    MRR_BOOL(faceX);
    MRR_BOOL(faceY);
    MRR_BOOL(shoulderL);
    MRR_BOOL(shoulderR);
    MRR_BOOL(triggerZ);
    MRR_BOOL(cameraUp);
    MRR_BOOL(cameraDown);
    MRR_BOOL(cameraLeft);
    MRR_BOOL(cameraRight);
    MRR_BOOL(triggerL2);
    MRR_BOOL(triggerR2);
#undef MRR_BOOL
    s.moveX = j.value("moveX", 0.F);
    s.moveZ = j.value("moveZ", 0.F);
    s.analogX = j.value("analogX", 0.F);
    s.analogY = j.value("analogY", 0.F);
    for (auto v : {s.moveX, s.moveZ, s.analogX, s.analogY})
        demand(std::isfinite(v) && std::abs(v) <= 1, "Input axis out of range");
    return s;
}
inline Json vectorJson(Vec3 v) {
    return Json::array({v.x, v.y, v.z});
}
inline Vec3 vector(const Json &j) {
    demand(j.is_array() && j.size() == 3, "Expected XYZ vector");
    Vec3 v{j[0].get<float>(), j[1].get<float>(), j[2].get<float>()};
    for (auto x : {v.x, v.y, v.z})
        demand(std::isfinite(x) && std::abs(x) <= 1e8, "Invalid vector");
    return v;
}
} // namespace mrr::analysis::detail
