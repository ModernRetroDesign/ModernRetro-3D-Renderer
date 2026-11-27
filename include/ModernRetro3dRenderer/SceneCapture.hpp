// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/RemasterProject.hpp>
#include <ModernRetro3dRenderer/Renderer.hpp>
#include <atomic>
#include <deque>
#include <future>

// Immutable renderer presentation only. No emulator, RAM, serializer, native
// execution or game-media interface is accepted by this library.
namespace mrr::scene_capture {
using Json = nlohmann::json;
inline constexpr std::string_view format = "mrr-scene-capture";
inline constexpr unsigned schema = 1;
inline constexpr std::string_view rendererVersion = "mrr-static-presentation-1";
struct Limits {
    std::uint64_t totalBytes = 256ULL * 1024 * 1024, resourceBytes = 64ULL * 1024 * 1024;
    std::size_t manifestBytes = 16 * 1024 * 1024, resources = 256, objects = 8192;
    unsigned textureDimension = 4096, vertices = 8192, indices = 24576, joints = 128;
};
struct Texture {
    RgbaImage image;
    bool linearData{};
};
struct Reader {
    // Called on the renderer owner thread during snapshot, never by a worker.
    std::function<std::shared_ptr<const Texture>(TextureId)> texture;
    std::function<std::shared_ptr<const MeshData>(MeshId)> mesh;
};
struct Origin {
    std::string id, timestamp, applicationVersion = "0.14.0", backend, backendVersion, backendRevision;
    std::string system, gameSha256, gameRevision, session, projectId, projectRevision;
    std::uint64_t observationFrame{}, previousObservationFrame{}, timelineGeneration{}, videoFrame{};
    unsigned videoBoundary{};
    double presentationSeconds{}, interpolationAlpha{};
    std::optional<CameraState> observedCamera;
    std::string cameraConfidence = "unavailable", geometryConfidence = "unavailable", provenance;
    bool sourceGeometryComplete{}, worldComplete = false;
    Json profileRevisions = Json::array(), observationEvidence = Json::object();
};
struct DependencyIssue {
    std::string kind, id, reason;
};
class Packet {
  public:
    Packet() = default;
    Packet(const Packet &) = delete;
    Packet &operator=(const Packet &) = delete;
    Origin origin;
    RenderScene scene;
    std::map<TextureId, std::shared_ptr<const Texture>> textures;
    std::map<MeshId, std::shared_ptr<const MeshData>> meshes;
    std::vector<DependencyIssue> missing;
    Json objects = Json::array();
    std::string resourceDigest, fileDigest;
    bool distributable{};
    bool completeResources() const { return missing.empty(); }
    // Owns every formerly borrowed sprite clip string. Shared packets are const.
    std::string_view intern(std::string s) {
        strings_.push_back(std::move(s));
        return strings_.back();
    }

  private:
    std::deque<std::string> strings_;
};
using Snapshot = std::shared_ptr<const Packet>;
Snapshot take(const RenderScene &, Origin, const Reader &, const Limits & = {});
void validate(const Packet &, const Limits & = {});
void write(const std::filesystem::path &newFile, Snapshot, const Limits & = {},
           const project::Operation & = {});
Snapshot read(const std::filesystem::path &, const Limits & = {}, const project::Operation & = {});
Json presentation(Snapshot);
// Validated presentation-only draft; resource identities and source evidence stay immutable.
Snapshot derive(Snapshot, const Json &, const Limits & = {});
Snapshot replaceTexture(Snapshot, TextureId local, Texture, std::string identity);
Snapshot replaceMesh(Snapshot, std::size_t instance, MeshData, Material, std::string identity);
CameraState frameObject(Snapshot,std::size_t inventoryRow,CameraState,float aspect=1);
// Does CPU/file work only; the immutable snapshot is made by take() beforehand.
class Writer {
  public:
    ~Writer();
    void start(std::filesystem::path, Snapshot, Limits = {});
    bool busy() const;
    void cancel();
    std::optional<std::string> poll(); // empty optional while busy; empty string on success
  private:
    std::future<std::string> job_;
    std::shared_ptr<std::atomic_bool> cancelled_;
};
class Loaded {
  public:
    Loaded(IRenderer &, Snapshot, const Limits & = {});
    ~Loaded();
    Loaded(const Loaded &) = delete;
    Loaded &operator=(const Loaded &) = delete;
    const RenderScene &scene() const { return scene_; }
    Snapshot packet() const { return packet_; }
    TextureId texture(TextureId local) const;
    MeshId mesh(MeshId local) const;
    RenderScene resolve(Snapshot) const; // Same immutable resources, new validated presentation draft.

  private:
    IRenderer &renderer_;
    Snapshot packet_;
    RenderScene scene_;
    std::map<TextureId, TextureId> textures_;
    std::map<MeshId, MeshId> meshes_;
    void release() noexcept;
};
// Explicit, distinct rights-reviewed export. A declaration is recorded as a
// review claim, never as independent proof of copyright ownership.
void exportReviewed(const std::filesystem::path &newFile, Snapshot, const project::Rights &,
                    const Limits & = {}, const project::Operation & = {});
} // namespace mrr::scene_capture
