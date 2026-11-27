#pragma once
#include <ModernRetro3dRenderer/Scene.hpp>
#include <ModernRetro3dRenderer/Camera.hpp>
#include <ModernRetro3dRenderer/Renderer.hpp>
#include <ModernRetro3dRenderer/Emulator.hpp>
#include <map>

namespace mrr {
enum class CoordinateSpace { model, world, view, clip, ndc, screen };
enum class GraphicsProvenance { directMemory, commandStream, knownHomebrewDebug, inferred, profile, unavailable };
enum class GraphicsConfidence { verified, partial, unsupported, unavailable };
struct Graphics3DCapability { std::string_view feature; GraphicsConfidence confidence; GraphicsProvenance provenance; };
struct GeometryDraw {
    ObjectId source{};
    std::string geometry, texture;
    CoordinateSpace space = CoordinateSpace::model;
    GraphicsProvenance provenance = GraphicsProvenance::commandStream;
    MeshData mesh;
    Transform model;
    Material material;
    Bounds bounds;
    bool visible = true;
    GraphicsProvenance normalProvenance = GraphicsProvenance::inferred;
    GraphicsProvenance colorProvenance = GraphicsProvenance::inferred, uvProvenance = GraphicsProvenance::inferred;
};
struct RasterTriangle {
    CoordinateSpace space = CoordinateSpace::screen;
    GraphicsProvenance provenance = GraphicsProvenance::commandStream;
    std::array<Vec2, 3> edgeAnchors{};
    unsigned opcode{}, commandWord{};
    bool depth{}, textured{}, shaded{};
};
enum class SourcePrimitiveKind { triangle, quad, line, rectangle, fill };
struct SourcePrimitive {
    SourcePrimitiveKind kind = SourcePrimitiveKind::triangle;
    CoordinateSpace space = CoordinateSpace::screen;
    unsigned opcode{}, order{}, commandWord{}, transformCount{}, vertexCount{};
    std::array<Vec2,4> positions{}, uv{};
    std::array<Vec3,4> colors{};
    std::array<std::uint32_t,20> nativeState{};
    unsigned width{}, height{};
    bool textured{}, shaded{}, semiTransparent{}, rawTexture{};
    std::string texture;
    std::string pageTexture; // Optional complete page for a reviewed model; cropped source identity stays unchanged.
};
struct CapturedTexture { std::string identity; RgbaImage image; };
// Source-coordinate evidence only. A matching projection does not establish
// world coordinates, a gameplay entity, a recovered camera or source ownership.
struct SourceProjectionCandidate {
    std::uint64_t observationFrame{};
    unsigned primitive{}, vertexCount{}, age{};
    std::array<Vec3,4> input{}, transformed{}; // Native GTE units; no authored world scale.
    std::array<unsigned,4> operation{}, inputSlot{}, programCounter{};
    std::array<std::uint32_t,11> transform{}; // Captured R/T, OFX/OFY and H.
    float maximumError{};
};
struct SourceProjectionAge {
    std::uint64_t observationFrame{};
    unsigned age{}, vertices{}, matchedVertices{}, ambiguousVertices{}, coherentPrimitives{};
};
struct SourceProjectionEvidence {
    std::uint64_t sourceFrame{};
    std::vector<SourceProjectionAge> ages;
    std::vector<SourceProjectionCandidate> candidates;
    unsigned incompleteCaptures{};
    double milliseconds{};
};
struct ModelGeometryQualification {
    std::uint64_t observationFrame{};
    unsigned primitives{}, gridVertices{}, viewportWidth{}, viewportHeight{};
    float maximumProjectionError{};
    std::string evidence;
};
struct Graphics3DFrame {
    std::uint64_t sourceFrame{}, gameFrame{};
    GraphicsConfidence confidence = GraphicsConfidence::unavailable;
    GraphicsProvenance cameraProvenance = GraphicsProvenance::unavailable;
    std::string protocol, reason;
    std::vector<GeometryDraw> draws;
    std::vector<GeometryDraw> sourceOrderDraws;
    std::vector<RasterTriangle> raster;
    std::vector<SourcePrimitive> primitives;
    std::vector<CapturedTexture> textures;
    std::vector<CapturedTexture> sourcePages; // At most sixteen 256x256 copied pages; separate from primitive-crop identities.
    std::optional<CameraState> camera;
    Matrix view{}, projection{}, clip{};
    unsigned nativeTriangles{}, nativeTexturedTriangles{}, nativeWords{}, dropped{}, unsupportedTextures{}, unsupportedCommands{};
    float worldError{};
    double textureMilliseconds{};
    RgbaImage texture;
    std::string textureIdentity;
    std::shared_ptr<const SourceProjectionEvidence> sourceProjection;
    bool commandStreamComplete{};
    // A reviewed selected model is distinct from a verified game-world scene.
    std::optional<ModelGeometryQualification> modelQualification;
};
inline bool usableGeometry(const Graphics3DFrame& frame) {
    return frame.confidence==GraphicsConfidence::verified ||
        (frame.confidence==GraphicsConfidence::partial && frame.modelQualification &&
         frame.modelQualification->primitives && frame.camera && !frame.draws.empty());
}
class IGraphics3DExtractor {
public:
    virtual ~IGraphics3DExtractor() = default;
    virtual std::shared_ptr<const Graphics3DFrame> extract(const IEmulatorBackend&) const = 0;
    virtual std::span<const Graphics3DCapability> capabilities() const noexcept { return {}; }
};
// GPU ownership stays in the application renderer. Source core packets contain no native handles.
class GeometryPresentation {
public:
    struct Statistics { std::uint64_t hashedBytes{},immutableHits{},meshHits{},textureHits{}; };
    explicit GeometryPresentation(IRenderer& renderer) : renderer_(renderer) {}
    ~GeometryPresentation();
    void append(RenderScene&, const Graphics3DFrame&, std::span<const ObjectId> replaced = {}, bool preserveSourceOrder = false);
    // Published frames must be immutable. Retain ownership rather than caching a borrowed address.
    void append(RenderScene &,std::shared_ptr<const Graphics3DFrame>,std::span<const ObjectId> replaced={},bool order=false);
    void clear();
    std::size_t meshes() const { return meshes_.size(); }
    const Statistics &statistics()const{return statistics_;}
private:
    IRenderer& renderer_;
    std::map<std::string, MeshId> meshes_;
    std::map<std::string, TextureId> textures_;
    Statistics statistics_;
    std::shared_ptr<const Graphics3DFrame> cachedFrame_;
    std::vector<ObjectId> cachedSuppression_;
    std::vector<MeshInstance> cachedInstances_;
    bool cachedOrder_{};
};
} // namespace mrr
