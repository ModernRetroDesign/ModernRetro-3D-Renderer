#pragma once
#include <ModernRetro3dRenderer/Graphics3D.hpp>
#include <ModernRetro3dRenderer/CartridgeBackend.hpp>
#include <ModernRetro3dRenderer/GameStateDecoder.hpp>
#include <deque>

namespace mrr {
inline constexpr std::string_view ps1DecoderId="mrr-ps1-demo";
inline constexpr std::string_view ps1DemoDigest="60f61148ffd9a13fb40611509e50035348af0d4e06a02617a97a03ca7cc459dd";
struct Ps1GteObservation {
    unsigned instruction{}, pc{}, sequence{}, submittedPrimitives{};
    std::array<std::uint32_t,32> controlBefore{},dataBefore{},controlAfter{},dataAfter{};
};
struct Ps1Capture {
    unsigned serial{}, dropped{};
    std::vector<SourcePrimitive> primitives;
    std::vector<Ps1GteObservation> transforms;
    std::vector<std::uint32_t> gp0;
    std::vector<std::array<std::uint32_t,2>> dmaLinks;
    std::vector<std::byte> vram;
};
std::optional<Ps1Capture> readPs1Capture(const IEmulatorBackend&);
struct Ps1Texture { RgbaImage image; Vec2 minimumUV; bool semiTransparent{}; };
std::optional<Ps1Texture> decodePs1Texture(std::span<const std::byte> vram,const SourcePrimitive&,bool wholePage=false);
// Keeps at most five copied GTE intervals. Future operations and contradictory
// coordinate candidates never become a qualified source/world binding.
class Ps1ProjectionAssociator {
public:
    std::shared_ptr<const SourceProjectionEvidence> observe(std::uint64_t frame, std::string_view context,
                                                          const Ps1Capture&);
    void clear() noexcept;
private:
    struct Interval {
        std::uint64_t frame{};
        unsigned serial{}, dropped{};
        std::vector<Ps1GteObservation> transforms;
    };
    std::deque<Interval> history_;
    std::string context_;
    std::shared_ptr<const SourceProjectionEvidence> cached_;
    std::optional<std::uint64_t> frame_;
    unsigned serial_{};
};
class Ps1GraphicsExtractor final : public IGraphics3DExtractor {
public:
    std::shared_ptr<const Graphics3DFrame> extract(const IEmulatorBackend&) const override;
    std::span<const Graphics3DCapability> capabilities() const noexcept override;
private:
    mutable std::map<std::string,RgbaImage> textureCache_;
    mutable Ps1ProjectionAssociator projectionAssociator_;
    mutable const IEmulatorBackend* sourceBackend_{};
    mutable std::string sourceContext_;
};
class Ps1DemoDecoder final : public IGameStateDecoder {
public:
    Ps1DemoDecoder(const ICartridgeBackend&,const DecoderMemory&);
    std::optional<FrameState> decode() const override;
    std::string_view id() const noexcept override { return ps1DecoderId; }
    DecodeStatus status() const noexcept override { return status_; }
    std::string_view diagnostic() const noexcept override { return reason_; }
    double graphicsMilliseconds() const noexcept override { return graphicsMs_; }
    void reset() noexcept override;
private:
    const ICartridgeBackend& backend_;
    Ps1GraphicsExtractor graphics_;
    bool compatible_{};
    mutable DecodeStatus status_=DecodeStatus::waiting;
    mutable double graphicsMs_{};
    mutable std::string_view reason_="Waiting for a committed PS1 game frame";
};
}
