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
};
struct CapturedTexture { std::string identity; RgbaImage image; };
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
    std::optional<CameraState> camera;
    Matrix view{}, projection{}, clip{};
    unsigned nativeTriangles{}, nativeTexturedTriangles{}, nativeWords{}, dropped{}, unsupportedTextures{}, unsupportedCommands{};
    float worldError{};
    double textureMilliseconds{};
    RgbaImage texture;
    std::string textureIdentity;
};
class IGraphics3DExtractor {
public:
    virtual ~IGraphics3DExtractor() = default;
    virtual std::shared_ptr<const Graphics3DFrame> extract(const IEmulatorBackend&) const = 0;
    virtual std::span<const Graphics3DCapability> capabilities() const noexcept { return {}; }
};
// GPU ownership stays in the application renderer. Source core packets contain no native handles.
class GeometryPresentation {
public:
    explicit GeometryPresentation(IRenderer& renderer) : renderer_(renderer) {}
    ~GeometryPresentation();
    void append(RenderScene&, const Graphics3DFrame&, std::span<const ObjectId> replaced = {}, bool preserveSourceOrder = false);
    void clear();
    std::size_t meshes() const { return meshes_.size(); }
private:
    IRenderer& renderer_;
    std::map<std::string, MeshId> meshes_;
    std::map<std::string, TextureId> textures_;
};
} // namespace mrr
