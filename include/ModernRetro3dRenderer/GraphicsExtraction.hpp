#pragma once

#include <ModernRetro3dRenderer/Emulator.hpp>
#include <array>
#include <memory>
#include <optional>
#include <string>

namespace mrr {
enum class GraphicsSupport { verified, unverified, partial, unsupported, unavailable };
struct GraphicsCapability {
    std::string_view feature;
    GraphicsSupport status;
    std::string_view evidence;
};
struct PaletteColor {
    std::uint8_t red{}, green{}, blue{}, alpha = 255;
    constexpr bool operator==(const PaletteColor&) const = default;
};
struct PaletteDefinition {
    std::vector<PaletteColor> colors;
    unsigned entriesPerBank{};
};
enum class TileEncoding { rowPlanar, pairedPlanar, packedHighFirst, packedLowFirst, indexed8, nesPlanar };
struct PatternBank {
    unsigned id{}, bitsPerPixel{};
    TileEncoding encoding{};
    std::vector<std::byte> bytes;
    unsigned tileCount() const noexcept;
    std::optional<std::array<std::uint8_t, 64>> pixels(unsigned tile) const noexcept;
};
struct TileCell {
    std::uint16_t pattern{};
    std::uint8_t palette{}, priority{};
    bool flipX{}, flipY{};
    constexpr bool operator==(const TileCell&) const = default;
};
struct ScrollState {
    int x{}, y{};
    bool perLine{}, perColumn{}, lockedX{}, lockedY{};
};
// Hardware units. References and coefficients can have different fractional precision.
struct GraphicsTransform {
    std::int32_t a{}, b{}, c{}, d{}, referenceX{}, referenceY{};
    unsigned coefficientFractionBits{}, referenceFractionBits{};
};
struct GraphicsWindow {
    unsigned splitX{}, splitY{};
    bool extendsRight{}, extendsDown{};
};
struct TilemapLayer {
    std::string name;
    unsigned columns{}, rows{}, patternBank{}, paletteBank{};
    unsigned tileWidth = 8, tileHeight = 8;
    ScrollState scroll;
    std::optional<GraphicsTransform> affine;
    std::optional<GraphicsWindow> window;
    std::vector<TileCell> cells;
    bool visible = true, transparentZero = true;
    bool wrap{}, mosaic{};
    unsigned priority{}; // Hardware priority class, interpreted only within this mode.
};
struct SpritePrimitive {
    unsigned slot{}, width{}, height{}, patternBank{}, pattern{}, palette{}, priority{};
    int x{}, y{};
    std::optional<unsigned> next;
    std::optional<GraphicsTransform> affine;
    bool flipX{}, flipY{}, hidden{};
    bool doubleAffine{}, mosaic{};
    unsigned displayEffect{}; // Standard, translucent, object window, reserved on GBA.
    // Nonzero only when the extractor establishes row-major multi-tile addressing.
    unsigned patternRowStride{};
};
struct BitmapSurface {
    unsigned width{}, height{};
    std::vector<PaletteColor> pixels;
    std::optional<GraphicsTransform> affine;
};
struct GraphicsFrameState {
    std::uint64_t number{};
    unsigned nativeWidth{}, nativeHeight{}, displayMode{};
    std::vector<PatternBank> patterns;
    std::vector<TilemapLayer> layers;
    std::vector<SpritePrimitive> sprites;
    std::vector<PaletteDefinition> palettes;
    std::vector<BitmapSurface> bitmaps;
};
struct SpritePatternImage {
    unsigned width{}, height{}, bitsPerPixel{};
    std::vector<std::uint8_t> indices;
};
// Complete oriented source indices, before clipping, palettes or affine transforms.
// Missing tiles, unknown multi-tile layout and unsupported transforms are unavailable.
std::optional<SpritePatternImage> spritePatternImage(const GraphicsFrameState&, const SpritePrimitive&);
struct GraphicsEvent {
    unsigned scanline{}, dot{}, address{}, value{};
};
class IGraphicsExtractor {
public:
    virtual ~IGraphicsExtractor() = default;
    virtual std::span<const GraphicsCapability> capabilities() const noexcept = 0;
    virtual std::optional<GraphicsFrameState> extract(const IEmulatorBackend&) const = 0;
    virtual std::span<const GraphicsEvent> events() const noexcept { return {}; }
};
std::unique_ptr<IGraphicsExtractor> makeGraphicsExtractor(std::string_view system);

unsigned graphicsByte(std::span<const std::byte> bytes, std::size_t offset) noexcept;
unsigned graphicsLe(std::span<const std::byte> bytes, std::size_t offset) noexcept;
unsigned graphicsBe(std::span<const std::byte> bytes, std::size_t offset) noexcept;
PaletteColor color555(unsigned value) noexcept;
} // namespace mrr
