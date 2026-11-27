// SPDX-License-Identifier: MIT
#include "SceneCaptureJson.hpp"
#include <ModernRetro3dRenderer/PrimitiveGeometry.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <ctime>
#include <iomanip>
#include <set>
#include <sstream>

namespace mrr::scene_capture {
namespace detail {
void check(bool ok, std::string_view text) {
    if (!ok)
        throw std::runtime_error("Scene capture: " + std::string(text));
}
void limits(const Limits &l) {
    check(l.totalBytes && l.totalBytes <= 512ULL * 1024 * 1024 && l.resourceBytes &&
              l.resourceBytes <= 128ULL * 1024 * 1024 && l.resourceBytes <= l.totalBytes,
          "configured byte bounds");
    check(l.manifestBytes && l.manifestBytes <= 32 * 1024 * 1024 && l.resources && l.resources <= 1024 &&
              l.objects && l.objects <= 32768,
          "configured metadata bounds");
    check(l.textureDimension && l.textureDimension <= 8192 && l.vertices && l.vertices <= 8192 && l.indices &&
              l.indices <= 24576 && l.joints && l.joints <= 128,
          "configured renderer bounds");
}
void validateTree(const J &j, std::size_t &nodes, unsigned depth) {
    check(++nodes <= 500000 && depth <= 40, "metadata node/depth budget");
    check(!j.is_binary() && !j.is_discarded(), "opaque metadata is not presentation data");
    if (j.is_number_float())
        check(std::isfinite(j.get<double>()), "nonfinite metadata");
    if (j.is_string())
        check(j.get_ref<const std::string &>().size() <= 65536, "metadata string budget");
    if (j.is_object())
        for (const auto &[key, value] : j.items()) {
            check(key.size() <= 512, "metadata key budget");
            validateTree(value, nodes, depth + 1);
        }
    else if (j.is_array())
        for (const auto &value : j)
            validateTree(value, nodes, depth + 1);
}
void remap(RenderScene &s, const std::function<TextureId(TextureId)> &texture,
           const std::function<MeshId(MeshId)> &mesh) {
    auto t = [&](TextureId &id) {
        if (id)
            id = texture(id);
    };
    for (auto &m : s.meshes) {
        if (m.mesh)
            m.mesh = mesh(m.mesh);
        t(m.material.texture);
        t(m.material.normalTexture);
        t(m.material.ormTexture);
        t(m.material.emissiveTexture);
    }
    for (auto *list : {&s.sprites, &s.backgrounds})
        for (auto &v : *list)
            t(v.texture);
    t(s.environment);
    if (s.sourceView)
        t(s.sourceView->texture);
    if (s.originalFrame)
        t(s.originalFrame->texture);
    if (s.cinematic)
        t(s.cinematic->texture);
    if (s.ui && s.ui->resources) {
        auto ui = std::make_shared<UIPresentation>(*s.ui);
        auto resources = std::make_shared<UIResources>(*ui->resources);
        for (auto &[id, value] : resources->textures) {
            static_cast<void>(id);
            t(value.texture);
        }
        for (auto &value : resources->fonts)
            t(value.texture);
        ui->resources = std::move(resources);
        s.ui = std::move(ui);
    }
}
} // namespace detail
using namespace detail;
namespace {
bool digest(std::string_view s) {
    return s.size() == 64 &&
           std::ranges::all_of(s, [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); });
}
void finite(Vec3 v) {
    check(std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z) && std::abs(v.x) <= 1e8F &&
              std::abs(v.y) <= 1e8F && std::abs(v.z) <= 1e8F,
          "nonfinite or unbounded vector");
}
void camera(const CameraState &c) {
    finite(c.eye);
    finite(c.target);
    finite(c.up);
    check(unsigned(c.projection) <= 1, "camera projection");
    check(std::isfinite(c.nearPlane) && std::isfinite(c.farPlane) && c.nearPlane > 0 &&
              c.farPlane > c.nearPlane && c.farPlane <= 1e9,
          "camera clipping");
    check(std::isfinite(c.verticalFov) && c.verticalFov > .001F && c.verticalFov < 3.14F &&
              std::isfinite(c.orthoHeight) && c.orthoHeight > 0,
          "camera lens");
}
std::string timestamp() {
    auto now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    std::tm tm{};
#ifdef _WIN32
    gmtime_s(&tm, &now);
#else
    gmtime_r(&now, &tm);
#endif
    std::ostringstream out;
    out << std::put_time(&tm, "%Y-%m-%dT%H:%M:%SZ");
    return out.str();
}
Bounds bounds(const MeshData &m) {
    check(!m.vertices.empty(), "mesh has no vertices");
    Bounds b{m.vertices.front().position, m.vertices.front().position};
    for (const auto &v : m.vertices) {
        b.min = {std::min(b.min.x, v.position.x), std::min(b.min.y, v.position.y),
                 std::min(b.min.z, v.position.z)};
        b.max = {std::max(b.max.x, v.position.x), std::max(b.max.y, v.position.y),
                 std::max(b.max.z, v.position.z)};
    }
    return b;
}
void validateAtlas(const std::shared_ptr<const SpriteAtlas> &a, const Limits &l) {
    if (!a)
        return;
    check(a->texture.empty(), "capture contains a filesystem texture path");
    check(a->width && a->height && a->width <= l.textureDimension && a->height <= l.textureDimension &&
              a->frames.size() <= 65536 && a->actors.size() <= 1024,
          "atlas bounds");
    for (const auto &r : a->frames)
        check(r.width && r.height && r.x <= a->width && r.width <= a->width - r.x && r.y <= a->height &&
                  r.height <= a->height - r.y,
              "atlas rectangle");
    if (a->font) {
        check(a->font->glyphs.size() <= 32768 && a->font->kerning.size() <= 65536 &&
                  std::isfinite(a->font->lineHeight) && a->font->lineHeight > 0,
              "font bounds");
        for (const auto &[id, g] : a->font->glyphs) {
            static_cast<void>(id);
            check(g.frame < a->frames.size() && std::isfinite(g.advance), "font glyph");
        }
    }
}
} // namespace
void validate(const Packet &p, const Limits &l) {
    limits(l);
    const auto &o = p.origin;
    check(digest(o.id) && digest(o.gameSha256) && !o.system.empty() && !o.backend.empty() &&
              !o.backendVersion.empty() && !o.backendRevision.empty(),
          "source identity incomplete");
    check(!o.worldComplete, "single-view capture cannot assert complete game-world recovery");
    check(o.videoBoundary <= 3 && o.interpolationAlpha >= 0 && o.interpolationAlpha <= 1 &&
              std::isfinite(o.presentationSeconds),
          "observation boundary");
    check(o.id.size() == 64 && o.timestamp.size() <= 64 && o.provenance.size() <= 4096 &&
              o.profileRevisions.is_array() && o.profileRevisions.size() <= 128 &&
              o.observationEvidence.is_object(),
          "origin metadata");
    const auto &s = p.scene;
    check(s.meshes.size() + s.sprites.size() + s.backgrounds.size() <= l.objects && p.objects.is_array() &&
              p.objects.size() == s.meshes.size() + s.sprites.size() + s.backgrounds.size(),
          "object count");
    std::set<std::string> objectIds;
    std::size_t row{};
    const auto inventory = [&](const auto &list, std::string_view kind) {
        for (std::size_t i = 0; i < list.size(); ++i) {
            const auto &object = p.objects.at(row++);
            check(object.at("kind").get<std::string>() == kind && object.at("source") == J(list[i].source),
                  "inventory source association");
            const auto id = object.at("id").get<std::string>();
            check(!id.empty() && id.size() <= 128 && objectIds.insert(id).second,
                  "inventory instance identity");
            if (object.contains("instanceIndex"))
                check(object.at("instanceIndex") == i, "inventory instance index");
        }
    };
    inventory(s.meshes, "mesh");
    inventory(s.sprites, "sprite");
    inventory(s.backgrounds, "background");
    check(p.textures.size() + p.meshes.size() <= l.resources && p.missing.size() <= l.resources,
          "resource count");
    camera(s.camera);
    if (o.observedCamera)
        camera(*o.observedCamera);
    finite(s.clearColor);
    check(s.pixels.width && s.pixels.height && s.pixels.width <= 8192 && s.pixels.height <= 8192,
          "logical display bounds");
    validateGraphics(s.graphics);
    validateEnvironment(s.atmosphere);
    check(s.lights.size() <= 128, "light count");
    for (const auto &light : s.lights)
        validateLight(light);
    std::uint64_t total{};
    auto bytes = [&](std::uint64_t n) {
        check(n <= l.resourceBytes && n <= l.totalBytes - total, "resource byte budget");
        total += n;
    };
    for (const auto &[id, t] : p.textures) {
        check(id && t, "missing texture value");
        const auto &i = t->image;
        check(i.width && i.height && i.width <= l.textureDimension && i.height <= l.textureDimension,
              "texture dimensions");
        const auto size = std::uint64_t(i.width) * i.height * 4;
        check(size == i.rgba.size(), "texture payload size");
        bytes(size);
    }
    for (const auto &[id, m] : p.meshes) {
        check(id && m && m->vertices.size() >= 3 && m->vertices.size() <= l.vertices && !m->indices.empty() &&
                  m->indices.size() <= l.indices && m->indices.size() % 3 == 0,
              "mesh topology budget");
        for (const auto &v : m->vertices) {
            finite(v.position);
            finite(v.normal);
            finite(v.color);
            check(std::isfinite(v.uv[0]) && std::isfinite(v.uv[1]), "mesh UV");
            float sum{};
            for (unsigned k = 0; k < 4; ++k) {
                check(v.joints[k] < l.joints && std::isfinite(v.weights[k]) && v.weights[k] >= 0,
                      "mesh skin influence");
                sum += v.weights[k];
            }
            check(sum == 0 || std::abs(sum - 1) < .002F, "mesh skin normalization");
        }
        for (auto i : m->indices)
            check(i < m->vertices.size(), "mesh index");
        bytes(std::uint64_t(m->vertices.size()) * 76 + std::uint64_t(m->indices.size()) * 2);
    }
    auto texture = [&](TextureId id) {
        check(p.textures.contains(id) || std::ranges::any_of(p.missing,
                                                             [&](const auto &m) {
                                                                 return m.kind == "texture" &&
                                                                        m.id == std::to_string(id);
                                                             }),
              "unresolved texture reference");
        return id;
    };
    auto mesh = [&](MeshId id) {
        check(p.meshes.contains(id) || std::ranges::any_of(p.missing,
                                                           [&](const auto &m) {
                                                               return m.kind == "mesh" &&
                                                                      m.id == std::to_string(id);
                                                           }),
              "unresolved mesh reference");
        return id;
    };
    auto copy = s;
    remap(copy, texture, mesh);
    for (const auto &m : s.meshes) {
        check(unsigned(m.primitive) <= 1, "builtin primitive");
        finite(m.transform.position);
        finite(m.transform.rotation);
        finite(m.transform.scale);
        validateMaterial(m.material);
        if (m.skin) {
            check(!m.skin->empty() && m.skin->size() <= l.joints, "pose joint budget");
            if (m.mesh && p.meshes.contains(m.mesh))
                for (const auto &vertex : p.meshes.at(m.mesh)->vertices)
                    for (unsigned k = 0; k < 4; ++k)
                        if (vertex.weights[k] > 0)
                            check(vertex.joints[k] < m.skin->size(),
                                  "pose influence references an unavailable joint");
            for (const auto &matrix : *m.skin)
                for (auto f : matrix)
                    check(std::isfinite(f) && std::abs(f) <= 1e8F, "pose matrix");
        }
        if (m.local)
            for (auto f : *m.local)
                check(std::isfinite(f) && std::abs(f) <= 1e8F, "local transform");
    }
    for (const auto *list : {&s.sprites, &s.backgrounds})
        for (const auto &v : *list) {
            finite(v.position);
            check(std::abs(v.size.x) <= 1e6F && std::abs(v.size.y) <= 1e6F && v.style.alphaCutoff >= 0 &&
                      v.style.alphaCutoff <= 1 && v.style.emission >= 0 && v.style.emission <= 50 &&
                      v.style.shadowOpacity >= 0 && v.style.shadowOpacity <= 1,
                  "sprite dimensions/style budget");
            for (auto value : v.tint)
                check(value >= 0 && value <= 8, "sprite tint");
            check(v.tint[3] <= 1, "sprite alpha");
            check(unsigned(v.billboard) <= 2 && unsigned(v.space) <= 1 && unsigned(v.style.filter) <= 1 &&
                      unsigned(v.style.blend) <= 1 && unsigned(v.style.lighting) <= 3 &&
                      unsigned(v.style.shadow) <= 3 && unsigned(v.style.proxyShape) <= 1,
                  "sprite enum");
            check(v.clip.size() <= 512 && v.artAsset.size() <= 512 && v.directionCount &&
                      v.directionCount <= 256 && v.direction < v.directionCount,
                  "sprite identity/direction");
            validateEnvironment(v.environment);
        }
    if (s.sourceView)
        check(s.sourceView->width && s.sourceView->height && unsigned(s.sourceView->mode) <= 1,
              "source viewport");
    if (s.cinematic) {
        check(s.cinematic->width && s.cinematic->height && unsigned(s.cinematic->fit) <= 3 &&
                  std::isfinite(s.cinematic->sampleAspect) && s.cinematic->sampleAspect > 0,
              "static cinematic surface");
        if (s.cinematic->artGrade)
            validateColorGrade(*s.cinematic->artGrade);
    }
    if (s.ui) {
        check(o.observationEvidence.contains("uiSourceFrame") &&
                  o.observationEvidence.at("uiSourceFrame") == s.ui->sourceFrame,
              "UI update stage was not recorded");
        if (s.ui->state)
            check(s.ui->state->elements.size() <= 2048, "UI element budget");
        if (s.ui->resources) {
            check(s.ui->resources->textures.size() <= 256 && s.ui->resources->fonts.size() <= 64,
                  "UI resource budget");
            for (const auto &[id, t] : s.ui->resources->textures) {
                static_cast<void>(id);
                validateAtlas(t.atlas, l);
            }
            for (const auto &f : s.ui->resources->fonts)
                validateAtlas(f.atlas, l);
        }
    }
    std::size_t nodes{};
    validateTree(J(o), nodes);
    validateDisplay(s.display);
    validateTree(sceneJson(s), nodes);
    validateTree(p.objects, nodes);
}
Snapshot replaceTexture(Snapshot p, TextureId local, Texture value, std::string identity) {
    check(p && p->textures.contains(local) && !identity.empty() && identity.size() <= 1024,
          "replacement texture identity");
    auto replacement = std::make_shared<const Texture>(std::move(value));
    auto scene = p->scene;
    const auto newId = p->textures.rbegin()->first + 1;
    check(newId != 0, "texture identity budget");
    const auto native = scene.originalFrame, source = scene.sourceView;
    remap(scene, [&](auto id) { return id == local ? newId : id; }, [](auto id) { return id; });
    // Original/native panels are immutable source evidence even when a material
    // happens to share the same original GPU handle.
    scene.originalFrame = native;
    scene.sourceView = source;
    auto origin = p->origin;
    origin.observationEvidence["offlineReplacement"] = {{"kind", "texture"}, {"identity", identity}};
    return take(scene, std::move(origin),
                {[&](auto id) { return id == newId ? replacement : p->textures.at(id); },
                 [&](auto id) { return p->meshes.at(id); }});
}
Snapshot replaceMesh(Snapshot p, std::size_t instance, MeshData mesh, Material material,
                     std::string identity) {
    check(p && instance < p->scene.meshes.size() && !identity.empty() && identity.size() <= 1024,
          "replacement mesh identity");
    auto replacement = std::make_shared<const MeshData>(std::move(mesh));
    auto scene = p->scene;
    MeshId local = p->meshes.empty() ? 1 : p->meshes.rbegin()->first + 1;
    check(local != 0, "mesh identity budget");
    auto &target = scene.meshes[instance];
    target.mesh = local;
    target.material = material;
    target.skin.reset();
    target.local.reset();
    target.artAsset = identity;
    auto origin = p->origin;
    origin.observationEvidence["offlineReplacement"] = {{"kind", "mesh"}, {"identity", identity}};
    return take(scene, std::move(origin),
                {[&](auto id) { return p->textures.at(id); },
                 [&](auto id) { return id == local ? replacement : p->meshes.at(id); }});
}
CameraState frameObject(Snapshot packet, std::size_t row, CameraState view, float aspect) {
    check(packet && row < packet->objects.size() && std::isfinite(aspect) && aspect > 0, "frame selection");
    const auto &object = packet->objects.at(row);
    const auto kind = object.at("kind").get<std::string>();
    std::size_t index{};
    for (std::size_t i = 0; i < row; ++i)
        if (packet->objects[i].at("kind") == object.at("kind"))
            ++index;
    std::vector<Vec3> points;
    const auto transform = [](const Matrix &m, Vec3 p) {
        return Vec3{m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12],
                    m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13],
                    m[2] * p.x + m[6] * p.y + m[10] * p.z + m[14]};
    };
    if (kind == "mesh") {
        const auto &instance = packet->scene.meshes.at(index);
        const auto geometry = instance.mesh
                                  ? packet->meshes.at(instance.mesh)
                                  : std::make_shared<const MeshData>(primitiveGeometry(instance.primitive));
        auto model = modelFromTransform(instance.transform);
        if (instance.local)
            model = multiply(model, *instance.local);
        for (const auto &v : geometry->vertices) {
            Vec3 position = v.position, posed{};
            float weight{};
            if (instance.skin)
                for (unsigned k = 0; k < 4; ++k)
                    if (v.weights[k] > 0) {
                        posed = posed + transform(instance.skin->at(v.joints[k]), position) * v.weights[k];
                        weight += v.weights[k];
                    }
            if (weight > 0)
                position = posed;
            points.push_back(transform(model, position));
        }
    } else {
        const auto &sprite = (kind == "sprite" ? packet->scene.sprites : packet->scene.backgrounds).at(index);
        check(sprite.space == SpriteSpace::world,
              "screen-space sprites use pixel/atlas inspection, not a world camera");
        const auto plane = spritePlane(sprite, view, packet->scene.pixels.snapScreenSprites);
        points = {plane.origin, plane.origin + plane.right, plane.origin + plane.down,
                  plane.origin + plane.right + plane.down};
    }
    check(!points.empty(), "captured geometry unavailable");
    auto low = points.front(), high = low;
    for (auto p : points) {
        low = {std::min(low.x, p.x), std::min(low.y, p.y), std::min(low.z, p.z)};
        high = {std::max(high.x, p.x), std::max(high.y, p.y), std::max(high.z, p.z)};
    }
    const auto center = (low + high) * .5F;
    const auto delta = high - low;
    const auto radius = std::max(.1F, std::sqrt(dot(delta, delta)) * .5F);
    const auto direction = normalized(view.eye - view.target, {0, 0, 1});
    const auto halfAngle = std::atan(std::tan(view.verticalFov * .5F) * std::min(aspect, 1.F));
    const auto distance =
        view.projection == Projection::perspective ? radius / std::sin(halfAngle) * 1.15F : radius * 4;
    view.target = center;
    view.eye = center + direction * distance;
    view.orthoHeight = 2.3F * radius / std::min(aspect, 1.F);
    view.nearPlane = std::max(.001F, distance - radius * 2);
    view.farPlane = std::max(view.farPlane, distance + radius * 3);
    camera(view);
    return view;
}
Json presentation(Snapshot p) {
    if (!p)
        throw std::runtime_error("Missing capture");
    return sceneJson(p->scene);
}
RenderScene Loaded::resolve(Snapshot p) const {
    check(p && p->origin.id == packet_->origin.id &&
              ((p->textures == packet_->textures && p->meshes == packet_->meshes) ||
               (!p->resourceDigest.empty() && p->resourceDigest == packet_->resourceDigest)),
          "draft changes immutable resources");
    auto s = p->scene;
    remap(s, [&](auto id) { return texture(id); }, [&](auto id) { return mesh(id); });
    return s;
}
Snapshot derive(Snapshot base, const Json &document, const Limits &l) {
    if (!base)
        throw std::runtime_error("Missing capture");
    std::size_t nodes{};
    validateTree(document, nodes);
    auto p = std::make_shared<Packet>();
    p->origin = base->origin;
    p->textures = base->textures;
    p->meshes = base->meshes;
    p->missing = base->missing;
    p->objects = base->objects;
    p->resourceDigest = base->resourceDigest;
    p->fileDigest = base->fileDigest;
    p->scene = scene(document, *p);
    check(p->scene.meshes.size() == base->scene.meshes.size() &&
              p->scene.sprites.size() == base->scene.sprites.size() &&
              p->scene.backgrounds.size() == base->scene.backgrounds.size(),
          "captured-scene edits cannot manufacture observed instances");
    check(p->scene.originalFrame.has_value() == base->scene.originalFrame.has_value(),
          "native source evidence changed");
    if (p->scene.originalFrame) {
        const auto &a = *p->scene.originalFrame;
        const auto &b = *base->scene.originalFrame;
        check(a.texture == b.texture && a.width == b.width && a.height == b.height,
              "native source evidence changed");
    }
    const auto matching = [](const auto &self, const Json &canonical, const Json &input) -> bool {
        if (canonical.is_number_float())
            return input.is_number() && std::isfinite(input.get<double>()) &&
                   static_cast<float>(input.get<double>()) == canonical.get<float>();
        if (canonical.is_object()) {
            if (!input.is_object() || input.size() != canonical.size())
                return false;
            for (const auto &[key, value] : canonical.items())
                if (!input.contains(key) || !self(self, value, input.at(key)))
                    return false;
            return true;
        }
        if (canonical.is_array()) {
            if (!input.is_array() || input.size() != canonical.size())
                return false;
            for (std::size_t i = 0; i < canonical.size(); ++i)
                if (!self(self, canonical[i], input[i]))
                    return false;
            return true;
        }
        return canonical == input;
    };
    check(matching(matching, sceneJson(p->scene), document), "unknown or noncanonical presentation draft");
    validate(*p, l);
    return p;
}
Snapshot take(const RenderScene &input, Origin origin, const Reader &reader, const Limits &l) {
    limits(l);
    auto p = std::make_shared<Packet>();
    if (origin.timestamp.empty())
        origin.timestamp = timestamp();
    if (origin.id.empty()) {
        static std::atomic_uint64_t sequence{};
        origin.id =
            project::sha256(origin.timestamp + std::to_string(++sequence) +
                            std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    }
    if (input.ui)
        origin.observationEvidence["uiSourceFrame"] = input.ui->sourceFrame;
    origin.observationEvidence["captureBoundary"] =
        "renderer-owned presentation assembled before serialization; per-component source stages retained";
    origin.observationEvidence["dynamicMediaPlaybackCaptured"] = false;
    origin.observationEvidence["captureAdvancedNativeFrame"] = false;
    p->origin = std::move(origin);
    auto source = input;
    art::applyPresentation(source);
    std::set<MeshId> used;
    for (const auto &instance : source.meshes)
        if (instance.mesh)
            used.insert(instance.mesh);
    std::map<Primitive, MeshId> primitiveIds;
    std::map<MeshId, std::shared_ptr<const MeshData>> builtin;
    MeshId free = 1;
    for (auto &instance : source.meshes)
        if (!instance.mesh) {
            auto found = primitiveIds.find(instance.primitive);
            if (found == primitiveIds.end()) {
                while (used.contains(free))
                    ++free;
                const auto id = free++;
                used.insert(id);
                primitiveIds[instance.primitive] = id;
                builtin[id] = std::make_shared<const MeshData>(primitiveGeometry(instance.primitive));
                instance.mesh = id;
            } else
                instance.mesh = found->second;
        }
    if (!builtin.empty())
        p->origin.observationEvidence["rendererPrimitiveGeometry"] =
            "exact existing renderer asset definitions embedded; not newly recovered native game-world "
            "geometry";
    std::size_t nodes{};
    const auto encoded = sceneJson(source);
    validateTree(encoded, nodes);
    p->scene = scene(encoded, *p);
    std::map<TextureId, TextureId> textures;
    std::map<MeshId, MeshId> meshes;
    auto texture = [&](TextureId id) {
        auto [it, inserted] = textures.emplace(id, TextureId(textures.size() + 1));
        if (inserted) {
            auto data = reader.texture ? reader.texture(id) : nullptr;
            if (data)
                p->textures[it->second] = std::move(data);
            else
                p->missing.push_back(
                    {"texture", std::to_string(it->second), "Renderer CPU texture snapshot unavailable"});
        }
        return it->second;
    };
    auto mesh = [&](MeshId id) {
        auto [it, inserted] = meshes.emplace(id, MeshId(meshes.size() + 1));
        if (inserted) {
            auto data = builtin.contains(id) ? builtin.at(id) : (reader.mesh ? reader.mesh(id) : nullptr);
            if (data)
                p->meshes[it->second] = std::move(data);
            else
                p->missing.push_back(
                    {"mesh", std::to_string(it->second), "Renderer CPU geometry snapshot unavailable"});
        }
        return it->second;
    };
    remap(p->scene, texture, mesh);
    unsigned index{};
    for (const auto &m : p->scene.meshes) {
        J row = {{"id", "mesh/" + std::to_string(index++)},
                 {"instanceIndex", index - 1},
                 {"kind", "mesh"},
                 {"source", m.source},
                 {"classification", "unknown"},
                 {"confidence", "unreviewed"},
                 {"asset", m.artAsset},
                 {"mesh", m.mesh},
                 {"texture", m.material.texture},
                 {"transform", m.transform},
                 {"frame", p->origin.observationFrame},
                 {"provenance", p->origin.provenance}};
        if (m.mesh && p->meshes.contains(m.mesh))
            row["localBounds"] = bounds(*p->meshes.at(m.mesh));
        p->objects.push_back(std::move(row));
    }
    for (const auto *list : {&p->scene.sprites, &p->scene.backgrounds}) {
        index = 0;
        for (const auto &v : *list)
            p->objects.push_back(
                {{"id", std::string(list == &p->scene.backgrounds ? "background/" : "sprite/") +
                            std::to_string(index++)},
                 {"instanceIndex", index - 1},
                 {"kind", list == &p->scene.backgrounds ? "background" : "sprite"},
                 {"source", v.source},
                 {"classification", "unknown"},
                 {"confidence", "unreviewed"},
                 {"asset", v.artAsset},
                 {"texture", v.texture},
                 {"position", v.position},
                 {"visualSize", v.size},
                 {"logicalSize", v.logicalSize},
                 {"layer", v.layer},
                 {"frame", p->origin.observationFrame},
                 {"provenance", p->origin.provenance}});
    }
    validate(*p, l);
    return p;
}
Loaded::Loaded(IRenderer &r, Snapshot packet, const Limits &l) : renderer_(r), packet_(std::move(packet)) {
    check(bool(packet_), "no packet");
    validate(*packet_, l);
    check(packet_->completeResources(), "incomplete capture dependencies; previous scene retained");
    try {
        for (const auto &[id, t] : packet_->textures)
            textures_[id] = t->linearData ? r.uploadDataTexture(t->image) : r.uploadSpriteTexture(t->image);
        for (const auto &[id, m] : packet_->meshes)
            meshes_[id] = r.uploadMesh(*m);
        scene_ = packet_->scene;
        remap(scene_, [&](auto id) { return texture(id); }, [&](auto id) { return mesh(id); });
    } catch (...) {
        release();
        throw;
    }
}
Loaded::~Loaded() { release(); }
TextureId Loaded::texture(TextureId id) const {
    if (!id)
        return 0;
    const auto it = textures_.find(id);
    check(it != textures_.end(), "captured texture reference");
    return it->second;
}
MeshId Loaded::mesh(MeshId id) const {
    if (!id)
        return 0;
    const auto it = meshes_.find(id);
    check(it != meshes_.end(), "captured mesh reference");
    return it->second;
}
void Loaded::release() noexcept {
    for (const auto &[id, value] : meshes_) {
        static_cast<void>(id);
        try {
            renderer_.releaseMesh(value);
        } catch (...) {
        }
    }
    for (const auto &[id, value] : textures_) {
        static_cast<void>(id);
        try {
            renderer_.releaseSpriteTexture(value);
        } catch (...) {
        }
    }
    meshes_.clear();
    textures_.clear();
}
Writer::~Writer() {
    cancel();
    if (job_.valid())
        job_.wait();
}
bool Writer::busy() const {
    return job_.valid() && job_.wait_for(std::chrono::seconds(0)) != std::future_status::ready;
}
void Writer::start(std::filesystem::path path, Snapshot packet, Limits l) {
    check(!job_.valid(), "capture writer already has a pending result");
    cancelled_ = std::make_shared<std::atomic_bool>(false);
    auto stop = cancelled_;
    job_ = std::async(std::launch::async, [path = std::move(path), packet = std::move(packet), l, stop] {
        try {
            project::Operation op;
            op.cancelled = [stop] { return stop->load(); };
            write(path, packet, l, op);
            return std::string{};
        } catch (const std::exception &e) {
            return std::string(e.what());
        }
    });
}
void Writer::cancel() {
    if (cancelled_)
        cancelled_->store(true);
}
std::optional<std::string> Writer::poll() {
    if (!job_.valid() || busy())
        return {};
    return job_.get();
}
} // namespace mrr::scene_capture
