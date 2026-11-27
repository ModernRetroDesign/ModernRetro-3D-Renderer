// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/SpriteBaker.hpp>
#include <ModernRetro3dRenderer/ImageIO.hpp>
#include <ModernRetro3dRenderer/AnalysisStorage.hpp>
#include "ReconstructionJson.hpp"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <numbers>
#include <sstream>
#include <limits>
#include <set>
#include <climits>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

namespace mrr::reconstruction {
using namespace detail;
namespace {
std::vector<std::byte> png(const RgbaImage &image) { return encodePng(image); }

Bounds meshBounds(const MeshData &mesh) {
    demand(!mesh.vertices.empty(), "Model has no vertices");
    Bounds b{mesh.vertices.front().position, mesh.vertices.front().position};
    for (const auto &v : mesh.vertices) {
        b.min = {std::min(b.min.x, v.position.x), std::min(b.min.y, v.position.y), std::min(b.min.z, v.position.z)};
        b.max = {std::max(b.max.x, v.position.x), std::max(b.max.y, v.position.y), std::max(b.max.z, v.position.z)};
    }
    return b;
}
MeshData samplePose(const ModelClip &clip, double seconds) {
    const auto &poses = clip.poses;
    const double period = clip.duration>0?clip.duration:poses.size() > 1 ? poses.back().time + (poses.back().time - poses[poses.size() - 2].time) : 1;
    double time = clip.loop ? std::fmod(std::max(0.0, seconds), period) : std::min(seconds, poses.back().time);
    unsigned index{};
    while (index + 1 < poses.size() && poses[index + 1].time <= time)
        ++index;
    const auto next = index + 1 < poses.size() ? index + 1 : clip.loop ? 0 : index;
    const auto end = next ? poses[next].time : period;
    const auto length = end - poses[index].time;
    const float alpha = length > 0 ? float((time - poses[index].time) / length) : 0;
    MeshData sampled = poses[index].mesh;
    const auto &other = poses[next].mesh;
    if (sampled.vertices.size() == other.vertices.size() && sampled.indices == other.indices)
        for (unsigned i = 0; i < sampled.vertices.size(); ++i) {
            auto &v = sampled.vertices[i];
            const auto &b = other.vertices[i];
            v.position = v.position * (1 - alpha) + b.position * alpha;
            v.normal = normalized(v.normal * (1 - alpha) + b.normal * alpha, {0, 1, 0});
            v.color = v.color * (1 - alpha) + b.color * alpha;
        }
    return sampled;
}
CameraState bakeCamera(Vec3 target, float angle, float elevation, float height, float distance) {
    CameraState c;
    c.target = target;
    c.eye = target +
            Vec3{std::sin(angle) * std::cos(elevation), std::sin(elevation), std::cos(angle) * std::cos(elevation)} *
                distance;
    c.projection = Projection::orthographic;
    c.orthoHeight = height;
    c.nearPlane = .001F;
    c.farPlane = distance * 4 + 100;
    return c;
}
float edge(Vec3 a, Vec3 b, float x, float y) {
    return (b.x - a.x) * (y - a.y) - (b.y - a.y) * (x - a.x);
}
RgbaImage raster(const MeshData &mesh, const Material &material, const RgbaImage *texture, const CameraState &camera,
                 const BakeSettings &settings, std::stop_token stop) {
    const unsigned size = settings.resolution;
    RgbaImage image{size, size, std::vector<std::uint8_t>(std::size_t(size) * size * 4)};
    std::vector<float> depth(std::size_t(size) * size, std::numeric_limits<float>::infinity());
    const auto clip = clipFromWorld(camera, 1);
    const auto light = normalized(settings.light, {0, 1, 0});
    std::vector<Vec3> screen;
    screen.reserve(mesh.vertices.size());
    for (const auto &v : mesh.vertices) {
        const auto projected = projectToNdc(clip, v.position);
        demand(projected.has_value(), "Baking projection unavailable");
        screen.push_back({(projected->x + 1) * .5F * size, (1 + projected->y) * .5F * size, projected->z});
    }
    for (std::size_t at = 0; at < mesh.indices.size(); at += 3) {
        if (stop.stop_requested())
            return {};
        const auto i = mesh.indices[at], j = mesh.indices[at + 1], k = mesh.indices[at + 2];
        const auto a = screen[i], b = screen[j], c = screen[k];
        const float area = edge(a, b, c.x, c.y);
        if (std::abs(area) < 1e-7F)
            continue;
        const int minX = std::max(0, int(std::floor(std::min({a.x, b.x, c.x})))),
                  maxX = std::min(int(size) - 1, int(std::ceil(std::max({a.x, b.x, c.x}))));
        const int minY = std::max(0, int(std::floor(std::min({a.y, b.y, c.y})))),
                  maxY = std::min(int(size) - 1, int(std::ceil(std::max({a.y, b.y, c.y}))));
        for (int y = minY; y <= maxY; ++y)
            for (int x = minX; x <= maxX; ++x) {
                const auto w0 = edge(b, c, float(x) + .5F, float(y) + .5F) / area,
                           w1 = edge(c, a, float(x) + .5F, float(y) + .5F) / area, w2 = 1 - w0 - w1;
                if (w0 < 0 || w1 < 0 || w2 < 0)
                    continue;
                const auto z = w0 * a.z + w1 * b.z + w2 * c.z;
                const auto pixel = std::size_t(y) * size + unsigned(x);
                if (z >= depth[pixel])
                    continue;
                const auto &va = mesh.vertices[i];
                const auto &vb = mesh.vertices[j];
                const auto &vc = mesh.vertices[k];
                const auto normal = normalized(va.normal * w0 + vb.normal * w1 + vc.normal * w2, {0, 1, 0});
                float shade = settings.ambient + (1 - settings.ambient) * std::max(0.F, dot(normal, light));
                if(settings.shadingBands>1)shade=std::round(shade*(settings.shadingBands-1))/(settings.shadingBands-1);
                Vec3 color = va.color * w0 + vb.color * w1 + vc.color * w2;
                color = {color.x * material.color.x, color.y * material.color.y, color.z * material.color.z};
                float alpha = material.opacity;
                if (texture) {
                    const float u = va.uv[0] * w0 + vb.uv[0] * w1 + vc.uv[0] * w2,
                                v = va.uv[1] * w0 + vb.uv[1] * w1 + vc.uv[1] * w2;
                    const auto tx = std::min(texture->width - 1,
                                             unsigned(std::clamp(u, 0.F, 1.F) * float(texture->width))),
                               ty = std::min(texture->height - 1,
                                             unsigned(std::clamp(v, 0.F, 1.F) * float(texture->height)));
                    const auto p = (std::size_t(ty) * texture->width + tx) * 4;
                    color = {color.x * texture->rgba[p] / 255.F, color.y * texture->rgba[p + 1] / 255.F,
                             color.z * texture->rgba[p + 2] / 255.F};
                    alpha *= texture->rgba[p + 3] / 255.F;
                }
                const auto opacity = unsigned(std::lround(std::clamp(alpha, 0.F, 1.F) * 255));
                if (!opacity || opacity < settings.pixels.alphaThreshold)
                    continue;
                depth[pixel] = z;
                image.rgba[pixel * 4] = std::uint8_t(std::lround(std::clamp(color.x * shade, 0.F, 1.F) * 255));
                image.rgba[pixel * 4 + 1] = std::uint8_t(std::lround(std::clamp(color.y * shade, 0.F, 1.F) * 255));
                image.rgba[pixel * 4 + 2] = std::uint8_t(std::lround(std::clamp(color.z * shade, 0.F, 1.F) * 255));
                image.rgba[pixel * 4 + 3] = std::uint8_t(opacity);
            }
    }
    return image;
}
RgbaImage process(RgbaImage image, const PixelProcessing &options) {
    if(options.outline) {
        const auto old=image.rgba;
        for(unsigned y=1;y+1<image.height;++y)for(unsigned x=1;x+1<image.width;++x) {
            const auto at=(std::size_t(y)*image.width+x)*4;
            if(old[at+3])continue;
            if(old[at-4+3]||old[at+4+3]||old[at-image.width*4+3]||old[at+image.width*4+3]) {
                for(unsigned c=0;c<3;++c)image.rgba[at+c]=options.outlineColor[c];image.rgba[at+3]=255;
            }
        }
    }
    constexpr int bayer[4][4]{{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    for (unsigned y = 0; y < image.height; ++y)
        for (unsigned x = 0; x < image.width; ++x) {
            const auto at = (std::size_t(y) * image.width + x) * 4;
            if (!image.rgba[at + 3])
                continue;
            for (unsigned channel = 0; channel < 3; ++channel) {
                const float value =
                    float(image.rgba[at + channel]) +
                    (options.dither ? (float(bayer[y % 4][x % 4]) - 7.5F) * 255 / (16.F * (options.levels - 1)) : 0);
                const auto level = std::lround(std::clamp(value, 0.F, 255.F) * (options.levels - 1) / 255);
                image.rgba[at + channel] = std::uint8_t(std::lround(float(level) * 255 / (options.levels - 1)));
            }
            if (!options.palette.empty()) {
                unsigned best = UINT_MAX;
                std::array<std::uint8_t, 3> selected{};
                for (const auto &color : options.palette) {
                    unsigned error{};
                    for (unsigned c = 0; c < 3; ++c) {
                        const int delta = int(color[c]) - image.rgba[at + c];
                        error += unsigned(delta * delta);
                    }
                    if (error < best) {
                        best = error;
                        selected = color;
                    }
                }
                for (unsigned c = 0; c < 3; ++c)
                    image.rgba[at + c] = selected[c];
            }
        }
    if (options.cleanEdges) {
        auto copy = image.rgba;
        for (unsigned y = 1; y + 1 < image.height; ++y)
            for (unsigned x = 1; x + 1 < image.width; ++x) {
                const auto at = (std::size_t(y) * image.width + x) * 4;
                if (!image.rgba[at + 3])
                    continue;
                unsigned neighbors{};
                for (int dy = -1; dy <= 1; ++dy)
                    for (int dx = -1; dx <= 1; ++dx)
                        if ((dx || dy) &&
                            image.rgba[(std::size_t(int(y) + dy) * image.width + unsigned(int(x) + dx)) * 4 + 3])
                            ++neighbors;
                if (!neighbors)
                    for (unsigned c = 0; c < 4; ++c)
                        copy[at + c] = 0;
            }
        image.rgba = std::move(copy);
    }
    if (options.upscale == 1)
        return image;
    RgbaImage output{image.width * options.upscale, image.height * options.upscale, {}};
    output.rgba.resize(std::size_t(output.width) * output.height * 4);
    for (unsigned y = 0; y < output.height; ++y)
        for (unsigned x = 0; x < output.width; ++x)
            for (unsigned c = 0; c < 4; ++c)
                output.rgba[(std::size_t(y) * output.width + x) * 4 + c] =
                    image.rgba[(std::size_t(y / options.upscale) * image.width + x / options.upscale) * 4 + c];
    return output;
}
Json meshJson(const MeshData &mesh) {
    Json vertices = Json::array();
    for (const auto &v : mesh.vertices)
        vertices.push_back(Json::array({v.position.x, v.position.y, v.position.z, v.normal.x, v.normal.y, v.normal.z,
                                        v.uv[0], v.uv[1], v.color.x, v.color.y, v.color.z}));
    return Json{{"vertices", vertices}, {"indices", mesh.indices}};
}
MeshData mesh(const Json &j) {
    fields(j, {"vertices", "indices"});
    demand(j.at("vertices").is_array() && j.at("vertices").size() <= 65536 && j.at("indices").is_array() &&
               j.at("indices").size() <= 24576,
           "Baking source geometry budget");
    MeshData mesh;
    for (const auto &row : j.at("vertices")) {
        demand(row.is_array() && row.size() == 11, "Baking vertex format");
        mesh.vertices.push_back(
            {{row[0], row[1], row[2]}, {row[3], row[4], row[5]}, {row[6], row[7]}, {row[8], row[9], row[10]}});
    }
    for (const auto &index : j.at("indices")) {
        const auto value = unsignedValue(index);
        demand(value <= UINT16_MAX && value < mesh.vertices.size(), "Baking mesh index bounds");
        mesh.indices.push_back(std::uint16_t(value));
    }
    static_cast<void>(geometrySignature(mesh));
    return mesh;
}
std::filesystem::path destination(const std::filesystem::path &root, const std::filesystem::path &relative) {
    demand(!relative.empty() && !relative.is_absolute(), "Sprite export requires relative paths");
    auto folder = std::filesystem::canonical(root);
    for (const auto &part : relative.parent_path()) {
        const auto name = part.string();
        demand(!name.empty() && name != "." && name != ".." && name.find_first_of("<>:\\|?*\"") == std::string::npos,
               "Unsafe sprite output directory");
        folder /= part;
#ifdef _WIN32
        const auto attributes = GetFileAttributesW(folder.c_str());
        demand(attributes == INVALID_FILE_ATTRIBUTES || !(attributes & FILE_ATTRIBUTE_REPARSE_POINT),
               "Linked sprite output directory rejected");
#endif
        demand(!std::filesystem::is_symlink(folder), "Linked sprite output directory rejected");
        if (!std::filesystem::exists(folder))
            std::filesystem::create_directory(folder);
        demand(std::filesystem::is_directory(folder), "Output parent is not a directory");
    }
    const auto name = relative.filename().string();
    demand(!name.empty() && name != "." && name != ".." && name.find_first_of("<>:\\|?*\"") == std::string::npos &&
               name.back() != '.' && name.back() != ' ',
           "Unsafe sprite output name");
    const auto target = folder / relative.filename();
    if (std::filesystem::exists(target) || std::filesystem::is_symlink(target))
        demand(!std::filesystem::is_symlink(target) && std::filesystem::is_regular_file(target) &&
                   std::filesystem::hard_link_count(target) == 1,
               "Refusing linked/nonregular sprite export target");
    return target;
}
void atomicBytes(const std::filesystem::path &root, const std::filesystem::path &relative,
                 std::span<const std::byte> bytes) {
    demand(bytes.size() <= 8 * 1024 * 1024, "Sprite output file budget exceeded");
    const auto target = destination(root, relative);
    auto temporary = target;
    temporary += ".stage-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    struct Cleanup {
        std::filesystem::path p;
        ~Cleanup() {
            std::error_code error;
            std::filesystem::remove(p, error);
        }
    } cleanup{temporary};
#ifdef _WIN32
    const auto file =
        CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    demand(file != INVALID_HANDLE_VALUE, "Cannot create exclusive sprite output");
    DWORD written{};
    const bool success = WriteFile(file, bytes.data(), DWORD(bytes.size()), &written, nullptr) &&
                         written == bytes.size() && FlushFileBuffers(file);
    CloseHandle(file);
    demand(success, "Sprite output write failed");
    demand(MoveFileExW(temporary.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0,
           "Sprite output rename failed");
#else
    const int file = ::open(temporary.c_str(), O_CREAT | O_EXCL | O_WRONLY | O_NOFOLLOW, 0600);
    demand(file >= 0, "Cannot create exclusive sprite output");
    const auto written = ::write(file, bytes.data(), bytes.size());
    const auto flushed = ::fsync(file);
    ::close(file);
    demand(written == static_cast<ssize_t>(bytes.size()) && flushed == 0, "Sprite output write failed");
    std::filesystem::rename(temporary, target);
#endif
}
void addBox(MeshData &mesh, Vec3 center, Vec3 size, Vec3 color, float rotation = 0) {
    const std::array<Vec3, 8> points{Vec3{-.5F, -.5F, -.5F}, Vec3{.5F, -.5F, -.5F}, Vec3{.5F, .5F, -.5F},
                                     Vec3{-.5F, .5F, -.5F},  Vec3{-.5F, -.5F, .5F}, Vec3{.5F, -.5F, .5F},
                                     Vec3{.5F, .5F, .5F},    Vec3{-.5F, .5F, .5F}};
    constexpr unsigned triangles[]{0, 2, 1, 0, 3, 2, 4, 5, 6, 4, 6, 7, 0, 4, 7, 0, 7, 3,
                                   1, 2, 6, 1, 6, 5, 0, 1, 5, 0, 5, 4, 3, 7, 6, 3, 6, 2};
    const auto transform = [&](Vec3 p) {
        p = {p.x * size.x, p.y * size.y, p.z * size.z};
        return Vec3{p.x, p.y * std::cos(rotation) - p.z * std::sin(rotation),
                    p.y * std::sin(rotation) + p.z * std::cos(rotation)} +
               center;
    };
    for (unsigned i = 0; i < std::size(triangles); i += 3) {
        const auto a = transform(points[triangles[i]]), b = transform(points[triangles[i + 1]]),
                   c = transform(points[triangles[i + 2]]);
        const auto n = normalized(cross(b - a, c - a), {0, 1, 0});
        for (unsigned j = 0; j < 3; ++j) {
            mesh.indices.push_back(std::uint16_t(mesh.vertices.size()));
            mesh.vertices.push_back({transform(points[triangles[i + j]]), n, {float(j == 1), float(j == 2)}, color});
        }
    }
}
} // namespace
BakedSprites bakeSprites(const BakingModel &model, const BakeSettings &settings, std::stop_token stop,
                         std::atomic<float> *progress) {
    const auto start = std::chrono::steady_clock::now();
    if(stop.stop_requested()){BakedSprites result;result.cancelled=true;return result;}
    if(model.rig) {
        auto exact=sampleSkeletalFrames(model,settings);
        auto result=bakeSprites(exact,settings,stop,progress);
        if(!result.cancelled) {
            auto metadata=parseJson(result.metadataJson);metadata["cacheKey"]=bakeFingerprint(model,settings);
            metadata["sampling"]="exact CPU skeletal evaluation at each requested source time";result.metadataJson=metadata.dump(2);
        }
        result.milliseconds=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();return result;
    }
    demand(identifier(model.id) && !model.author.empty() && !model.license.empty() && !model.clips.empty() &&
               model.clips.size() <= 16,
           "Source model identity/license/clip bounds");
    validateMaterial(model.material);
    demand(settings.directions == 4 || settings.directions == 8 || settings.directions == 16,
           "Baking requires 4/8/16 directions");
    demand(settings.resolution >= 8 && settings.resolution <= 256 && settings.frames && settings.frames <= 64 &&
               settings.durationMs >= settings.frames && settings.durationMs <= 60000 &&
               settings.maximumAtlas <= 1024 && settings.maximumAtlas >= settings.resolution,
           "Baking dimensions/timing exceed limits");
    demand(std::isfinite(settings.elevation) && std::abs(settings.elevation) < 1.3F && std::isfinite(settings.margin) &&
               settings.margin >= .02F && settings.margin <= 2 && std::isfinite(settings.ambient) &&
               settings.ambient >= 0 && settings.ambient <= 1,
           "Invalid baking camera/lighting");
    demand(std::isfinite(settings.startAngle)&&std::abs(settings.startAngle)<=100&&settings.shadingBands<=32,"Invalid angle/shading bands");
    demand(settings.padding<=8&&settings.resolution>2*settings.padding+2,"Sprite padding leaves no usable frame");
    demand(model.sampledFrames||(!settings.sampleFps&&!settings.startSeconds&&!settings.endSeconds&&!settings.keyframeAligned),"FPS/range/keyframe controls require a skeletal source");
    static_cast<void>(vectorJson(settings.light));
    demand(settings.pixels.levels >= 2 && settings.pixels.levels <= 256 && settings.pixels.upscale >= 1 &&
               settings.pixels.upscale <= 8 && settings.pixels.alphaThreshold <= 255 &&
               settings.pixels.palette.size() <= 256,
           "Pixel processing limits");
    if (model.texture)
        static_cast<void>(imageSignature(*model.texture));
    std::vector<const ModelClip *> clips;
    Bounds bounds;
    bool first = true;
    unsigned maxTriangles{};
    std::size_t sourceBytes{};
    std::set<std::string> names;
    for (const auto &clip : model.clips) {
        demand(identifier(clip.name) && names.insert(clip.name).second && !clip.poses.empty() &&
                   clip.poses.size() <= 64,
               "Invalid/repeated model clip");
        demand(clip.poses.front().time == 0, "Source clip must start at time zero");
        demand(std::isfinite(clip.duration)&&clip.duration>=0&&clip.duration<=60&&
            (!clip.duration||clip.duration>=clip.poses.back().time),"Invalid source clip duration");
        double previous = -1;
        for (const auto &pose : clip.poses) {
            demand(std::isfinite(pose.time) && pose.time >= 0 && pose.time <= 60 && pose.time > previous,
                   "Pose times must increase");
            previous = pose.time;
            const auto signature = geometrySignature(pose.mesh);
            maxTriangles = std::max(maxTriangles, unsigned(pose.mesh.indices.size() / 3));
            sourceBytes += std::size_t(signature.bytes);
            demand(sourceBytes <= 32 * 1024 * 1024, "Baking source memory limit");
            const auto b = meshBounds(pose.mesh);
            if (first) {
                bounds = b;
                first = false;
            } else {
                bounds.min = {std::min(bounds.min.x, b.min.x), std::min(bounds.min.y, b.min.y),
                              std::min(bounds.min.z, b.min.z)};
                bounds.max = {std::max(bounds.max.x, b.max.x), std::max(bounds.max.y, b.max.y),
                              std::max(bounds.max.z, b.max.z)};
            }
        }
        if (settings.clips.empty() || std::ranges::find(settings.clips, clip.name) != settings.clips.end())
            clips.push_back(&clip);
    }
    for (const auto &name : settings.clips)
        demand(names.contains(name), "Requested source animation unavailable; skeletal animation is not inferred");
    demand(!clips.empty(), "No source animation selected");
    unsigned samples{};for(auto c:clips)samples+=model.sampledFrames?unsigned(c->poses.size()):settings.frames;
    const unsigned count = samples * settings.directions, cell = settings.resolution * settings.pixels.upscale;
    demand(count <= 1024 && cell <= settings.maximumAtlas &&
               std::uint64_t(maxTriangles) * settings.resolution * settings.resolution * count <= 400000000ULL,
           "Baking work/atlas budget exceeded");
    const unsigned columns = std::min(settings.maximumAtlas / cell, unsigned(std::ceil(std::sqrt(float(count))))),
                   rows = (count + columns - 1) / columns;
    demand(rows <= settings.maximumAtlas / cell, "Atlas exceeds native profile texture limit");
    auto target = (bounds.min + bounds.max) * .5F;
    // Skeletal bodies share the asset origin with their runtime mesh. Centering
    // an asymmetric rig's X/Z bounds would shift its root when camera bins change.
    if(model.skeletal){target.x=0;target.z=0;}
    const float extent = std::max(
                    {bounds.max.x - bounds.min.x, bounds.max.y - bounds.min.y, bounds.max.z - bounds.min.z, .01F}),
                distance = extent * 4 + 1;
    float half{};
    for (unsigned direction = 0; direction < settings.directions; ++direction) {
        const auto camera = bakeCamera(target, settings.startAngle+2 * std::numbers::pi_v<float> * direction / settings.directions,
                                       settings.elevation, 1, distance);
        const auto basis = cameraBasis(camera);
        for (const auto *clip : clips)
            for (const auto &pose : clip->poses)
                for (const auto &v : pose.mesh.vertices) {
                    const auto delta = v.position - target;
                    half = std::max({half, std::abs(dot(delta, basis.right)), std::abs(dot(delta, basis.up))});
                }
    }
    const float height = std::max(.01F, 2 * half * (1 + settings.margin)/(1-2.F*settings.padding/settings.resolution));
    const auto anchorCamera = bakeCamera(target, settings.startAngle, settings.elevation, height, distance);
    const Vec3 feet=model.skeletal?Vec3{}:Vec3{target.x,bounds.min.y,target.z};
    const auto anchor = projectToNdc(clipFromWorld(anchorCamera, 1), feet);
    demand(anchor.has_value(), "Stable feet anchor unavailable");
    const Vec2 pivot{(anchor->x + 1) * .5F, (1 + anchor->y) * .5F};
    demand(pivot.x >= 0 && pivot.x <= 1 && pivot.y >= 0 && pivot.y <= 1, "Feet anchor outside bake frame");
    BakedSprites output;
    output.image = {columns * cell, rows * cell,
                    std::vector<std::uint8_t>(std::size_t(columns) * rows * cell * cell * 4)};
    Json frames = Json::array(), clipJson = Json::object(),frameMetadata=Json::array();
    unsigned index{};
    for (const auto *clip : clips) {
        const unsigned frameCount=model.sampledFrames?unsigned(clip->poses.size()):settings.frames;
        Json directions = Json::array();
        const double sourceDuration =
            clip->duration>0?clip->duration:clip->poses.size() > 1
                ? clip->poses.back().time + (clip->poses.back().time - clip->poses[clip->poses.size() - 2].time)
                : 1;
        for (unsigned direction = 0; direction < settings.directions; ++direction) {
            Json track = Json::array();
            const auto camera = bakeCamera(target, settings.startAngle+2 * std::numbers::pi_v<float> * direction / settings.directions,
                                           settings.elevation, height, distance);
            for (unsigned frame = 0; frame < frameCount; ++frame) {
                if (stop.stop_requested()) {
                    output = {};
                    output.cancelled = true;
                    return output;
                }
                const auto pose = model.sampledFrames?clip->poses[frame].mesh:samplePose(*clip, sourceDuration * frame / frameCount);
                auto image =
                    raster(pose, model.material, model.texture ? &*model.texture : nullptr, camera, settings, stop);
                if (stop.stop_requested()) {
                    output = {};
                    output.cancelled = true;
                    return output;
                }
                image = process(std::move(image), settings.pixels);
                unsigned minX=cell,minY=cell,maxX{},maxY{};bool opaque{};
                for(unsigned iy=0;iy<cell;++iy)for(unsigned ix=0;ix<cell;++ix)if(image.rgba[(std::size_t(iy)*cell+ix)*4+3]) {
                    opaque=true;minX=std::min(minX,ix);minY=std::min(minY,iy);maxX=std::max(maxX,ix);maxY=std::max(maxY,iy);
                }
                const unsigned x = (index % columns) * cell, y = (index / columns) * cell;
                for (unsigned row = 0; row < cell; ++row)
                    std::copy_n(image.rgba.begin() + std::size_t(row) * cell * 4, std::size_t(cell) * 4,
                                output.image.rgba.begin() + (std::size_t(y + row) * output.image.width + x) * 4);
                frames.push_back(Json{{"x", x}, {"y", y}, {"width", cell}, {"height", cell}});
                const unsigned duration=clip->duration>0?std::max(frameCount,unsigned(std::lround(clip->duration*1000))):settings.durationMs;
                unsigned ms=duration/frameCount+(frame<duration%frameCount?1:0);
                if(model.sampledFrames) {
                    const auto boundary=[&](unsigned at){if(!at)return 0U;if(at==frameCount)return duration;
                        return std::clamp(unsigned(std::lround(clip->poses[at].time*1000)),at,duration-(frameCount-at));};
                    ms=boundary(frame+1)-boundary(frame);
                }
                frameMetadata.push_back(Json{{"frame",index},{"clip",clip->name},{"direction",direction},
                    {"sourceSeconds",settings.startSeconds+(model.sampledFrames?clip->poses[frame].time:sourceDuration*frame/frameCount)},
                    {"rect",Json::array({x,y,cell,cell})},{"durationMs",ms},{"padding",settings.padding*settings.pixels.upscale},
                    {"visibleBounds",opaque?Json::array({minX,minY,maxX-minX+1,maxY-minY+1}):Json()}});
                track.push_back(Json{{"index", index}, {"ms", ms}});
                ++index;
                if (progress)
                    progress->store(float(index) / count, std::memory_order_relaxed);
            }
            directions.push_back(Json{{"frames", track}});
        }
        clipJson[clip->name] = Json{{"loop", clip->loop}, {"directions", directions}};
    }
    Json actor{{"size", Json::array({height, height})},
               {"pivot", Json::array({pivot.x, pivot.y})},
               {"billboard", "upright"},
               {"hysteresisDegrees", 3},
               {"directionOffsetDegrees",std::remainder(settings.startAngle,2*std::numbers::pi_v<float>)*180/std::numbers::pi_v<float>},
               {"defaultClip", clips.front()->name},
               {"clips", clipJson}};
    output.atlasJson = Json{{"version", 1},
                            {"texture", model.id + ".rgba"},
                            {"width", output.image.width},
                            {"height", output.image.height},
                            {"frames", frames},
                            {"actors", Json{{model.id, actor}}}}
                           .dump(2);
    bool visiblePixel{};
    for (std::size_t a = 3; a < output.image.rgba.size(); a += 4)
        visiblePixel |= output.image.rgba[a] > 0;
    demand(visiblePixel, "Baked model contains no visible pixels; check geometry, opacity and alpha threshold");
    std::istringstream input(output.atlasJson);
    output.atlas = readSpriteAtlas(input);
    output.digest = analysis::contentDigest(std::as_bytes(std::span(output.image.rgba)));
    Json durations=Json::object();for(auto c:clips)durations[c->name]=c->duration;
    output.metadataJson =
        Json{{"format", "mrr-baked-sprites"},
             {"version", 1},
             {"model", model.id},
             {"cacheKey",bakeFingerprint(model,settings)},
             {"clipDurations",durations},
             {"frameMetadata",frameMetadata},
             {"sampleFps",settings.sampleFps},{"startSeconds",settings.startSeconds},{"endSeconds",settings.endSeconds},{"keyframeAligned",settings.keyframeAligned},
             {"author", model.author},
             {"license", model.license},
             {"source", model.source},
             {"sourceCapability", model.skeletal?"validated skeletal clips evaluated by CPU reference":"static mesh / supplied mesh-pose sequences"},
             {"directions", settings.directions},
             {"convention", "direction 0 starts at startAngle from +Z toward +X; native actor directionOffsetDegrees preserves that mapping"},
             {"elevation", settings.elevation},
             {"startAngle",settings.startAngle},
             {"margin",settings.margin},
             {"light",vectorJson(settings.light)},
             {"ambient",settings.ambient},
             {"shadingBands",settings.shadingBands},
             {"palette",settings.pixels.palette},
             {"outline",settings.pixels.outline},
             {"outlineColor",settings.pixels.outlineColor},
             {"cleanEdges",settings.pixels.cleanEdges},
             {"alphaThreshold",settings.pixels.alphaThreshold},
             {"resolution",settings.resolution},
             {"samplesPerDirection",settings.frames},
             {"worldFrameHeight", height},
             {"pivot", Json::array({pivot.x, pivot.y})},
             {"frames", count},
             {"durationMs", settings.durationMs},
             {"digest", output.digest},
             {"quantizationLevels", settings.pixels.levels},
             {"dither", settings.pixels.dither},
             {"upscale", settings.pixels.upscale}}
            .dump(2);
    output.milliseconds = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    return output;
}
BakingModel staticModel(std::string id, const MeshData &mesh, Material material, std::string author,
                        std::string license, std::string source) {
    static_cast<void>(geometrySignature(mesh));
    BakingModel model;
    model.id = std::move(id);
    model.material = material;
    model.author = std::move(author);
    model.license = std::move(license);
    model.source = std::move(source);
    model.clips = {{"idle", true, {{0, mesh}}}};
    return model;
}
BakingModel originalRobotModel() {
    BakingModel model;
    model.id = "original-workshop-robot";
    model.author = "ModernRetro3dRenderer contributors";
    model.license = "MIT";
    model.source = "original procedural mesh-pose fixture";
    const auto pose = [](float swing, float attack) {
        MeshData mesh;
        addBox(mesh, {0, .85F, 0}, {.5F, .65F, .32F}, {.95F, .35F, .08F});
        addBox(mesh, {0, 1.37F, 0}, {.55F, .4F, .4F}, {.1F, .75F, .85F});
        addBox(mesh, {0, 1.38F, .21F}, {.4F, .12F, .03F}, {.04F, .08F, .15F});
        addBox(mesh, {-.37F, .82F, attack}, {.18F, .55F, .2F}, {.25F, .3F, .38F}, swing);
        addBox(mesh, {.37F, .82F, 0}, {.18F, .55F, .2F}, {.25F, .3F, .38F}, -swing);
        addBox(mesh, {-.15F, .27F, 0}, {.2F, .54F, .25F}, {.3F, .4F, .48F}, -swing * .3F);
        addBox(mesh, {.15F, .27F, 0}, {.2F, .54F, .25F}, {.3F, .4F, .48F}, swing * .3F);
        float minY = mesh.vertices.front().position.y;
        for (const auto &v : mesh.vertices)
            minY = std::min(minY, v.position.y);
        for (auto &v : mesh.vertices)
            v.position.y -= minY;
        return mesh;
    };
    model.clips.push_back({"idle", true, {{0, pose(0, 0)}}});
    ModelClip walk;
    walk.name = "walk";
    for (unsigned i = 0; i < 4; ++i)
        walk.poses.push_back({i * .1, pose(std::sin(float(i) * std::numbers::pi_v<float> * .5F) * .6F, 0)});
    model.clips.push_back(std::move(walk));
    model.clips.push_back({"attack", false, {{0, pose(0, 0)}, {.1, pose(-1.2F, .2F)}, {.3, pose(0, 0)}}});
    return model;
}
std::string serializeModel(const BakingModel &model) {
    Json clips = Json::array();
    for (const auto &clip : model.clips) {
        Json poses = Json::array();
        for (const auto &pose : clip.poses)
            poses.push_back(Json{{"time", pose.time}, {"mesh", meshJson(pose.mesh)}});
        clips.push_back(Json{{"name", clip.name}, {"loop", clip.loop}, {"poses", poses},{"duration",clip.duration}});
    }
    return Json{{"format", "mrr-baking-model"},
                {"version", 1},
                {"id", model.id},
                {"author", model.author},
                {"license", model.license},
                {"source", model.source},
                {"skeletal",model.skeletal},
                {"rigIdentity",model.rigIdentity},{"sampledFrames",model.sampledFrames},
                {"rootLimit",model.root.maximumTranslation},{"rootRotation",model.root.rotation},
                {"color", vectorJson(model.material.color)},
                {"opacity", model.material.opacity},
                {"texture", model.texture ? Json{{"width", model.texture->width},
                                                 {"height", model.texture->height},
                                                 {"rgba", model.texture->rgba}}
                                          : Json()},
                {"clips", clips}}
        .dump(2);
}
BakingModel parseModel(std::string_view source) {
    const auto j = parseJson(source, 4 * 1024 * 1024);
    fields(j, {"format", "version", "id", "author", "license", "source", "color", "opacity", "texture", "clips","skeletal","rigIdentity","sampledFrames","rootLimit","rootRotation"});
    demand(j.at("format") == "mrr-baking-model" && j.at("version") == 1 && j.at("clips").is_array() &&
               j.at("clips").size() <= 16,
           "Unsupported baking model/version/count");
    BakingModel model;
    model.id = text(j, "id", 64);
    model.author = text(j, "author", 128);
    model.license = text(j, "license", 128);
    model.source = text(j, "source", 512);
    model.skeletal=j.value("skeletal",false);
    model.rigIdentity=j.value("rigIdentity",std::uint64_t{});model.sampledFrames=j.value("sampledFrames",false);
    model.root={j.value("rootLimit",0.F),j.value("rootRotation",true)};
    model.material.color = vector(j.at("color"));
    model.material.opacity = j.value("opacity", 1.F);
    validateMaterial(model.material);
    if (j.contains("texture") && !j.at("texture").is_null()) {
        const auto &t = j.at("texture");
        fields(t, {"width", "height", "rgba"});
        RgbaImage image;
        image.width = u32(t.at("width"));
        image.height = u32(t.at("height"));
        demand(t.at("rgba").is_array() && t.at("rgba").size() <= 4 * 1024 * 1024, "Model texture budget");
        for (const auto &v : t.at("rgba")) {
            const auto b = unsignedValue(v);
            demand(b <= 255, "Invalid texture channel");
            image.rgba.push_back(std::uint8_t(b));
        }
        static_cast<void>(imageSignature(image));
        model.texture = std::move(image);
    }
    for (const auto &row : j.at("clips")) {
        fields(row, {"name", "loop", "poses","duration"});
        ModelClip clip;
        clip.name = text(row, "name", 64);
        clip.loop = row.at("loop").get<bool>();
        clip.duration=row.value("duration",0.);
        demand(row.at("poses").is_array() && row.at("poses").size() <= 64, "Source pose count limit");
        for (const auto &p : row.at("poses")) {
            fields(p, {"time", "mesh"});
            clip.poses.push_back({p.at("time").get<double>(), mesh(p.at("mesh"))});
        }
        model.clips.push_back(std::move(clip));
    }
    return model;
}
std::uint64_t bakeFingerprint(const BakingModel &model,const BakeSettings &s) {
    const auto settings=Json{{"version",2},{"directions",s.directions},{"resolution",s.resolution},{"frames",s.frames},{"duration",s.durationMs},
        {"elevation",s.elevation},{"angle",s.startAngle},{"margin",s.margin},{"ambient",s.ambient},{"light",vectorJson(s.light)},
        {"bands",s.shadingBands},{"clips",s.clips},{"maxAtlas",s.maximumAtlas},{"levels",s.pixels.levels},{"upscale",s.pixels.upscale},
        {"dither",s.pixels.dither},{"edges",s.pixels.cleanEdges},{"alpha",s.pixels.alphaThreshold},{"palette",s.pixels.palette},
        {"outline",s.pixels.outline},{"outlineColor",s.pixels.outlineColor},{"fps",s.sampleFps},{"start",s.startSeconds},{"end",s.endSeconds},
        {"keyframes",s.keyframeAligned},{"padding",s.padding}}.dump();
    const auto key=serializeModel(model)+settings;return analysis::contentDigest(std::as_bytes(std::span(key)));
}
std::shared_ptr<const BakedSprites> SpriteBakeCache::get(const BakingModel &model,const BakeSettings &s,std::stop_token stop,std::atomic<float> *progress) {
    const auto key=bakeFingerprint(model,s);
    if(!stop.stop_requested())if(auto it=entries_.find(key);it!=entries_.end()){++hits_;if(progress)progress->store(1);return it->second;}
    auto baked=std::make_shared<const BakedSprites>(bakeSprites(model,s,stop,progress));
    if(!baked->cancelled) {while(entries_.size()>=4)entries_.erase(entries_.begin());entries_[key]=baked;}
    return baked;
}
void exportSprites(const std::filesystem::path &root, std::string_view relativeStem, const BakedSprites &sprites) {
    demand(!sprites.cancelled && sprites.image.width <= 1024 && sprites.image.height <= 1024,
           "Baking incomplete or atlas too large");
    static_cast<void>(imageSignature(sprites.image));
    const auto stem = std::filesystem::path(relativeStem);
    demand(!stem.has_extension() && identifier(stem.filename().string()),
           "Sprite output stem must be a simple identifier without extension");
    auto atlas = parseJson(sprites.atlasJson);
    atlas["texture"] = stem.filename().string() + ".rgba";
    const auto json = atlas.dump(2);
    std::istringstream input(json);
    const auto parsed = readSpriteAtlas(input);
    demand(parsed.width == sprites.image.width && parsed.height == sprites.image.height,
           "Atlas metadata dimensions differ");
    parseJson(sprites.metadataJson);
    std::vector<std::byte> tga(18);
    tga[2] = std::byte{2};
    tga[12] = std::byte(sprites.image.width & 255);
    tga[13] = std::byte(sprites.image.width >> 8);
    tga[14] = std::byte(sprites.image.height & 255);
    tga[15] = std::byte(sprites.image.height >> 8);
    tga[16] = std::byte{32};
    tga[17] = std::byte{0x28};
    for (std::size_t i = 0; i < sprites.image.rgba.size(); i += 4)
        for (auto c : {2, 1, 0, 3})
            tga.push_back(std::byte(sprites.image.rgba[i + c]));
    const auto pngBytes=png(sprites.image);
    const std::array<std::filesystem::path, 5> paths{stem.string() + ".rgba", stem.string() + ".json",
                                                     stem.string() + ".metadata.json", stem.string() + ".tga",stem.string()+".png"};
    std::array<std::optional<std::string>, 5> old;
    for (unsigned i = 0; i < paths.size(); ++i) {
        const auto file = destination(root, paths[i]);
        if (std::filesystem::exists(file)) {
            demand(std::filesystem::file_size(file) <= 8 * 1024 * 1024,
                   "Existing bake artifact exceeds rollback budget");
            std::ifstream stream(file, std::ios::binary);
            old[i] = std::string(std::istreambuf_iterator<char>(stream), {});
        }
    }
    unsigned written{};
    try {
        atomicBytes(root, paths[0], std::as_bytes(std::span(sprites.image.rgba)));
        ++written;
        analysis::writeLocalJson(root, paths[1], json);
        ++written;
        analysis::writeLocalJson(root, paths[2], sprites.metadataJson);
        ++written;
        atomicBytes(root, paths[3], tga);
        ++written;
        atomicBytes(root,paths[4],pngBytes);
        ++written;
    } catch (...) {
        for (unsigned i = 0; i < written; ++i) {
            if (old[i])
                atomicBytes(root, paths[i], std::as_bytes(std::span(*old[i])));
            else
                std::filesystem::remove(destination(root, paths[i]));
        }
        throw;
    }
}
} // namespace mrr::reconstruction
