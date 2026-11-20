#pragma once

#include <ModernRetro3dRenderer/CartridgeBackend.hpp>
#include <ModernRetro3dRenderer/GameStateDecoder.hpp>

namespace mrr {
inline constexpr std::string_view signalYardSha256 = "9f0eae1d16e1ddb6f08f2c4925e7989d7a6ba7d93987bdb6e04af6b5a67d2421";
inline constexpr std::string_view signalYardCompositeSha256="a6f57877fb2686d9086e43baf69249d486037d240e3170320c8d056069d0e71f";
inline constexpr std::string_view signalYardDecoderId = "mrr-signal-yard";
inline constexpr unsigned signalYardOffset = 0x300, signalYardBytes = 36;

class NesDemoDecoder final : public IGameStateDecoder {
public:
    NesDemoDecoder(const ICartridgeBackend& backend, const DecoderMemory& memory);
    std::optional<FrameState> decode() const override;
    std::string_view id() const noexcept override { return signalYardDecoderId; }
    DecodeStatus status() const noexcept override { return status_; }
    std::string_view diagnostic() const noexcept override { return diagnostic_; }
    void reset() noexcept override;
private:
    const ICartridgeBackend& backend_;
    bool compatible_{};
    mutable DecodeStatus status_{};
    mutable std::string_view diagnostic_;
    mutable std::optional<std::uint64_t> lastFrame_;
    mutable std::optional<FrameState> cached_;
    mutable unsigned sourceEvent_{}, poseRevision_{};
    mutable std::uint64_t eventId_{};
};
} // namespace mrr
