// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/CartridgeBackend.hpp>
#include <ModernRetro3dRenderer/GameStateDecoder.hpp>

namespace mrr {
inline constexpr std::string_view uiDemoDecoderId="mrr-ui20";
inline constexpr std::string_view uiDemoSha256="d7c2c2813c3a4f6f3dc60bfee017e9687d3df8d0e567736c419d13571ad7c24b";
class UIDemoDecoder final:public IGameStateDecoder {
public:
    UIDemoDecoder(const ICartridgeBackend&,const DecoderMemory&);
    std::string_view id()const noexcept override{return uiDemoDecoderId;}
    DecodeStatus status()const noexcept override{return status_;}
    std::string_view diagnostic()const noexcept override{return diagnostic_;}
    std::optional<FrameState> decode()const override;
    void reset()noexcept override;
private:
    const ICartridgeBackend& backend_;
    bool compatible_{};
    mutable DecodeStatus status_=DecodeStatus::waiting;
    mutable std::string diagnostic_;
    mutable std::optional<FrameState> cached_;
    mutable std::optional<std::uint64_t> frame_;
    mutable unsigned damage_{},dialogue_{};
};
} // namespace mrr
