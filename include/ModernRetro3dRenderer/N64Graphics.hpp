#pragma once
#include <ModernRetro3dRenderer/Graphics3D.hpp>
#include <ModernRetro3dRenderer/CartridgeBackend.hpp>
#include <ModernRetro3dRenderer/GameStateDecoder.hpp>

namespace mrr {
inline constexpr std::string_view n64DecoderId = "mrr-n64-demo";
inline constexpr std::string_view n64MicrocodeDigest = "5cb67061e8e1021c671f35f0d085aa61911ee14046f57b83e81728db79de9776";
inline constexpr std::string_view n64DemoDigest = "88e9918ce849728b877b6a509b8ef60f23346d69a14304d15e42868a00e188d2";
// Separate owned M22 game, same verified telemetry and unchanged RSP microcode contract.
inline constexpr std::string_view n64CinematicDigest = "2d8621a350371b7215571856c964791c318b14a33b3024770e89136446ecd088";
class IN64MicrocodeDecoder {
public:
    virtual ~IN64MicrocodeDecoder() = default;
    virtual bool accepts(std::span<const std::byte> imem) const = 0;
    virtual std::shared_ptr<const Graphics3DFrame> decode(const IEmulatorBackend&) const = 0;
};
class N64GraphicsExtractor final : public IGraphics3DExtractor {
public:
    explicit N64GraphicsExtractor(std::vector<std::shared_ptr<const IN64MicrocodeDecoder>> decoders = {});
    std::shared_ptr<const Graphics3DFrame> extract(const IEmulatorBackend&) const override;
    std::span<const Graphics3DCapability> capabilities() const noexcept override;
private:
    std::vector<std::shared_ptr<const IN64MicrocodeDecoder>> decoders_;
};
class N64DemoDecoder final : public IGameStateDecoder {
public:
    N64DemoDecoder(const ICartridgeBackend&, const DecoderMemory&);
    std::optional<FrameState> decode() const override;
    std::string_view id() const noexcept override { return n64DecoderId; }
    DecodeStatus status() const noexcept override { return status_; }
    std::string_view diagnostic() const noexcept override { return reason_; }
    double graphicsMilliseconds() const noexcept override { return graphicsMs_; }
    void reset() noexcept override;
private:
    const ICartridgeBackend& backend_;
    N64GraphicsExtractor graphics_;
    bool compatible_{};
    mutable DecodeStatus status_ = DecodeStatus::waiting;
    mutable double graphicsMs_{};
    mutable std::string_view reason_ = "Waiting for a committed N64 game frame";
};
} // namespace mrr
