#pragma once

#include <ModernRetro3dRenderer/GameStateDecoder.hpp>

namespace mrr {

inline constexpr std::string_view skyDockSha256 = "f6fc0e55aca0c710e3c9164aae56682be885495c13d8c0b954de678223a64ca9";
inline constexpr std::string_view skyDockDecoderId = "mrr-skydock";

// The ROM's published world uses integer pixels and an explicit bottom-center sprite anchor.
Vec3 skyDockWorld(float x, float y);

class HomebrewDecoder final : public IGameStateDecoder {
public:
    HomebrewDecoder(const IEmulatorBackend& backend, std::string_view romHash, const DecoderMemory& memory);
    std::optional<FrameState> decode() const override;
    std::string_view id() const noexcept override { return skyDockDecoderId; }
    DecodeStatus status() const noexcept override { return status_; }
    std::string_view diagnostic() const noexcept override { return diagnostic_; }
    void reset() noexcept override;
private:
    const IEmulatorBackend& backend_;
    bool compatible_{};
    mutable DecodeStatus status_{};
    mutable std::string_view diagnostic_;
    mutable std::optional<std::uint64_t> lastFrame_;
    mutable std::optional<FrameState> cached_;
    mutable unsigned sourceEvent_{};
    mutable std::uint64_t eventId_{};
    mutable unsigned poseRevision_{};
};

} // namespace mrr
