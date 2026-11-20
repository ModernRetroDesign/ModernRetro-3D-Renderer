#pragma once

#include <ModernRetro3dRenderer/Emulator.hpp>
#include <ModernRetro3dRenderer/FrameState.hpp>
#include <ModernRetro3dRenderer/GraphicsExtraction.hpp>

#include <array>
#include <string_view>

namespace mrr {

enum class DecodeStatus { waiting, ready, invalid, incompatible };
struct DecoderMemory {
    std::string id, region;
    std::uint64_t offset{};
    std::size_t size{};
    unsigned version{};
    std::string graphicsDecoder,microcodeHash;
    std::string rules; // Optional bounded mrr-declarative v1 program, canonical JSON.
    bool operator==(const DecoderMemory&) const = default;
};

class IGameStateDecoder : public IStateDecoder {
public:
    virtual std::string_view id() const noexcept = 0;
    virtual DecodeStatus status() const noexcept = 0;
    virtual std::string_view diagnostic() const noexcept = 0;
    virtual double graphicsMilliseconds() const noexcept { return 0; }
    virtual void reset() noexcept = 0;
};

// Hardware graphics inspection. These byte arrays do not imply gameplay identity.
struct GameBoyGraphics {
    std::uint64_t frame{};
    std::array<std::byte, 0x4000> vram{};
    std::size_t vramBytes{};
    unsigned vramBank{};
    std::array<std::byte, 0xa0> oam{};
    std::array<std::byte, 0x80> io{};
    std::array<std::byte, 64> bgPalette{}, objectPalette{};
    bool colorPalettes{};
    std::optional<bool> colorMode; // Actual CGB operation mode, not just hardware/palette availability.

    unsigned reg(unsigned offset) const noexcept {
        return offset < io.size() ? std::to_integer<unsigned>(io[offset]) : 0;
    }
    std::span<const std::byte> backgroundMap() const noexcept;
    std::span<const std::byte> windowMap() const noexcept;
};
std::optional<GameBoyGraphics> readGameBoyGraphics(const IEmulatorBackend& backend);
// Shared immutable OBJ interpretation. Unknown mode or incomplete VRAM is unavailable.
std::optional<GraphicsFrameState> gameBoyGraphicsFrame(const GameBoyGraphics&);

} // namespace mrr
