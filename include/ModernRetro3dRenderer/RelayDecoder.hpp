#pragma once

#include <ModernRetro3dRenderer/CartridgeBackend.hpp>
#include <ModernRetro3dRenderer/GameStateDecoder.hpp>
#include <ModernRetro3dRenderer/GraphicsExtraction.hpp>

namespace mrr {
inline constexpr std::string_view relayDecoderId = "mrr-signal-relay";
inline constexpr unsigned relayOffset = 0x100, relaySize = 36;
struct RelayGame {
    std::string_view system, profile, digest, rom;
    unsigned systemCode;
};
inline constexpr std::array relayGames{
    RelayGame{"master-system", "signal-relay-sms", "72b1e85b6844a7eae310ea1c8ae176e991692b9ef4ce019bfb072238f0785ecc",
        "relay.sms", 1},
    RelayGame{"genesis", "signal-relay-md", "78aab756f71b4e0b6c3dfb4985a193bf5e236d5b7342ca065ee0ffc25212d67a",
        "relay.md", 2},
    RelayGame{"snes", "signal-relay-snes", "7a82ec929fcb698cd4f6ac9fdc3c6ec9c5ecbab6351a95e9d30c729e25c65f95",
        "relay.sfc", 3},
    RelayGame{"gba", "signal-relay-gba", "8f192294bfd6243ee09bcda00bc9ee26b4b33af5c0a966a332d4904f4cd4cd18",
        "relay.gba", 4},
};
const RelayGame* relayGame(std::string_view system) noexcept;

class RelayDecoder final : public IGameStateDecoder {
public:
    RelayDecoder(const ICartridgeBackend&, const DecoderMemory&);
    std::optional<FrameState> decode() const override;
    std::string_view id() const noexcept override { return relayDecoderId; }
    DecodeStatus status() const noexcept override { return status_; }
    std::string_view diagnostic() const noexcept override { return reason_; }
    void reset() noexcept override;
    double graphicsMilliseconds() const noexcept override { return graphicsMilliseconds_; }
private:
    const ICartridgeBackend& backend_;
    const RelayGame* game_{};
    std::unique_ptr<IGraphicsExtractor> graphics_;
    mutable DecodeStatus status_{};
    mutable std::string_view reason_;
    mutable std::optional<std::uint64_t> frame_;
    mutable std::optional<FrameState> cached_;
    mutable unsigned sequence_{};
    mutable std::uint64_t eventId_{};
    mutable double graphicsMilliseconds_{};
};
} // namespace mrr
