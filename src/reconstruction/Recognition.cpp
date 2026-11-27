// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/Reconstruction.hpp>
#include <algorithm>
#include <bit>
#include <cmath>
#include <limits>
#include <numeric>
#include <set>
#include <stdexcept>

namespace mrr::reconstruction {
namespace {
void require(bool value, std::string_view message) {
    if (!value)
        throw std::runtime_error(std::string(message));
}
bool finite(Vec3 v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}
float distance(Vec3 a, Vec3 b) {
    const auto d = a - b;
    return std::sqrt(dot(d, d));
}
Vec3 center(Bounds b) {
    return (b.min + b.max) * .5F;
}
Bounds united(Bounds a, Bounds b) {
    return {{std::min(a.min.x, b.min.x), std::min(a.min.y, b.min.y), std::min(a.min.z, b.min.z)},
            {std::max(a.max.x, b.max.x), std::max(a.max.y, b.max.y), std::max(a.max.z, b.max.z)}};
}
float gap(Bounds a, Bounds b) {
    return std::hypot(std::max({0.F, a.min.x - b.max.x, b.min.x - a.max.x}),
                      std::max({0.F, a.min.y - b.max.y, b.min.y - a.max.y}));
}
bool overlap(Bounds a, Bounds b) {
    return std::min(a.max.x, b.max.x) - std::max(a.min.x, b.min.x) > .5F &&
           std::min(a.max.y, b.max.y) - std::max(a.min.y, b.min.y) > .5F;
}
std::uint64_t hash(std::span<const std::byte> bytes, std::uint64_t initial = 14695981039346656037ULL) {
    for (auto b : bytes)
        initial = (initial ^ std::to_integer<unsigned>(b)) * 1099511628211ULL;
    return initial;
}
template <class T> std::uint64_t digest(const std::vector<T> &values) {
    return hash(std::as_bytes(std::span(values)));
}
Evidence evidence(const Observation &observation, std::string method) {
    Evidence e;
    e.context = observation.context;
    e.first = e.last = observation.frame;
    e.method = std::move(method);
    return e;
}
struct Sets {
    std::vector<unsigned> parents;
    explicit Sets(unsigned n) : parents(n) {
        std::iota(parents.begin(), parents.end(), 0);
    }
    unsigned root(unsigned x) {
        while (parents[x] != x) {
            parents[x] = parents[parents[x]];
            x = parents[x];
        }
        return x;
    }
    void join(unsigned a, unsigned b) {
        a = root(a);
        b = root(b);
        if (a != b)
            parents[std::max(a, b)] = std::min(a, b);
    }
};
std::array<std::int64_t, 3> quantized(Vec3 v, float factor = 10000) {
    require(finite(v) && std::abs(v.x) < 1e8 && std::abs(v.y) < 1e8 && std::abs(v.z) < 1e8,
            "Invalid bounded geometry coordinate");
    return {std::llround(v.x * factor), std::llround(v.y * factor), std::llround(v.z * factor)};
}
Vec3 transformed(Vec3 v, const Transform &t) {
    v = {v.x * t.scale.x, v.y * t.scale.y, v.z * t.scale.z};
    const auto rx = t.rotation.x, ry = t.rotation.y, rz = t.rotation.z;
    v = {v.x, v.y * std::cos(rx) - v.z * std::sin(rx), v.y * std::sin(rx) + v.z * std::cos(rx)};
    v = {v.x * std::cos(ry) + v.z * std::sin(ry), v.y, -v.x * std::sin(ry) + v.z * std::cos(ry)};
    v = {v.x * std::cos(rz) - v.y * std::sin(rz), v.x * std::sin(rz) + v.y * std::cos(rz), v.z};
    return v + t.position;
}
} // namespace
std::string_view statusName(Status status) {
    constexpr std::array names{"Draft",    "Suggested",   "User accepted", "Validated",
                               "Verified", "Unsupported", "Rejected"};
    return names.at(unsigned(status));
}
bool accepted(Status status) {
    return status == Status::accepted || status == Status::validated || status == Status::verified;
}
Signature imageSignature(const RgbaImage &image, const Budget &budget) {
    require(image.width && image.height && image.width <= 4096 && image.height <= 4096 &&
                std::uint64_t(image.width) * image.height * 4 == image.rgba.size() && image.rgba.size() <= budget.bytes,
            "Image signature exceeds dimensions/budget");
    auto pixels = image.rgba;
    for (std::size_t i = 0; i < pixels.size(); i += 4)
        if (!pixels[i + 3])
            pixels[i] = pixels[i + 1] = pixels[i + 2] = 0;
    Signature s;
    s.bytes = pixels.size();
    s.dimensions = {float(image.width), float(image.height), 0};
    s.exact = hash(std::as_bytes(std::span(pixels)));
    s.secondary = hash(std::as_bytes(std::span(pixels)), 0x84222325cbf29ce4ULL);
    unsigned left = image.width, top = image.height, right{}, bottom{};
    for (unsigned y = 0; y < image.height; ++y)
        for (unsigned x = 0; x < image.width; ++x)
            if (pixels[(std::size_t(y) * image.width + x) * 4 + 3]) {
                left = std::min(left, x);
                top = std::min(top, y);
                right = std::max(right, x + 1);
                bottom = std::max(bottom, y + 1);
            }
    if (left == image.width)
        return s;
    std::array<unsigned, 64> luminance{};
    unsigned total{};
    for (unsigned y = 0; y < 8; ++y)
        for (unsigned x = 0; x < 8; ++x) {
            const auto sx = std::min(right - 1, left + (right - left) * (2 * x + 1) / 16),
                       sy = std::min(bottom - 1, top + (bottom - top) * (2 * y + 1) / 16);
            const auto at = (std::size_t(sy) * image.width + sx) * 4;
            const auto index = y * 8 + x;
            luminance[index] = (pixels[at] * 3 + pixels[at + 1] * 6 + pixels[at + 2]) / 10;
            total += luminance[index];
            if (pixels[at + 3] >= 128)
                s.paletteIndependent |= std::uint64_t{1} << index;
        }
    for (unsigned i = 0; i < 64; ++i) {
        if (luminance[i] * 64 >= total)
            s.perceptual |= std::uint64_t{1} << i;
        s.witness.push_back(std::uint8_t(luminance[i] / 32));
    }
    return s;
}
Signature geometrySignature(const MeshData &mesh, const Budget &budget) {
    require(!mesh.vertices.empty() && mesh.vertices.size() <= 65536 && mesh.indices.size() % 3 == 0 &&
                mesh.indices.size() / 3 <= budget.triangles,
            "Geometry signature exceeds triangle/vertex budget");
    Signature s;
    s.bytes = mesh.vertices.size() * sizeof(MeshVertex) + mesh.indices.size() * 2;
    require(s.bytes <= budget.bytes, "Geometry signature byte budget exceeded");
    Bounds bounds{mesh.vertices[0].position, mesh.vertices[0].position};
    std::vector<std::uint32_t> words;
    words.reserve(mesh.vertices.size() * 11);
    for (const auto &v : mesh.vertices) {
        quantized(v.position);
        require(finite(v.normal) && finite(v.color) && std::isfinite(v.uv[0]) && std::isfinite(v.uv[1]),
                "Nonfinite geometry attribute");
        bounds = united(bounds, {v.position, v.position});
        for (float value : {v.position.x, v.position.y, v.position.z, v.normal.x, v.normal.y, v.normal.z, v.uv[0],
                            v.uv[1], v.color.x, v.color.y, v.color.z})
            words.push_back(std::bit_cast<std::uint32_t>(value == 0 ? 0.F : value));
    }
    s.dimensions = bounds.max - bounds.min;
    const auto normalize = [&](Vec3 p) {
        p = p - bounds.min;
        return quantized({s.dimensions.x ? p.x / s.dimensions.x : 0, s.dimensions.y ? p.y / s.dimensions.y : 0,
                          s.dimensions.z ? p.z / s.dimensions.z : 0});
    };
    std::vector<std::array<std::int64_t, 9>> triangles;
    for (std::size_t i = 0; i < mesh.indices.size(); i += 3) {
        std::array<std::array<std::int64_t, 3>, 3> triangle;
        for (unsigned j = 0; j < 3; ++j) {
            require(mesh.indices[i + j] < mesh.vertices.size(), "Geometry index out of bounds");
            triangle[j] = normalize(mesh.vertices[mesh.indices[i + j]].position);
        }
        std::sort(triangle.begin(), triangle.end());
        std::array<std::int64_t, 9> flat{};
        for (unsigned j = 0; j < 3; ++j)
            std::copy(triangle[j].begin(), triangle[j].end(), flat.begin() + 3 * j);
        triangles.push_back(flat);
    }
    std::sort(triangles.begin(), triangles.end());
    s.topology = digest(triangles);
    s.paletteIndependent = s.topology;
    s.exact = digest(words) ^ hash(std::as_bytes(std::span(mesh.indices)));
    s.secondary = hash(std::as_bytes(std::span(words)), 0x84222325cbf29ce4ULL);
    for (auto triangle : triangles) {
        for (auto v : triangle)
            s.witness.push_back(std::uint8_t((v / 625) & 255));
        if (s.witness.size() >= 63) {
            s.witness.resize(63);
            break;
        }
    }
    return s;
}
const SignatureRecord &SignatureDatabase::insert(SignatureRecord record) {
    require(!record.id.empty() && record.id.size() <= 128 && record.kind.size() <= 32 &&
                record.signature.witness.size() <= 64,
            "Invalid signature record");
    const auto range = index_.equal_range(record.signature.exact);
    bool collision = false;
    for (auto i = range.first; i != range.second; ++i) {
        auto &current = records_[i->second];
        if (current.signature == record.signature && current.kind == record.kind) {
            require(current.occurrences < 1000000000, "Signature occurrence limit");
            ++current.occurrences;
            current.evidence.first = std::min(current.evidence.first, record.evidence.first);
            current.evidence.last = std::max(current.evidence.last, record.evidence.last);
            return current;
        }
        if (current.signature.secondary == record.signature.secondary) {
            current.collision = true;
            collision = true;
        }
    }
    require(records_.size() < budget_.records && records_.size() < 65536, "Signature registry record limit");
    require(std::ranges::none_of(records_, [&](const auto &r) { return r.id == record.id; }),
            "Duplicate signature record ID");
    record.collision = collision;
    const auto index = records_.size();
    records_.push_back(std::move(record));
    index_.emplace(records_.back().signature.exact, index);
    return records_.back();
}
std::vector<const SignatureRecord *> SignatureDatabase::lookup(const Signature &signature, bool exactOnly) const {
    std::vector<const SignatureRecord *> result;
    if (exactOnly) {
        const auto [first, last] = index_.equal_range(signature.exact);
        for (auto i = first; i != last; ++i)
            if (records_[i->second].signature == signature)
                result.push_back(&records_[i->second]);
    } else
        for (const auto &record : records_)
            if ((signature.topology && record.signature.topology == signature.topology) ||
                (signature.paletteIndependent && record.signature.paletteIndependent == signature.paletteIndependent) ||
                (signature.perceptual && record.signature.perceptual &&
                 std::popcount(signature.perceptual ^ record.signature.perceptual) <= 8))
                result.push_back(&record);
    return result;
}
std::size_t observationBytes(const Observation &o) {
    std::size_t size =
        sizeof(o) + o.sprites.size() * sizeof(SpriteSample) + o.verifiedObjects.size() * sizeof(ObjectState);
    for (const auto &s : o.sprites)
        size += s.source.size() + s.graphicsAddress.size() + s.signature.witness.size();
    for (const auto &m : o.maps)
        size += sizeof(m) + m.tiles.size() * sizeof(std::uint32_t);
    if (o.geometry) {
        size += sizeof(Graphics3DFrame) + o.geometry->texture.rgba.size();
        for (const auto *draws : {&o.geometry->draws, &o.geometry->sourceOrderDraws})
            for (const auto &d : *draws)
                size += sizeof(d) + d.mesh.vertices.size() * sizeof(MeshVertex) +
                        d.mesh.indices.size() * sizeof(std::uint16_t);
        for (const auto &t : o.geometry->textures)
            size += sizeof(t) + t.image.rgba.size();
        size += o.geometry->primitives.size() * sizeof(SourcePrimitive);
    }
    return size;
}
Observation observe2D(analysis::Context context, const GraphicsFrameState &graphics, const FrameState *decoded) {
    Observation observation;
    observation.context = std::move(context);
    observation.frame = graphics.number;
    if (decoded) {
        require(decoded->number == graphics.number, "Decoded and hardware graphics frames differ");
        observation.scene = decoded->sceneId.value_or("");
        observation.camera = decoded->camera;
        if (decoded->graphics)
            observation.maps = decoded->graphics->tilemaps;
        observation.verifiedObjects = decoded->objects;
        observation.geometry = decoded->geometry;
    }
    require(graphics.sprites.size() <= 512, "Source sprite budget exceeded");
    for (const auto &sprite : graphics.sprites) {
        if (sprite.hidden)
            continue;
        SpriteSample sample;
        sample.source = "sprite/" + std::to_string(sprite.slot);
        sample.graphicsAddress = "pattern/" + std::to_string(sprite.patternBank) + "/" + std::to_string(sprite.pattern);
        sample.bounds = {{float(sprite.x), float(sprite.y), 0},
                         {float(sprite.x + int(sprite.width)), float(sprite.y + int(sprite.height)), 0}};
        sample.palette = sprite.palette;
        sample.priority = sprite.priority;
        auto pixels = spritePatternImage(graphics, sprite);
        if (pixels) {
            if(std::ranges::all_of(pixels->indices,[](auto index){return index==0;})) {
                ++observation.transparentSprites;
                continue;
            }
            sample.signatureCoverage = SpriteSignatureCoverage::complete;
        }
        else {
            // Retain an explicitly partial descriptor for unqualified large layouts.
            auto first = sprite;
            first.width = first.height = 8;
            first.patternRowStride = 0;
            first.affine.reset(); first.doubleAffine = false;
            pixels = spritePatternImage(graphics, first);
            if (pixels) sample.signatureCoverage = SpriteSignatureCoverage::firstTile;
        }
        if (pixels) {
            RgbaImage image{pixels->width, pixels->height, std::vector<std::uint8_t>(pixels->indices.size() * 4)};
            for (unsigned i = 0; i < pixels->indices.size(); ++i) {
                image.rgba[i * 4] = image.rgba[i * 4 + 1] = image.rgba[i * 4 + 2] =
                    std::uint8_t(pixels->indices[i] * 255 / ((1U << pixels->bitsPerPixel) - 1));
                image.rgba[i * 4 + 3] = pixels->indices[i] ? 255 : 0;
            }
            sample.signature = imageSignature(image);
        }
        if (!sample.signature.bytes) {
            const auto text = sample.graphicsAddress + "/palette/" + std::to_string(sprite.palette);
            sample.signature.exact = hash(std::as_bytes(std::span(text)));
            sample.signature.secondary = hash(std::as_bytes(std::span(text)), 0x84222325cbf29ce4ULL);
            sample.signature.paletteIndependent = hash(std::as_bytes(std::span(sample.graphicsAddress)));
        }
        sample.signature.dimensions = {float(sprite.width), float(sprite.height), 0};
        observation.sprites.push_back(std::move(sample));
    }
    return observation;
}
std::vector<SpriteGroup> groupSprites(std::span<const Observation> history, const GroupSettings &settings,
                                      const Budget &budget, std::stop_token stop, std::atomic<float> *progress) {
    require(!history.empty() && history.size() <= budget.history && history.size() <= 32 && settings.gap >= 0 &&
                settings.gap <= 64 && settings.motionTolerance >= 0 && settings.motionTolerance <= 16 &&
                settings.coherentFrames >= 2 && settings.coherentFrames <= 32,
            "Invalid grouping history/settings");
    const auto &current = history.back();
    require(current.sprites.size() <= budget.sprites && current.sprites.size() <= 2048,
            "Sprite grouping budget exceeded");
    std::set<std::string> unique;
    std::optional<std::uint64_t> previousFrame;
    for (const auto &observation : history) {
        require(observation.context == current.context && observation.sprites.size() <= budget.sprites &&
                    (!previousFrame || observation.frame > *previousFrame),
                "Grouping source context/count/frame order changed");
        previousFrame = observation.frame;
    }
    for (const auto &s : current.sprites)
        require(s.space == CoordinateSpace::screen && unique.insert(s.source).second && finite(s.bounds.min) &&
                    finite(s.bounds.max) && s.bounds.max.x > s.bounds.min.x && s.bounds.max.y > s.bounds.min.y,
                "Invalid sprite bounds/source/space");
    const auto count = unsigned(current.sprites.size());
    Sets sets(count);
    std::vector<std::optional<ObjectId>> componentObjects;
    for (const auto& sprite : current.sprites) componentObjects.push_back(sprite.verifiedObject);
    std::vector<bool> ambiguous(count);
    std::vector<unsigned> coherent(count);
    std::map<std::pair<int, int>, std::vector<unsigned>> grid;
    for (unsigned i = 0; i < count; ++i) {
        if (stop.stop_requested())
            return {};
        const auto &a = current.sprites[i];
        const auto cell = std::pair(int(std::floor(a.bounds.min.x / 64)), int(std::floor(a.bounds.min.y / 64)));
        require(a.bounds.max.x - a.bounds.min.x <= 128 && a.bounds.max.y - a.bounds.min.y <= 128,
                "Oversized sprite requires explicit composition");
        for (int dy = -3; dy <= 3; ++dy)
            for (int dx = -3; dx <= 3; ++dx) {
                const auto found = grid.find({cell.first + dx, cell.second + dy});
                if (found == grid.end())
                    continue;
                for (auto j : found->second) {
                    const auto &b = current.sprites[j];
                    if (gap(a.bounds, b.bounds) > settings.gap)
                        continue;
                    const bool same = a.verifiedObject && a.verifiedObject == b.verifiedObject;
                    if (a.verifiedObject && b.verifiedObject && !same)
                        continue;
                    if (overlap(a.bounds, b.bounds) && !same) {
                        ambiguous[i] = ambiguous[j] = true;
                        continue;
                    }
                    unsigned samples{};
                    std::optional<Vec3> relative;
                    bool agrees = true;
                    for (const auto &observation : history) {
                        const auto pa = std::ranges::find(observation.sprites, a.source, &SpriteSample::source),
                                   pb = std::ranges::find(observation.sprites, b.source, &SpriteSample::source);
                        if (pa == observation.sprites.end() || pb == observation.sprites.end())
                            continue;
                        const auto delta = center(pa->bounds) - center(pb->bounds);
                        if (relative && distance(*relative, delta) > settings.motionTolerance)
                            agrees = false;
                        relative = delta;
                        ++samples;
                    }
                    const bool motion = agrees && samples >= settings.coherentFrames;
                    const bool affinity =
                        a.priority == b.priority && (!settings.paletteAffinity || a.palette == b.palette);
                    if (same || (affinity && (motion || history.size() < settings.coherentFrames))) {
                        const auto ar=sets.root(i), br=sets.root(j);
                        if (componentObjects[ar] && componentObjects[br] &&
                            componentObjects[ar]!=componentObjects[br]) {
                            ambiguous[i]=ambiguous[j]=true;
                            continue;
                        }
                        const auto owner=componentObjects[ar] ? componentObjects[ar] : componentObjects[br];
                        sets.join(i, j);
                        componentObjects[sets.root(i)]=owner;
                        if (motion)
                            ++coherent[i];
                        if (!motion)
                            ambiguous[i] = true;
                    }
                }
            }
        grid[cell].push_back(i);
        if (progress)
            progress->store(count ? float(i + 1) / count : 1, std::memory_order_relaxed);
    }
    std::map<unsigned, SpriteGroup> grouped;
    for (unsigned i = 0; i < count; ++i) {
        const auto &s = current.sprites[i];
        auto &g = grouped[sets.root(i)];
        if (g.members.empty()) {
            g.bounds = s.bounds;
            g.evidence = evidence(current, "spatial-grid + relative-motion/palette grouping");
            g.evidence.first = history.front().frame;
            g.verifiedObject = s.verifiedObject;
        } else {
            g.bounds = united(g.bounds, s.bounds);
            if (g.verifiedObject != s.verifiedObject)
                g.verifiedObject.reset();
        }
        g.members.push_back(s.source);
        g.evidence.graphics.push_back(s.source);
        if (s.signatureCoverage != SpriteSignatureCoverage::complete)
            g.evidence.reasons.push_back(s.source + (s.signatureCoverage == SpriteSignatureCoverage::firstTile ?
                ": partial first-tile pattern descriptor; complete source image unavailable" :
                ": address-only descriptor; source pattern pixels unavailable"));
        g.ambiguous |= ambiguous[i];
        g.evidence.score += coherent[i] ? 1 : 0;
    }
    std::vector<SpriteGroup> result;
    for (auto &[root, g] : grouped) {
        static_cast<void>(root);
        std::sort(g.members.begin(), g.members.end());
        g.key = "group";
        std::vector<std::uint64_t> exact, shape;
        for (const auto &name : g.members) {
            g.key += "/" + name;
            const auto &s = *std::ranges::find(current.sprites, name, &SpriteSample::source);
            const auto p = quantized(s.bounds.min - g.bounds.min, 16);
            exact.insert(exact.end(),
                         {std::uint64_t(p[0]), std::uint64_t(p[1]), s.signature.exact, s.signature.secondary});
            shape.insert(shape.end(), {std::uint64_t(p[0]), std::uint64_t(p[1]), s.signature.paletteIndependent});
        }
        g.signature.exact = digest(exact);
        g.signature.secondary = hash(std::as_bytes(std::span(exact)), 0x84222325cbf29ce4ULL);
        g.signature.paletteIndependent = digest(shape);
        g.signature.dimensions = g.bounds.max - g.bounds.min;
        g.evidence.score = g.verifiedObject ? .98 : g.ambiguous ? .35 : g.members.size() > 1 ? .8 : .5;
        g.evidence.reasons.push_back(std::to_string(g.members.size()) + " hardware primitives; " +
                                     std::to_string(history.size()) + " observations");
        g.evidence.reasons.push_back(
            "Relative position, movement, priority and palette evidence; slots are not persistent IDs");
        for (const auto &member : g.members)
            g.lineage.push_back("frame/" + std::to_string(current.frame) + "/" + member);
        if (g.ambiguous)
            g.evidence.contradictions.push_back(
                "Overlap or insufficient temporal evidence; composition may combine unrelated effects/objects");
        result.push_back(std::move(g));
        require(result.size() <= budget.groups, "Sprite group result budget exceeded");
    }
    if (history.size() > 1) {
        const auto prior = groupSprites(std::span(&history[history.size() - 2], 1), settings, budget, stop);
        for (auto &group : result) {
            unsigned predecessors{};
            for (const auto &p : prior)
                if (std::ranges::any_of(group.members, [&](const auto &m) {
                        return std::ranges::find(p.members, m) != p.members.end();
                    })) {
                    group.lineage.push_back("predecessor/frame/" + std::to_string(history[history.size() - 2].frame) +
                                            "/" + p.key);
                    ++predecessors;
                    const auto descendants = std::ranges::count_if(result, [&](const auto &g) {
                        return std::ranges::any_of(g.members, [&](const auto &m) {
                            return std::ranges::find(p.members, m) != p.members.end();
                        });
                    });
                    if (descendants > 1)
                        group.evidence.reasons.push_back(
                            "Primitive-membership split candidate; stable identity remains separate");
                }
            if (predecessors > 1)
                group.evidence.reasons.push_back("Primitive-membership merge candidate; requires review");
        }
    }
    if (progress)
        progress->store(1);
    return result;
}
void VisualTracker::update(const Observation &observation, std::span<const SpriteGroup> groups, float radius,
                           unsigned grace) {
    if ((context_ && *context_!=observation.context) ||
        (!scene_.empty() && !observation.scene.empty() && scene_!=observation.scene) ||
        (last_ && observation.frame<*last_))
        clear();
    context_=observation.context;
    if (!observation.scene.empty()) scene_=observation.scene;
    std::vector<analysis::ObjectObservation> objects;
    objects.reserve(groups.size());
    for (const auto &g : groups)
        objects.push_back({g.verifiedObject, g.key, std::to_string(g.signature.paletteIndependent), "visual candidate",
                           center(g.bounds), CoordinateSpace::screen,
                           g.verifiedObject ? analysis::Review::userVerified : analysis::Review::inferred, true});
    std::map<std::uint64_t, std::pair<Vec3, std::uint64_t>> before;
    for (const auto &t : tracker_.tracks())
        before.emplace(t.id, std::pair(t.object.position, t.last));
    tracker_.update(observation.frame, objects, radius, grace, true);
    tracks_.clear();
    for (const auto &track : tracker_.tracks()) {
        VisualTrack visual;
        visual.track = track;
        visual.evidence = evidence(observation, "temporal position/appearance + verified identity");
        const auto prior = before.find(track.id);
        if (prior != before.end() && track.last > prior->second.second)
            velocities_[track.id] =
                (track.object.position - prior->second.first) * (1.F / float(track.last - prior->second.second));
        visual.predicted = track.object.position + velocities_[track.id];
        const auto grouping = std::ranges::find(groups, track.object.source, &SpriteGroup::key);
        const bool ambiguous = track.ambiguous || (grouping != groups.end() && grouping->ambiguous);
        visual.identity = track.removed                   ? Identity::untracked
                          : ambiguous                     ? Identity::ambiguous
                          : track.object.verifiedId       ? Identity::verified
                          : track.last - track.first >= 3 ? Identity::strong
                                                          : Identity::weak;
        visual.evidence.score = visual.identity == Identity::verified    ? 1
                                : visual.identity == Identity::strong    ? .75
                                : visual.identity == Identity::ambiguous ? .2
                                                                         : .4;
        visual.evidence.graphics = {track.object.source};
        visual.evidence.first = track.first;
        visual.evidence.reasons.push_back(
            "Motion prediction is presentation evidence; duplicate/overlapping instances remain ambiguous");
        tracks_.push_back(std::move(visual));
    }
    std::erase_if(velocities_,[&](const auto& entry) {
        return std::ranges::none_of(tracks_,[&](const auto& visual) {
            return visual.track.id==entry.first && !visual.track.removed;
        });
    });
    last_ = observation.frame;
}
std::vector<GeometryCluster> clusterGeometry(std::span<const Observation> history, const Budget &budget,
                                             std::stop_token stop) {
    require(!history.empty() && history.size() <= budget.history, "Geometry history budget exceeded");
    const auto &current = history.back();
    std::vector<GeometryCluster> result;
    if (!current.geometry)
        return result;
    require(current.geometry->draws.size() <= budget.draws, "Geometry draw budget exceeded");
    struct Cached {
        const MeshData *mesh;
        Signature signature;
    };
    std::map<std::uint64_t, std::vector<Cached>> descriptors;
    const auto descriptor = [&](const MeshData &mesh) {
        const auto key = analysis::contentDigest(std::as_bytes(std::span(mesh.vertices))) ^
                         analysis::contentDigest(std::as_bytes(std::span(mesh.indices)));
        auto &bucket = descriptors[key];
        for (const auto &item : bucket)
            if (item.mesh->indices == mesh.indices && item.mesh->vertices.size() == mesh.vertices.size() &&
                std::equal(item.mesh->vertices.begin(), item.mesh->vertices.end(), mesh.vertices.begin(),
                           [](const auto &a, const auto &b) {
                               return a.position == b.position && a.normal == b.normal && a.uv == b.uv &&
                                      a.color == b.color;
                           }))
                return item.signature;
        auto signature = geometrySignature(mesh, budget);
        bucket.push_back({&mesh, signature});
        return signature;
    };
    unsigned triangles{};
    for (unsigned di = 0; di < current.geometry->draws.size(); ++di) {
        if (stop.stop_requested())
            return {};
        const auto &draw = current.geometry->draws[di];
        if (!draw.visible)
            continue;
        const auto signature = descriptor(draw.mesh);
        triangles += unsigned(draw.mesh.indices.size() / 3);
        require(triangles <= budget.triangles, "Geometry frame triangle budget exceeded");
        Sets sets(unsigned(draw.mesh.vertices.size()));
        std::map<std::array<std::int64_t, 3>, unsigned> welded;
        for (unsigned v = 0; v < draw.mesh.vertices.size(); ++v) {
            const auto [i, inserted] = welded.emplace(quantized(draw.mesh.vertices[v].position), v);
            if (!inserted)
                sets.join(v, i->second);
        }
        for (std::size_t t = 0; t < draw.mesh.indices.size(); t += 3) {
            sets.join(draw.mesh.indices[t], draw.mesh.indices[t + 1]);
            sets.join(draw.mesh.indices[t], draw.mesh.indices[t + 2]);
        }
        std::map<unsigned, std::vector<std::uint16_t>> parts;
        for (auto index : draw.mesh.indices)
            parts[sets.root(index)].push_back(index);
        unsigned component{};
        for (const auto &[root, indices] : parts) {
            static_cast<void>(root);
            GeometryCluster c;
            c.key = "geometry/" + std::to_string(di) + "/" + std::to_string(component++);
            c.sources = {draw.geometry + "#" + std::to_string(component - 1)};
            c.draws = {di};
            c.transform = draw.model;
            c.space = draw.space;
            c.evidence = evidence(current, "welded triangle connectivity + temporal transform/shape");
            c.evidence.graphics = c.sources;
            c.signature = signature;
            MeshData componentMesh;
            std::map<std::uint16_t, std::uint16_t> remap;
            for (auto index : indices) {
                const auto [entry, inserted] = remap.emplace(index, std::uint16_t(componentMesh.vertices.size()));
                if (inserted)
                    componentMesh.vertices.push_back(draw.mesh.vertices[index]);
                componentMesh.indices.push_back(entry->second);
            }
            c.signature = parts.size() == 1 ? signature : geometrySignature(componentMesh, budget);
            bool first = true;
            for (auto index : indices) {
                const auto p = draw.space == CoordinateSpace::model
                                   ? transformed(draw.mesh.vertices[index].position, draw.model)
                                   : draw.mesh.vertices[index].position;
                if (first) {
                    c.bounds = {p, p};
                    first = false;
                } else
                    c.bounds = united(c.bounds, {p, p});
            }
            const bool world = (draw.space == CoordinateSpace::model || draw.space == CoordinateSpace::world) &&
                               current.geometry->confidence == GraphicsConfidence::verified;
            if (world)
                c.space = CoordinateSpace::world;
            else {
                c.evidence.status = Status::unsupported;
                c.evidence.contradictions.push_back(
                    "No verified model-to-world association; free-camera reconstruction unavailable");
            }
            unsigned stable{}, moving{}, alternatives{};
            for (const auto &prior : history) {
                require(prior.context == current.context, "Geometry history context changed");
                if (!prior.geometry || prior.frame == current.frame)
                    continue;
                std::vector<const GeometryDraw *> matches;
                for (const auto &d : prior.geometry->draws)
                    if (d.visible && d.geometry == draw.geometry)
                        matches.push_back(&d);
                if (matches.size() != 1) {
                    alternatives += unsigned(matches.size());
                    continue;
                }
                const auto &p = *matches.front();
                if (distance(p.model.position, draw.model.position) < .001F &&
                    distance(p.model.rotation, draw.model.rotation) < .001F)
                    ++stable;
                else
                    ++moving;
            }
            c.staticObserved = stable >= 2 && !moving;
            c.movingObserved = moving > 0;
            c.ambiguous = alternatives > 1;
            c.classification = moving        ? GeometryClass::movingRigid
                               : stable >= 2 ? GeometryClass::staticEnvironment
                                             : GeometryClass::unknown;
            if (std::ranges::any_of(current.verifiedObjects, [&](const auto &o) {
                    return o.id == draw.source && (o.type == ObjectType::player || o.type == ObjectType::enemy);
                }))
                c.classification = GeometryClass::character;
            c.evidence.score = world ? (c.ambiguous ? .3 : stable || moving ? .8 : .5) : .1;
            c.evidence.reasons.push_back("Connected component within a draw; a draw is not assumed to be one model");
            c.evidence.reasons.push_back(std::to_string(stable) + " stable / " + std::to_string(moving) +
                                         " changed transform observations");
            if (c.ambiguous)
                c.evidence.contradictions.push_back("Source geometry reused by multiple prior draws");
            result.push_back(std::move(c));
            require(result.size() <= budget.groups, "Geometry cluster budget exceeded");
        }
    }
    // Cross-draw connectivity is used only with a current verified source-object
    // association and a shared rigid transform. Material/texture equality alone
    // is insufficient: nearby props routinely share both.
    for (std::size_t i = 0; i < result.size(); ++i)
        for (std::size_t j = i + 1; j < result.size();) {
            auto &a = result[i];
            const auto &b = result[j];
            const auto &da = current.geometry->draws[a.draws.front()];
            const auto &db = current.geometry->draws[b.draws.front()];
            if (a.space == CoordinateSpace::world && b.space == a.space && da.source && da.source == db.source &&
                a.draws.front() != b.draws.front() && a.transform.position == b.transform.position &&
                a.transform.rotation == b.transform.rotation && a.transform.scale == b.transform.scale &&
                gap(a.bounds, b.bounds) < .015F &&
                std::max(a.bounds.min.z - b.bounds.max.z, b.bounds.min.z - a.bounds.max.z) < .015F) {
                a.sources.insert(a.sources.end(), b.sources.begin(), b.sources.end());
                a.draws.insert(a.draws.end(), b.draws.begin(), b.draws.end());
                a.bounds = united(a.bounds, b.bounds);
                std::array<std::uint64_t, 2> hashes{a.signature.exact, b.signature.exact};
                a.signature.exact = hash(std::as_bytes(std::span(hashes)));
                hashes = {a.signature.topology, b.signature.topology};
                a.signature.topology = hash(std::as_bytes(std::span(hashes)));
                a.signature.bytes += b.signature.bytes;
                a.signature.dimensions = a.bounds.max - a.bounds.min;
                a.evidence.graphics = a.sources;
                a.evidence.reasons.push_back(
                    "Cross-draw touching components share verified source association and rigid transform");
                a.ambiguous |= b.ambiguous;
                result.erase(result.begin() + j);
            } else
                ++j;
        }
    for (auto &c : result)
        if (c.classification != GeometryClass::character && c.space == CoordinateSpace::world) {
            const auto repeats = std::ranges::count_if(result, [&](const auto &other) {
                return other.signature.topology == c.signature.topology &&
                       distance(other.signature.dimensions, c.signature.dimensions) < .01F;
            });
            if (repeats > 1) {
                c.evidence.reasons.push_back(
                    std::to_string(repeats) +
                    " repeated topology/dimension components; shared shape does not establish semantics");
                if (c.classification == GeometryClass::staticEnvironment)
                    c.classification = GeometryClass::repeatedProp;
            }
        }
    for (unsigned i = 0; i < current.geometry->primitives.size() && result.size() < budget.groups; ++i) {
        const auto &p = current.geometry->primitives[i];
        if (!p.vertexCount)
            continue;
        GeometryCluster c;
        c.key = "screen/" + std::to_string(i);
        c.sources = {"command/" + std::to_string(p.commandWord)};
        c.space = p.space;
        c.bounds = {{p.positions[0].x, p.positions[0].y, 0}, {p.positions[0].x, p.positions[0].y, 0}};
        for (unsigned v = 1; v < std::min(p.vertexCount, 4U); ++v) {
            const Vec3 at{p.positions[v].x, p.positions[v].y, 0};
            c.bounds = united(c.bounds, {at, at});
        }
        c.evidence = evidence(current, "screen primitive observation");
        c.evidence.status = Status::unsupported;
        c.evidence.contradictions = {"Screen primitives do not provide world-space models"};
        result.push_back(std::move(c));
    }
    return result;
}
} // namespace mrr::reconstruction
